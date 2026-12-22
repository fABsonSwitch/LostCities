#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/mod/ModManagerRegistry.h>
#include <ll/api/memory/Hook.h>
#include <mc/world/level/levelgen/v1/OverworldGeneratorMultinoise.h>
#include <mc/world/level/levelgen/v1/NetherGenerator.h>
#include <mc/world/level/chunk/LevelChunk.h>
#include <mc/world/level/BlockSource.h>
#include <mc/world/level/Level.h>
#include <mc/world/level/block/BlockChangeContext.h>
#include <mc/world/level/block/actor/ChestBlockActor.h>
#include <mc/world/level/block/Block.h>
#include <mc/world/level/ChunkBlockPos.h>
#include <nlohmann/json.hpp>

#include <mc/world/level/ChunkPos.h>
#include <mc/world/level/BaseMobSpawner.h>
#include <mc/world/level/block/actor/MobSpawnerBlockActor.h>
#include <mc/world/level/block/actor/BlockActorType.h>
#include <mc/world/actor/ActorDefinitionIdentifier.h>
#include <fstream>
#include <mc/world/level/biome/Biome.h>
#include <atomic>
#include "Placement.h"
#include "Spawners.h"
#include <ll/api/command/CommandHandle.h>
#include <ll/api/command/CommandRegistrar.h>
#include <ll/api/event/EventBus.h>
#include <ll/api/event/command/ServerCommandRegisterEvent.h>
#include <mc/server/commands/CommandOrigin.h>
#include <mc/server/commands/CommandOutput.h>
#include <mc/server/commands/CommandOutputParameter.h>
#include <mc/server/commands/CommandPermissionLevel.h>
#include <mc/world/level/dimension/Dimension.h>
#include <chrono>
#include <set>

namespace lost {
namespace fs = std::filesystem;
struct Runtime {
    Catalog catalog;
    Settings cfg;
    SpawnerPool pool;
    Runtime(Json data, Json const &config, bool undead)
        : catalog(std::move(data)), cfg(config), pool(cfg, config, undead) {}
};
static std::atomic<std::shared_ptr<Runtime const>> live;
static std::atomic_uint generated{}, chests{}, spawns{}, missed{};
static void commands();
static void beginTravel();
static void endTravel();
class Host {
    ll::event::ListenerPtr listener;
    ll::mod::NativeMod &mod = *ll::mod::NativeMod::current();

  public:
    static Host &get() {
        static Host self;
        return self;
    }
    auto &log() { return mod.getLogger(); }
    bool load() {
        try {
            auto dir = mod.getModDir();
            fs::create_directories(mod.getConfigDir());
            auto file = mod.getConfigDir() / "config.json";
            if (!fs::exists(file))
                fs::copy_file(dir / "defaults.json", file);
            auto j = Json::parse(std::ifstream(dir / "defaults.json"));
            auto saved = Json::parse(std::ifstream(file));
            if (!saved.is_object())
                throw std::runtime_error("Expected a settings object");
            j.update(saved);
            // Optional dependency ordering makes the registry accurate before
            // the first chunk. Disabled launcher folders do not count.
            bool undead = ll::mod::ModManagerRegistry::getInstance().hasMod("UndeadApocalypse");
            auto r = std::make_shared<Runtime>(Json::parse(std::ifstream(dir / "catalog.json")), j, undead);
            if (saved.size() != j.size()) {
                // ModMenuBE reads the saved JSON directly. Add missing keys
                // without changing choices or removing unknown fields.
                auto temp = file;
                temp += ".upgrade.tmp";
                {
                    std::ofstream out(temp);
                    out.exceptions(std::ios::badbit | std::ios::failbit);
                    out << j.dump(2) << '\n';
                    out.close();
                }
                fs::rename(temp, file);
            }
            log().info("UndeadApocalypse loaded={} | Spawner mobs: {}", undead, r->pool.summary());
            log().info("fABs LostCities | profile={} enabled={} parts={}", r->cfg.profile, r->cfg.enabled,
                       r->catalog.data.at("parts").size());
            listener =
                ll::event::EventBus::getInstance().emplaceListener<ll::event::ServerCommandRegisterEvent>(
                    [](auto &) {
                        commands();
                        Host::get().log().info("Registered /lostcities");
                    });
            live.store(r);
            if (r->cfg.dimension || r->cfg.spawnMode != "vanilla")
                beginTravel();
            return true;
        } catch (std::exception const &e) {
            log().error("Cannot load LostCities: {}", e.what());
            return false;
        }
    }
    bool enable() { return live.load() != nullptr || load(); }
    bool disable() {
        if (listener)
            ll::event::EventBus::getInstance().removeListener(listener);
        endTravel();
        live.store(nullptr);
        log().info("Chunks={} loot tables={} spawners={} missed actors={}", generated.load(), chests.load(),
                   spawns.load(), missed.load());
        return true;
    }
};
static Block const *lookup(string raw, int turns, bool strict = false) {
    if (raw.starts_with("minecraft:"))
        raw.erase(0, 10);
    if (raw == "red_sandstone@2")
        raw = "smooth_red_sandstone";
    if (auto sep = raw.find('@'); sep != string::npos) {
        auto metadata = std::stoi(raw.substr(sep + 1));
        if (auto state = Block::tryGetFromRegistry(HashedString("minecraft:" + raw.substr(0, sep)),
                                                   static_cast<ushort>(metadata)))
            return &*state;
        return nullptr;
    }
    auto name = raw.substr(0, raw.find('['));
    static std::map<string, string> const aliases = {{"bricks", "brick_block"},
                                                     {"oak_pressure_plate", "wooden_pressure_plate"},
                                                     {"red_nether_bricks", "red_nether_brick"},
                                                     {"powered_rail", "golden_rail"},
                                                     {"spawner", "mob_spawner"},
                                                     {"potted_cactus", "flower_pot"},
                                                     {"wall_torch", "torch"},
                                                     {"redstone_wall_torch", "redstone_torch"},
                                                     {"cobweb", "web"},
                                                     {"infested_stone_bricks", "stone_bricks"},
                                                     {"stone_stairs", "normal_stone_stairs"},
                                                     {"quartz_bricks", "quartz_block"},
                                                     {"diorite_wall", "cobblestone_wall"}};
    if (auto it = aliases.find(name); it != aliases.end())
        name = it->second;
    if (raw.find("type=double") != string::npos)
        name = name == "red_sandstone_slab" ? "red_sandstone" : "smooth_stone";
    HashedString id("minecraft:" + name);
    ushort meta = static_cast<ushort>(stateData(name, raw, turns));
    if (meta || name == "rail" || name == "golden_rail" || name.ends_with("_stairs")) {
        if (auto v = Block::tryGetFromRegistry(id, meta))
            return &*v;
        if (strict)
            return nullptr;
    }
    if (auto v = Block::tryGetFromRegistry(id))
        return &*v;
    if (strict)
        return nullptr;
    if (auto v = Block::tryGetFromRegistry(HashedString("minecraft:stone")))
        return &*v;
    return nullptr;
}
} // namespace lost
#include "Travel.inc"
namespace lost {
static bool configureSpawner(BlockSource &region, BlockPos const &pos, char const *id) {
    auto actor = region.getBlockEntity(pos);
    if (!actor || actor->getType() != BlockActorType::MobSpawner)
        return false;
    auto *spawner = static_cast<MobSpawnerBlockActor *>(actor)->mSpawner.get();
    if (!spawner)
        return false;
    spawner->setEntityId(ActorDefinitionIdentifier(id));
    return true;
}
#include "Commands.inc"
static void decorate(Runtime const &r, LevelChunk &lc, BlockSource &source, Biome const &biome) {
    if (!r.cfg.enabled || !managed(int(source.getDimensionId()), r.cfg) || source.getLevel().isClientSide())
        return;
    auto c = r.cfg;
    bool nether = int(source.getDimensionId()) == 1;
    if (nether) {
        c.baseY = c.ground = 48;
        c.terrainLevels = false;
        c.allowWater = false;
        c.dimensionKey = dimensionSalt("minecraft:the_nether");
        c.high = std::min(c.high, 8);
        c.low = std::min(c.low, c.high);
        c.cellars = std::min(c.cellars, 2);
        c.scattered = c.flood = c.spheres = c.floating = c.cave = c.desert = c.monorail = false;
        c.bridges = false;
    }
    if (int(source.getDimensionId()) > 2)
        c.dimensionKey = dimensionSalt("lostcities:lostcity");
    int x = lc.mPosition->x, z = lc.mPosition->z;
    Key seed = source.getLevel().getSeed();
    auto const &biomeName = biome.mHash->getString();
    auto has = [&](char const *token) { return biomeName.find(token) != string::npos; };
    c.desertPalette = c.desert || has("desert") || has("badlands") || has("mesa");
    c.shoreBiome = has("ocean") || has("river") || has("beach");
    c.deepOcean = has("deep") && has("ocean");
    if (c.profile != "onlycities" && !nether)
        c.biomeFactor = has("river") ? .3f : has("ocean") ? .1f : 1.f;
    Plan p(c, seed, x, z);
    bool wild = !p.city && !p.highX && !p.highZ && !p.railX && !p.railZ && !c.cave && !c.floating &&
                !c.spheres && !c.desert && !c.flood;
    if (wild && !(c.bridges && (p.primaryX || p.primaryZ)) &&
        !(c.railways && mod(z + 2, c.railZSpacing) == 0 && p.key % 100 < c.dungeonChance) &&
        (!c.scattered || !r.catalog.scatter(seed, x, z, c.deepOcean, &c).candidate))
        return;
    std::array<int, 256> heights;
    for (int i = 0; i < 256; i++)
        heights[i] = nether ? 106 : source.getHeightmapPos(BlockPos(x * 16 + i % 16, 0, z * 16 + i / 16)).y;
    if (p.city) {
        c.border = c.large && p.density < .4f;
        int elevation = heights[136];
        if (!nether && !c.spheres && !c.floating && !c.cave && !c.origin &&
            (elevation < 50 || elevation > 150))
            p.city = false;
        if (p.city && !p.railX && !p.railZ && !p.highX && !p.highZ) {
            c.level = c.terrainLevel(elevation);
            c.ground = c.baseY + 6 * c.level;
        }
    }
    // Scratch storage belongs to this worker. Recursive decoration, if
    // requested by another mod, must never overwrite a live outer tile.
    thread_local Tile scratch;
    thread_local bool busy = false;
    std::unique_ptr<Tile> nested;
    if (busy)
        nested = std::make_unique<Tile>();
    struct Guard {
        bool &flag;
        bool prior;
        ~Guard() { flag = prior; }
    } guard{busy, busy};
    busy = true;
    Tile &tile = nested ? *nested : scratch;
    tile.clear();
    r.catalog.generate(tile, c, seed, x, z, heights, p);
    if (tile.bottom > tile.top)
        return;
    std::array<std::unordered_map<string const *, Block const *>, 4> palette;
    auto resolve = [&](string const *s, int turns = 0) {
        auto [it, fresh] = palette[turns].try_emplace(s, nullptr);
        if (fresh)
            it->second = lookup(*s, turns);
        return it->second;
    };
    const int top = std::min(tile.top, int(source.getMaxHeight()) - 1);
    for (int y = std::max(tile.bottom, int(source.getMinHeight())); y <= top; ++y)
        for (int v = 0; v < 16; v++)
            for (int u = 0; u < 16; u++) {
                auto s = tile.at(u, y, v);
                if (!s)
                    continue;
                BlockPos pos(x * 16 + u, y, z * 16 + v);
                auto const &old = source.getBlock(pos);
                if ((s == &air && old.isAir()) ||
                    old.getBlockType().mBlockEntityType != BlockActorType::Undefined)
                    continue;
                if (s == &air || s == &water) {
                    auto const &original = old.getTypeName();
                    if (original == "minecraft:bedrock" || original == "minecraft:end_portal" ||
                        original == "minecraft:end_portal_frame" || original == "minecraft:end_gateway")
                        continue;
                }
                auto block = resolve(s, tile.rotation[(y + 64) * 256 + v * 16 + u]);
                if (!block)
                    continue;
                auto const &id = block->getTypeName();
                bool container = id == "minecraft:chest", monster = id == "minecraft:mob_spawner";
                auto mob =
                    monster ? r.pool.select(hash(seed, pos.x, pos.z, y + 64), s == &hardSpawner) : nullptr;
                if ((monster && !mob) ||
                    (!c.lighting &&
                     (id == "minecraft:glowstone" || id == "minecraft:torch" || id == "minecraft:lantern")))
                    block = resolve(&air);
                if (!block || &old == block)
                    continue;
                if (!source.setBlock(pos, *block, 0, nullptr, BlockChangeContext{}))
                    continue;
                if (mob) {
                    if (configureSpawner(source, pos, mob))
                        ++spawns;
                    else {
                        ++missed;
                        if (auto empty = resolve(&air))
                            source.setBlock(pos, *empty, 0, nullptr, BlockChangeContext{});
                    }
                }
                if (!container || !c.loot)
                    continue;
                if (container && (mix(p.key + 111) % 100 < c.emptyBuilding ||
                                  hash(seed, pos.x, pos.z, y + 99) % 100 < c.emptyChest))
                    continue;
                auto actor = source.getBlockEntity(pos);
                auto key = hash(seed, pos.x, pos.z, y + 64);
                if (actor && container && actor->getType() == BlockActorType::Chest) {
                    // Leave filling and TACZ eligibility to the normal deferred loot pipeline.
                    auto path = lootPath(r.catalog, divFloor(y - c.ground, 6), tile.railDungeon, key);
                    static_cast<ChestBlockActor *>(actor)->setLootTable(path, int(key & 0x7fffffff) | 1);
                    ++chests;
                } else
                    ++missed;
            }
    if (++generated == 1)
        Host::get().log().info("First city terrain generated at chunk {}, {}", x, z);
}
LL_AUTO_TYPE_INSTANCE_HOOK(CityPost, ll::memory::HookPriority::Low, OverworldGeneratorMultinoise,
                           &OverworldGeneratorMultinoise::$decorateWorldGenPostProcess, void,
                           Biome const &biome, LevelChunk &lc, BlockSource &source, Random &random) {
    origin(biome, lc, source, random);
    if (auto r = live.load()) {
        try {
            decorate(*r, lc, source, biome);
        } catch (std::exception const &e) {
            if (live.compare_exchange_strong(r, nullptr))
                Host::get().log().error("City generation stopped: {}", e.what());
        }
    }
}
LL_AUTO_TYPE_INSTANCE_HOOK(NetherCityPost, ll::memory::HookPriority::Low, NetherGenerator,
                           &NetherGenerator::$decorateWorldGenPostProcess, void, Biome const &biome,
                           LevelChunk &lc, BlockSource &source, Random &random) {
    origin(biome, lc, source, random);
    if (auto r = live.load(); r && r->cfg.nether) {
        try {
            decorate(*r, lc, source, biome);
        } catch (std::exception const &e) {
            if (live.compare_exchange_strong(r, nullptr))
                Host::get().log().error("City generation stopped: {}", e.what());
        }
    }
}
} // namespace lost
LL_REGISTER_MOD(lost::Host, lost::Host::get());
