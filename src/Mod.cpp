#include <ll/api/mod/RegisterHelper.h>
#include <ll/api/memory/Hook.h>
#include <mc/world/level/levelgen/v1/OverworldGeneratorMultinoise.h>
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
#include "City.h"

namespace lost {
namespace fs = std::filesystem;
struct Runtime {
    Catalog catalog;
    Settings cfg;
    Runtime(Json data, Json const &config) : catalog(std::move(data)), cfg(config) {}
};
static std::atomic<std::shared_ptr<Runtime const>> live;
static std::atomic_uint generated{}, chests{}, spawns{}, missed{};
class Host {
    ll::mod::NativeMod &mod = *ll::mod::NativeMod::current();

  public:
    static Host &get() {
        static Host self;
        return self;
    }
    auto &log() { return mod.getLogger(); }
    bool load() { return true; }
    bool enable() {
        try {
            auto dir = mod.getModDir();
            fs::create_directories(mod.getConfigDir());
            auto file = mod.getConfigDir() / "config.json";
            if (!fs::exists(file))
                fs::copy_file(dir / "defaults.json", file);
            auto j = Json::parse(std::ifstream(dir / "defaults.json"));
            j.update(Json::parse(std::ifstream(file)));
            auto r = std::make_shared<Runtime>(Json::parse(std::ifstream(dir / "catalog.json")), j);
            log().info("fABs LostCities | profile={} enabled={} parts={}", r->cfg.profile, r->cfg.enabled,
                       r->catalog.data.at("parts").size());
            live.store(r);
            return true;
        } catch (std::exception const &e) {
            log().error("Cannot load LostCities: {}", e.what());
            return false;
        }
    }
    bool disable() {
        live.store(nullptr);
        log().info("Chunks={} loot tables={} spawners={} missed actors={}", generated.load(), chests.load(),
                   spawns.load(), missed.load());
        return true;
    }
};
static Block const *lookup(string raw) {
    if (raw.starts_with("minecraft:"))
        raw.erase(0, 10);
    auto name = raw.substr(0, raw.find('['));
    static std::map<string, string> const aliases = {{"bricks", "brick_block"},
                                                     {"powered_rail", "golden_rail"},
                                                     {"spawner", "mob_spawner"},
                                                     {"potted_cactus", "flower_pot"},
                                                     {"wall_torch", "torch"},
                                                     {"redstone_wall_torch", "redstone_torch"},
                                                     {"cobweb", "web"},
                                                     {"infested_stone_bricks", "stone_bricks"},
                                                     {"stone_stairs", "cobblestone_stairs"},
                                                     {"quartz_bricks", "quartz_block"},
                                                     {"diorite_wall", "cobblestone_wall"}};
    if (auto it = aliases.find(name); it != aliases.end())
        name = it->second;
    if (raw.find("type=double") != string::npos)
        name = "smooth_stone";
    HashedString id("minecraft:" + name);
    ushort meta = 0;
    auto has = [&](char const *sub) { return raw.find(sub) != string::npos; };
    if (name.ends_with("_stairs"))
        meta = (has("west") ? 1 : has("south") ? 2 : has("north") ? 3 : 0) + (has("half=top") ? 4 : 0);
    else if (name == "ladder" || name == "chest")
        meta = has("south") ? 3 : has("west") ? 4 : has("east") ? 5 : 2;
    else if (name == "rail" || name == "golden_rail") {
        meta = has("east_west")         ? 1
               : has("ascending_east")  ? 2
               : has("ascending_north") ? 4
               : has("ascending_south") ? 5
               : has("south_east")      ? 6
               : has("south_west")      ? 7
               : has("north_west")      ? 8
               : has("north_east")      ? 9
                                        : 0;
        if (has("powered=true"))
            meta += 8;
    }
    if (meta)
        if (auto v = Block::tryGetFromRegistry(id, meta))
            return &*v;
    if (auto v = Block::tryGetFromRegistry(id))
        return &*v;
    if (auto v = Block::tryGetFromRegistry(HashedString("minecraft:stone")))
        return &*v;
    return nullptr;
}
static void decorate(Runtime const &r, LevelChunk &lc, BlockSource &source, Biome const &biome) {
    if (!r.cfg.enabled || int(source.getDimensionId()) != 0 || source.getLevel().isClientSide())
        return;
    auto c = r.cfg;
    int x = lc.mPosition->x, z = lc.mPosition->z;
    Key seed = source.getLevel().getSeed();
    Plan p(c, seed, x, z);
    bool wild = !p.city && !p.highX && !p.highZ && !p.railX && !p.railZ && !c.cave && !c.floating &&
                !c.spheres && !c.desert && !c.flood;
    if (wild && !(p.hub && c.railways && p.dz == -1 && abs(p.dx) == p.radius + 1) &&
        (!c.scattered ||
         (p.key % 250 != 0 && hash(seed, x - mod(x, 2), z - mod(z, 2), 25) % 80 != 0 && p.dz != 1)))
        return;
    std::array<int, 256> heights;
    for (int i = 0; i < 256; i++)
        heights[i] = source.getHeightmapPos(BlockPos(x * 16 + i % 16, 0, z * 16 + i / 16)).y;
    Tile tile;
    c.desertPalette = c.desert || biome.mHash->getString().find("desert") != string::npos;
    r.catalog.generate(tile, c, seed, x, z, heights, p);
    if (tile.bottom > tile.top)
        return;
    std::unordered_map<string const *, Block const *> palette;
    auto resolve = [&](string const *s) {
        auto [it, fresh] = palette.try_emplace(s, nullptr);
        if (fresh)
            it->second = lookup(*s);
        return it->second;
    };
    for (int y = tile.bottom; y <= tile.top; ++y)
        for (int v = 0; v < 16; v++)
            for (int u = 0; u < 16; u++) {
                auto s = tile.at(u, y, v);
                if (!s)
                    continue;
                auto block = resolve(s);
                if (!block)
                    continue;
                auto const &id = block->getTypeName();
                bool container = id == "minecraft:chest", monster = id == "minecraft:mob_spawner";
                if ((monster && !c.spawners) ||
                    (!c.lighting &&
                     (id == "minecraft:glowstone" || id == "minecraft:torch" || id == "minecraft:lantern")))
                    block = resolve(&air);
                BlockPos pos(x * 16 + u, y, z * 16 + v);
                if (!block)
                    continue;
                auto const &old = source.getBlock(pos);
                if (&old == block || old.getBlockType().mBlockEntityType != BlockActorType::Undefined)
                    continue;
                if (!source.setBlock(pos, *block, 0, nullptr, BlockChangeContext{}))
                    continue;
                if (!(container && c.loot) && !(monster && c.spawners))
                    continue;
                if (container && (mix(p.key + 111) % 100 < c.emptyBuilding ||
                                  hash(seed, pos.x, pos.z, y + 99) % 100 < c.emptyChest))
                    continue;
                auto actor = source.getBlockEntity(pos);
                auto key = hash(seed, pos.x, pos.z, y + 64);
                if (actor && container && actor->getType() == BlockActorType::Chest) {
                    // Leave filling and TACZ eligibility to the normal deferred loot pipeline.
                    static string const tables[] = {"loot_tables/chests/simple_dungeon.json",
                                                    "loot_tables/chests/abandoned_mineshaft.json",
                                                    "loot_tables/chests/stronghold_corridor.json"};
                    static_cast<ChestBlockActor *>(actor)->setLootTable(tables[key % 3],
                                                                        int(key & 0x7fffffff) | 1);
                    ++chests;
                } else if (actor && monster && actor->getType() == BlockActorType::MobSpawner) {
                    auto *spawner = static_cast<MobSpawnerBlockActor *>(actor)->mSpawner.get();
                    if (spawner) {
                        spawner->setEntityId(ActorDefinitionIdentifier(
                            s == &hardSpawner ? (key % 2 ? "minecraft:blaze" : "minecraft:witch")
                                              : (key % 3 == 0   ? "minecraft:skeleton"
                                                 : key % 3 == 1 ? "minecraft:spider"
                                                                : "minecraft:zombie")));
                        ++spawns;
                    } else
                        ++missed;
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
} // namespace lost
LL_REGISTER_MOD(lost::Host, lost::Host::get());
