#include <ll/api/event/server/ServerStartedEvent.h>
#include <ll/api/event/server/ServerStoppingEvent.h>
#include <ll/api/event/world/ServerLevelTickEvent.h>
#include <ll/api/event/player/PlayerInteractBlockEvent.h>
#include <ll/api/service/Bedrock.h>
#include <mc/world/actor/player/Player.h>
#include <mc/world/level/GeneratorType.h>
#include <mc/world/level/chunk/ChunkSource.h>
#include <mc/world/level/chunk/ChunkState.h>
#include <windows.h>
#include <bit>
#include "Spawn.h"
#include <mc/world/level/Tick.h>

// Optional API binding, checked against the public 0.16.0 x64 exports on both targets.
// A typed member pointer preserves the MSVC hidden return argument for DimensionType.
namespace more_dimensions {
class CustomDimensionManager {
  public:
    DimensionType addSimpleDimension(std::string const &, unsigned, GeneratorType);
};
} // namespace more_dimensions
namespace lost {
static std::atomic<int> cityDimension{-1};
static bool managed(int id, Settings const &cfg) {
    return id == 1 ? cfg.nether : id == 0 ? !cfg.dimensionOnly : (id > 2 && id == cityDimension.load());
}
struct Journey {
    int source, target;
    BlockPos bed;
    std::array<std::shared_ptr<LevelChunk>, 9> tickets;
    int age = 0;
    size_t cursor = 0;
    bool waiting = false;
};
static std::map<int64_t, Journey> trips;
static std::vector<ll::event::ListenerPtr> travelEvents;
struct SpawnSearch {
    SpawnCandidate candidate;
    int ticks = 0;
    std::array<std::shared_ptr<LevelChunk>, 9> tickets{};
};
static std::optional<SpawnSearch> search;
static void clearTravel() {
    allowedLevel.store(nullptr);
    expansionLevel.store(nullptr);
    search.reset();
    trips.clear();
    cityDimension = -1;
}
static void startSpawn() {
    auto r = live.load();
    auto level = ll::service::getLevel();
    if (!level || !r || !r->cfg.enabled || r->cfg.dimensionOnly || r->cfg.spawnMode == "vanilla")
        return;
    // Existing saves always retain their own spawn. Starting ticks are not proof of a new save.
    if (!level->mConstructedAsNewLevel)
        return;
    auto const &pos = level->getDefaultSpawn();
    auto target = spawnCandidate(r->cfg, level->getSeed(), divFloor(pos.x, 16), divFloor(pos.z, 16));
    if (!target) {
        Host::get().log().warn("No suitable spawn district found");
        return;
    }
    search = SpawnSearch{*target};
    Host::get().log().info("Checking new spawn district {}, {}", target->x, target->z);
}
static bool safeFloor(BlockSource &region, BlockPos pos) {
    if (!region.isSolidBlockingBlock(pos))
        return false;
    auto const &name = region.getBlock(pos).getTypeName();
    if (name.find("magma") != string::npos || name.ends_with("cactus") || name.ends_with("campfire") ||
        name.ends_with("glass") || name.ends_with("leaves") || name.ends_with("spawner"))
        return false;
    return region.getBlock(BlockPos(pos.x, pos.y + 1, pos.z)).isAir() &&
           region.getBlock(BlockPos(pos.x, pos.y + 2, pos.z)).isAir();
}
static bool advanceSpawn(Level &level) {
    auto r = live.load();
    if (!r)
        return true;
    auto dim = level.getDimension(DimensionType(0)).lock();
    if (!dim)
        return true;
    auto &region = dim->getBlockSourceFromMainChunkSource();
    auto &source = region.getChunkSource();
    int age = ++search->ticks;
    if (age > 240) {
        Host::get().log().warn("World spawn unchanged. Terrain did not load.");
        return true;
    }
    auto [x, z] = search->candidate;
    if (age <= 9) {
        int n = age - 1;
        search->tickets[n] = source.getOrLoadChunk(ChunkPos(x + n % 3 - 1, z + n / 3 - 1),
                                                   ChunkSource::LoadMode::Deferred, false);
        return false;
    }
    if (age % 5)
        return false;
    auto chunk = source.getAvailableChunk(ChunkPos(x, z));
    if (!chunk || chunk->mLoadState->load() != ChunkState::Loaded)
        return false;
    for (int radius = 0; radius <= 6; radius++)
        for (int i = -radius; i <= radius; i++)
            for (int j = -radius; j <= radius; j++) {
                if (std::max(abs(i), abs(j)) != radius)
                    continue;
                BlockPos pos(x * 16 + 8 + i, r->cfg.ground, z * 16 + 8 + j);
                bool wild = r->cfg.spawnMode == "wilderness";
                if (wild)
                    pos.y = std::min(317, region.getHeightmapPos(pos).y);
                for (int h = 0; h < (wild ? 6 : 9); ++h) {
                    if (!wild)
                        pos.y = r->cfg.baseY + h * 6;
                    else if (h)
                        --pos.y;
                    if (!safeFloor(region, pos))
                        continue;
                    level.setDefaultSpawn(BlockPos(pos.x, pos.y + 1, pos.z));
                    Host::get().log().info("New world spawn set to {}, {}, {}", pos.x, pos.y + 1, pos.z);
                    return true;
                }
            }
    Host::get().log().warn("New world spawn unchanged. No safe landing in the selected district.");
    return true;
}
static void registerCity() {
    auto runtime = live.load();
    if (!runtime || !runtime->cfg.enabled || !runtime->cfg.dimension)
        return;
    auto module = GetModuleHandleW(L"more-dimensions.dll");
    if (!module) {
        Host::get().log().warn("Lost city dimension requested but MoreDimensions is unavailable");
        return;
    }
    using Manager = more_dimensions::CustomDimensionManager;
    auto get = reinterpret_cast<Manager &(*)()>(
        GetProcAddress(module, "?getInstance@CustomDimensionManager@more_dimensions@@SAAEAV12@XZ"));
    auto proc = GetProcAddress(
        module, "?addSimpleDimension@CustomDimensionManager@more_dimensions@@QEAA?AUDimensionType@@AEBV?$"
                "basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@IW4GeneratorType@@@Z");
    if (!get || !proc) {
        Host::get().log().warn("Unsupported MoreDimensions API");
        return;
    }
    auto level = ll::service::getLevel();
    if (!level)
        return;
    auto add = std::bit_cast<decltype(&Manager::addSimpleDimension)>(proc);
    int id = (get().*add)("lostcities:lostcity", level->getSeed(), GeneratorType::Overworld);
    if (id <= 2)
        throw std::runtime_error("MoreDimensions returned a vanilla or invalid ID");
    cityDimension = id;
    Host::get().log().info("Registered lostcities:lostcity as {}", id);
}
static bool ritual(BlockSource &region, BlockPos b, string const &foundation) {
    auto name = [&](int dx, int dz, int dy = 0) -> string {
        BlockPos pos(b.x + dx, b.y + dy, b.z + dz);
        if (!region.hasChunksAt(pos, 0, false))
            return {};
        return region.getBlock(pos).getTypeName();
    };
    if (name(0, 0, -1) != foundation)
        return false;
    auto skull = [&](int x, int z) {
        auto id = name(x, z);
        return id == "minecraft:skull" || id.ends_with("_skull") || id.ends_with("_head");
    };
    for (auto [x, z] : std::array<std::pair<int, int>, 4>{{{0, 1}, {0, -1}, {1, 0}, {-1, 0}}}) {
        if (name(x, z) != name(0, 0) || name(x, z, -1) != foundation)
            continue;
        if (skull(-x, -z) && skull(2 * x, 2 * z) && skull(z, x) && skull(-z, -x) && skull(x + z, z + x) &&
            skull(x - z, z - x))
            return true;
    }
    return false;
}
static void bedClick(ll::event::PlayerInteractBlockEvent &e) {
    auto &player = e.self();
    if (e.isCancelled() || !e.block() || player.isClientSide() || cityDimension.load() < 3)
        return;
    auto const &id = e.block()->getTypeName();
    if (id != "minecraft:bed" && !id.ends_with("_bed"))
        return;
    int source = player.getDimensionId();
    if (source != 0 && source != cityDimension.load())
        return;
    auto runtime = live.load();
    if (!runtime || !ritual(player.getDimension().getBlockSourceFromMainChunkSource(), e.blockPos(),
                            runtime->cfg.bedBase))
        return;
    e.cancel();
    auto uid = player.getOrCreateUniqueID().rawID;
    if (trips.contains(uid))
        return;
    if (trips.size() >= 8) {
        player.sendMessage("Another crossing is in progress. Try again shortly.");
        return;
    }
    int target = source == 0 ? cityDimension.load() : 0;
    auto dest = player.getLevel().getOrCreateDimension(DimensionType(target)).lock();
    if (!dest) {
        player.sendMessage("Destination unavailable.");
        return;
    }
    trips.emplace(uid, Journey{source, target, e.blockPos(), {}});
    player.sendMessage("Looking for a safe landing...");
}
static bool advance(Level &level, int64_t uid, Journey &j) {
    auto *actor = level.fetchEntity(ActorUniqueID{uid}, false);
    if (!actor || !actor->isPlayer() || int(actor->getDimensionId()) != j.source)
        return true;
    auto &player = *static_cast<Player *>(actor);
    if (++j.age > 300) {
        player.sendMessage("Destination did not finish loading. You have stayed here.");
        return true;
    }
    if (!player.isAlive() || std::abs(player.getPosition().x - j.bed.x) > 8 ||
        std::abs(player.getPosition().z - j.bed.z) > 8)
        return true;
    auto dest = level.getDimension(DimensionType(j.target)).lock();
    if (!dest)
        return true;
    auto &region = dest->getBlockSourceFromMainChunkSource();
    auto &source = region.getChunkSource();
    ChunkPos center(j.bed);
    if (j.age <= 9) {
        int n = j.age - 1;
        j.tickets[n] = source.getOrLoadChunk(ChunkPos(center.x + n % 3 - 1, center.z + n / 3 - 1),
                                             ChunkSource::LoadMode::Deferred, false);
        return false;
    }
    auto loaded = source.getAvailableChunk(center);
    if (!loaded || loaded->mLoadState->load() != ChunkState::Loaded)
        return false;
    // A void destination can cost 236,250 collision probes per traveller.
    // Spread the search over ticks and retry skipped columns only while loading.
    auto const &columns = landingColumns();
    for (int budget = 0; budget < 8 && j.cursor < columns.size(); ++budget) {
        auto [u, v] = columns[j.cursor++];
        BlockPos pos(j.bed.x + u, j.bed.y, j.bed.z + v);
        auto chunk = source.getAvailableChunk(ChunkPos(pos));
        if (!chunk || chunk->mLoadState->load() != ChunkState::Loaded || !region.hasChunksAt(pos, 1, false)) {
            j.waiting = true;
            continue;
        }
        int top = std::min(int(region.getMaxHeight()) - 3, region.getHeightmapPos(pos).y);
        int bottom = std::max(-60, int(region.getMinHeight()));
        for (int y = top; y >= bottom; --y) {
            pos.y = y;
            if (!safeFloor(region, pos))
                continue;
            player.teleport(Vec3(pos.x + .5f, float(y + 1), pos.z + .5f), DimensionType(j.target));
            return true;
        }
    }
    if (j.cursor < columns.size())
        return false;
    if (j.waiting) {
        j.cursor = 0;
        j.waiting = false;
        return false;
    }
    player.sendMessage("No safe landing was found. You have stayed here.");
    return true;
}
static void beginTravel() {
    using namespace ll::event;
    auto &bus = EventBus::getInstance();
    travelEvents.push_back(bus.emplaceListener<ServerStartedEvent>([](ServerStartedEvent &) {
        clearTravel();
        generated = chests = spawns = missed = 0;
        panesChecked = panesConnected = paneErrors = 0;
        totalMicros = peakMicros = costlyChunks = 0;
        try {
            auto runtime = live.load();
            auto level = ll::service::getLevel();
            if (!runtime || !runtime->cfg.enabled || !level || !level->hasLevelStorage())
                return;
            bool fresh = level->mConstructedAsNewLevel;
            auto path = level->getLevelStorage().getFullPath().value;
            auto access = worldAccess(fs::u8path(path), fresh, runtime->cfg.existingWorlds);
            if (access == Access::Protected) {
                Host::get().log().info("World protected. No valid LostCities marker, new={}", fresh);
                return;
            }
            if (access == Access::NewChunks) {
                expansionLevel.store(&*level);
                Host::get().log().info("Existing world: new chunks only. Editor and spawn changes disabled.");
                return;
            }
            Host::get().log().info("City world verified, new={}", fresh);
            allowedLevel.store(&*level);
            registerCity();
            startSpawn();
        } catch (std::exception const &e) {
            Host::get().log().error("World setup failed: {}", e.what());
        }
    }));
    travelEvents.push_back(
        bus.emplaceListener<ServerStoppingEvent>([](ServerStoppingEvent &) { clearTravel(); }));
    auto runtime = live.load();
    if (!runtime || (!runtime->cfg.dimension && runtime->cfg.spawnMode == "vanilla"))
        return;
    travelEvents.push_back(bus.emplaceListener<PlayerInteractBlockEvent>([](PlayerInteractBlockEvent &e) {
        try {
            bedClick(e);
        } catch (std::exception const &ex) {
            Host::get().log().error("Bed transfer failed: {}", ex.what());
        }
    }));
    travelEvents.push_back(bus.emplaceListener<ServerLevelTickEvent>([](ServerLevelTickEvent &e) {
        if (search) {
            try {
                if (advanceSpawn(e.level()))
                    search.reset();
            } catch (std::exception const &ex) {
                search.reset();
                Host::get().log().error("Spawn search failed: {}", ex.what());
            }
        }
        for (auto it = trips.begin(); it != trips.end();) {
            bool done = true;
            try {
                done = advance(e.level(), it->first, it->second);
            } catch (std::exception const &ex) {
                Host::get().log().error("Destination unavailable: {}", ex.what());
            }
            if (done)
                it = trips.erase(it);
            else
                ++it;
        }
    }));
}
static void endTravel() {
    for (auto &p : travelEvents)
        if (p)
            ll::event::EventBus::getInstance().removeListener(p);
    travelEvents.clear();
    clearTravel();
}
} // namespace lost
