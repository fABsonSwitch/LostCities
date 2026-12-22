#include "../src/Placement.h"
#include "../src/Spawn.h"
#include "../src/Spawners.h"
#include "../src/WorldGate.h"
#include <chrono>
#include <fstream>
#include <bit>
#include <iostream>
#include <cassert>
using namespace lost;
int main() try {
    std::cout << std::unitbuf;
    for (unsigned i = 0; i < 16; ++i) {
        unsigned data = (i & 1 ? paneConnection(0, -1) : 0) | (i & 2 ? paneConnection(1, 0) : 0) |
                        (i & 4 ? paneConnection(0, 1) : 0) | (i & 8 ? paneConnection(-1, 0) : 0);
        assert(data == i);
    }
    Catalog cat(Json::parse(std::ifstream("catalog.json")));
    auto defaults = Json::parse(std::ifstream("defaults.json"));
    auto menu = Json::parse(std::ifstream("modmenu.json"));
    Settings cfg(defaults);
    assert(!cfg.existingWorlds);
    auto old = defaults;
    old.erase("existingWorlds");
    assert(!Settings(old).existingWorlds);
    old["existingWorlds"] = true;
    assert(Settings(old).existingWorlds);
    assert(cfg.emptyChest == 0 && cfg.emptyBuilding == 0 && cfg.loot);
    {
        namespace fs = std::filesystem;
        auto tmp = fs::temp_directory_path() /
                   ("lostcities-test-" +
                    std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
        if (!fs::create_directory(tmp))
            throw std::runtime_error("Test directory already exists");
        auto marker = tmp / "fabs-lostcities.world";
        auto cityWorld = [](const fs::path &p, bool fresh) {
            return worldAccess(p, fresh, false) == Access::City;
        };
        assert(worldAccess(tmp, false, true) == Access::Protected);
        assert(!cityWorld(tmp, true));
        fs::create_directory(tmp / "db");
        assert(!cityWorld(tmp, false));
        assert(worldAccess(tmp, false, false) == Access::Protected);
        assert(worldAccess(tmp, false, true) == Access::NewChunks);
        assert(worldAccess(tmp, false, false) == Access::Protected);
        assert(!fs::exists(marker));
        assert(cityWorld(tmp, true));
        assert(cityWorld(tmp, false) && !cityWorld(tmp / "db", false));
        assert(worldAccess(tmp, false, true) == Access::City);
        std::ofstream(marker) << "invalid";
        assert(worldAccess(tmp, false, true) == Access::Protected);
        assert(!cityWorld(tmp, false) && !cityWorld(tmp, true));
        fs::remove(marker);
        fs::remove(tmp / "db");
        fs::remove(tmp);
    }
    // Test the full matrix, including stale witch settings from another install.
    constexpr char const *mobs[] = {"minecraft:zombie", "minecraft:skeleton", "minecraft:spider",
                                    "minecraft:blaze", "minecraft:witch"};
    constexpr char const *switches[] = {"allowZombie", "allowSkeleton", "allowSpider", "allowBlaze",
                                        "allowWitch"};
    for (bool loaded : {false, true})
        for (bool automatic : {false, true})
            for (unsigned mask = 0; mask < 32; mask++) {
                auto flags = defaults;
                flags["zombiesOnlyWithUndead"] = automatic;
                for (int i = 0; i < 5; i++)
                    flags[switches[i]] = bool(mask & (1u << i));
                SpawnerPool pool(cfg, flags, loaded);
                unsigned expected = automatic && loaded ? 1 : mask & (loaded ? 31 : 15);
                unsigned found = 0;
                for (bool hard : {false, true})
                    for (int k = 0; k < 128; k++) {
                        auto selected = pool.select(k, hard);
                        if (!expected) {
                            assert(!selected);
                            continue;
                        }
                        assert(selected);
                        int original = hard ? (k % 2 ? 3 : 4) : (k % 3 + 1) % 3;
                        if (expected & (1 << original))
                            assert(string(selected) == mobs[original]);
                        for (int i = 0; i < 5; i++)
                            if (string(selected) == mobs[i])
                                found |= 1u << i;
                    }
                assert(found == expected);
            }
    for (bool loaded : {false, true}) {
        for (auto key : {"profile", "spawners"}) {
            auto disabled = defaults;
            if (string(key) == "profile")
                disabled[key] = "safe";
            else
                disabled[key] = false;
            SpawnerPool pool(Settings(disabled), disabled, loaded);
            assert(!pool.select(17, true) && !pool.select(12, false));
        }
        SpawnerPool legacy(cfg, Json::object(), loaded);
        SpawnerPool current(cfg, defaults, loaded);
        for (bool hard : {false, true})
            for (int k = 0; k < 100; k++) {
                assert(string(legacy.select(k, hard)) == current.select(k, hard));
                if (loaded)
                    assert(string(current.select(k, hard)) == "minecraft:zombie");
                else
                    assert(string(current.select(k, hard)) != "minecraft:witch");
            }
    }
    std::cout << "Spawner combinations, Safe and legacy defaults passed\n";
    // Recorded from the 26.4-13.0.1 street planner, rarity map, building
    // generator and the two DamageArea random streams. Compare the four
    // streams separately so failures identify the changed subsystem.
    for (auto row :
         std::array<std::array<Key, 5>, 3>{{{276, 0xf618d9380bf15c31ULL, 0xf6a714e6d8081a6bULL,
                                             0xa69ca2551a30fc74ULL, 0xdaf4b0ef5cb45a02ULL},
                                            {Key(-79), 0xb62b61cf89869d3bULL, 0x1cdf568ed12afbd4ULL,
                                             0x334ae074d2002d48ULL, 0xc23cd1ed60e63f2dULL},
                                            {1234567890, 0xd4fa6854203e0477ULL, 0x06e88cdae8b2eeb5ULL,
                                             0x14fb7e6eff11a61cULL, 0x06ddf86b91b0c3feULL}}}) {
        Key seed = row[0], street = 1, noise = 1, rng = 1, blasts = 1;
        for (int x = -96; x <= 96; x++)
            for (int z = -96; z <= 96; z++) {
                street = street * 31 + streetAt(cfg, seed, x, z).rank;
                noise = noise * 31 + std::bit_cast<uint32_t>(largeFactor(seed, x, z));
                rng = rng * 31 + BuildingRandom(seed, x, z).bound(100000);
                for (bool big : {false, true}) {
                    auto e = explosionAt(cfg, seed, x, z, 0, big);
                    if (e.radius)
                        for (int value : {e.radius, e.x, e.y, e.z})
                            blasts = blasts * 31 + value;
                }
            }
        std::cout << std::hex << street << " " << noise << " " << rng << " " << blasts << std::dec << "\n";
        if (street != row[1] || noise != row[2] || rng != row[3] || blasts != row[4])
            throw std::runtime_error("Java stream mismatch");
    }
    for (auto [seed, expected] : std::array<std::pair<Key, Key>, 3>{{{276, 0x6b43887eea277cbdULL},
                                                                     {Key(-79), 0xdfbe33a89c712e85ULL},
                                                                     {1234567890, 0xc4fc7de62d60ed1aULL}}}) {
        Key signature = 1;
        for (int x = -96; x <= 96; x++)
            for (int z = -96; z <= 96; z++)
                signature = signature * 31 + highwayAt(cfg, seed, x, z);
        std::cout << "Intercity routes " << std::hex << signature << std::dec << "\n";
        if (signature != expected)
            throw std::runtime_error("Java highway mismatch");
    }
    for (auto row :
         std::array<std::array<Key, 3>, 3>{{{276, 0x4ba66ecc8b178e65ULL, 0xe6944d63c0f8a37dULL},
                                            {Key(-79), 0xa6268c146e0ed57eULL, 0x43ea2176037dc7b2ULL},
                                            {1234567890, 0x4ed977e73936a38dULL, 0x5c9beb180a659128ULL}}}) {
        auto const &field = ruinField(row[0]);
        Key heights = 1, growth = 1;
        for (int x = -8; x <= 8; x++)
            for (int z = -8; z <= 8; z++)
                for (int v = 0; v < 16; v++)
                    for (int u = 0; u < 16; u++) {
                        heights = heights * 31 + field.cut(x, z, u, v);
                        growth = growth * 31 + field.growth(x, z, u, v, 2);
                    }
        std::cout << "Ruin height and leaves " << std::hex << heights << " " << growth << std::dec << "\n";
        if (heights != row[1] || growth != row[2])
            throw std::runtime_error("Java ruin field mismatch");
    }
    assert(cfg.profile == "default");
    for (int level = 0; level < 8; ++level) {
        assert(cfg.terrainLevel(74 + 8 * level) == level);
        assert(cfg.terrainLevel(75 + 8 * level) == level + 1);
    }
    assert(cfg.terrainLevel(180) == 8);
    assert(cfg.dungeonChance == 1 && cfg.fountainChance == 5 && cfg.frontChance == 20 &&
           cfg.doorChance == 60);
    auto large = defaults;
    large["profile"] = "largecities";
    Settings l(large);
    assert(l.large && l.high == 9 && l.threshold == 10 && l.building == 40 && l.lighting);
    auto noDamage = defaults;
    noDamage["profile"] = "nodamage";
    Settings nd(noDamage);
    assert(!nd.craters && !nd.miniCraters && !nd.ruins);
    for (int n = -100; n <= 100; n++) {
        assert(!explosionAt(nd, 276, n, -n, 0, true).radius);
        assert(!explosionAt(nd, 276, n, -n, 0, false).radius);
    }
    assert(stateData("barrel", "barrel[facing=east]", 2) == 4);
    assert(stateData("smooth_stone_slab", "smooth_stone_slab[type=top]", 0) == 8);
    assert(stateData("lantern", "lantern[hanging=true]", 0) == 1);

    assert(!isCenter(cfg, 0, 0));
    for (auto [x, z, r] : std::vector<std::array<int, 3>>{{-20, -6, 99},
                                                          {-19, -14, 91},
                                                          {-16, 8, 91},
                                                          {-14, -14, 88},
                                                          {-12, -2, 112},
                                                          {-9, 8, 113},
                                                          {-8, -8, 55},
                                                          {-7, -3, 99}}) {
        assert(isCenter(cfg, x, z) && radiusAt(cfg, x, z) == r);
    }
    assert(cfg.ground == 71 && cfg.ruins == 5 && cfg.high == 8 && !cfg.lighting);
    auto safe = defaults;
    safe["profile"] = "safe";
    assert(!Settings(safe).spawners && !Settings(safe).loot);
    auto zero = defaults;
    zero["frequency"] = 0;
    for (int i = -10; i <= 10; i++)
        assert(!Plan(Settings(zero), 1, i, i).city);
    assert(cfg.spawnMode == "vanilla" && cfg.spawnRadius == 32);
    Settings choice(defaults);
    choice.origin = true;
    choice.building = 100;
    for (auto mode : {"city", "building", "wilderness"}) {
        choice.spawnMode = mode;
        auto target = spawnCandidate(choice, 276, 0, 0);
        assert(target);
        Plan p(choice, 276, target->x, target->z);
        if (choice.spawnMode == "city")
            assert(p.city && (p.streetX || p.streetZ) && !p.highX && !p.highZ);
        if (choice.spawnMode == "building")
            assert(p.city && !p.streetX && !p.streetZ);
        if (choice.spawnMode == "wilderness")
            assert(!p.city && !p.highX && !p.highZ && !p.railX && !p.railZ);
    }
    choice.spawnMode = "building";
    choice.building = 0;
    choice.spawnRadius = 4;
    assert(!spawnCandidate(choice, 276, 0, 0));
    std::cout << "Java centre and radius fixtures matched\n";
    std::array<int, 256> elevation;
    elevation.fill(69);
    int count = 0, loot = 0, spawners = 0;
    auto pal = cat.base(123, false);
    for (auto const &[id, part] : cat.data.at("parts").items()) {
        Tile t;
        cat.stamp(t, pal, id, 72, 123);
        bool blank = true;
        for (auto const &layer : part.at("slices"))
            for (auto const &row : layer)
                if (row.get<string>().find_first_not_of(' ') != string::npos)
                    blank = false;
        assert(blank == (t.top < 72));
        ++count;
        for (auto *s : t.cells)
            if (s) {
                loot += s->starts_with("minecraft:chest");
                spawners += s->starts_with("minecraft:spawner") || s == &hardSpawner;
            }
    }
    assert(count == 207 && loot > 0 && spawners > 0);
    std::cout << count << " parts, " << loot << " chest and " << spawners << " spawner cells\n";
    assert(junction(3).name == "bend" && junction(3).turns == 1);
    for (int angle = 0; angle < 4; ++angle) {
        assert(junction(rotateMask(11, angle)).turns == angle);
        assert(junction(rotateMask(12, angle), true).turns == angle);
    }
    assert(stateData("ladder", "ladder[facing=north]", 1) == 5);
    assert(stateData("rail", "rail[shape=east_west]", 1) == 0);
    assert(stateData("rail", "rail[shape=ascending_east]", 3) == 4);
    assert(stateData("golden_rail", "powered_rail[shape=north_south,powered=true]", 1) == 9);
    Tile overlay;
    overlay.put(1, 72, 1, brick);
    cat.stamp(overlay, pal, "shopping11_in_3", 72, 1);
    assert(overlay.at(1, 72, 1) == &brick);
    cat.stamp(overlay, pal, "highway_tunnel", 71, 1);
    assert(overlay.at(7, 72, 7) == &air);
    bool highLoot = false, railLoot = false;
    for (int i = 0; i < 256; ++i) {
        highLoot |= lootPath(cat, 5, false, i).find("fabs_lostcities/city") != string::npos;
        railLoot |= lootPath(cat, 0, true, i).find("fabs_lostcities/rail_dungeon") != string::npos;
        assert(lootPath(cat, 0, false, i).find("fabs_lostcities") == string::npos);
    }
    assert(highLoot && railLoot);
    // Crossing, platform, water and the two mirrored approaches to an open station.
    auto tracks = cfg;
    tracks.origin = true;
    tracks.frequency = 100;
    tracks.craters = tracks.miniCraters = tracks.debris = tracks.foliage = 0;
    tracks.highways = false;
    auto segment = [&](int x, int z, Key seed) {
        Tile t;
        cat.generate(t, tracks, seed, x, z, elevation, Plan(tracks, seed, x, z));
        return t;
    };
    auto isRail = [](Tile const &tile, int u, int y, int v) {
        auto cell = tile.at(u, y, v);
        return cell && cell->find("rail[") != string::npos;
    };
    auto cross = segment(14, 9, 276);
    assert(isRail(cross, 8, 54, 0) && isRail(cross, 8, 54, 15));
    assert(*cross.at(8, 54, 5) == "minecraft:rail[shape=north_east]");
    assert(*cross.at(1, 54, 7) == "minecraft:powered_rail[powered=true,shape=east_west]");
    auto bend = segment(4, -1, 276);
    assert(isRail(bend, 7, 54, 0) && isRail(bend, 15, 54, 5) && !isRail(bend, 0, 54, 5));
    assert(*bend.at(7, 54, 5) == "minecraft:rail[shape=north_east]");
    auto single = segment(6, 9, 276), dual = segment(6, -1, 276);
    assert(isRail(single, 0, 54, 7) && !isRail(single, 0, 54, 5));
    assert(!isRail(dual, 0, 54, 7) && isRail(dual, 0, 54, 5));
    auto next = segment(16, 9, 276);
    for (int lane : {5, 7, 9})
        assert(isRail(next, 0, 54, lane) && isRail(next, 15, 54, lane));
    Key slopeSeed = 0;
    while (!platformAt(tracks, slopeSeed, -1, 9, 0).surface ||
           platformAt(tracks, slopeSeed, -2, 9, -1).extension ||
           platformAt(tracks, slopeSeed, 0, 9, 1).extension)
        ++slopeSeed;
    for (int x = 3; x <= 7; ++x) {
        auto t = segment(x - 6, 9, slopeSeed);
        for (int lane : {5, 7, 9}) {
            assert(isRail(t, 0, x == 3 ? 54 : x == 4 || x == 7 ? 66 : 72, lane));
            assert(isRail(t, 15, x == 7 ? 54 : x == 3 || x == 6 ? 66 : 72, lane));
        }
    }
    std::cout << "Rail junction and both slopes matched\n";
    // One-sided extensions must delay both ramps, including the mirrored approach.
    for (int dir : {-1, 1})
        for (bool surface : {true, false}) {
            Key seed = 0;
            while (seed < 500) {
                auto platform = platformAt(tracks, seed, -1 + dir, 9, dir);
                if (platform.extension && platform.surface == surface)
                    break;
                ++seed;
            }
            assert(seed < 500);
            auto t = segment(-1 + dir, 9, seed);
            assert(isRail(t, 0, surface ? 72 : 54, 7) && isRail(t, 15, surface ? 72 : 54, 7));
            if (surface) {
                auto slope = segment(-1 + 2 * dir, 9, seed);
                assert(isRail(slope, dir > 0 ? 0 : 15, 72, 7) && isRail(slope, dir > 0 ? 15 : 0, 66, 7));
                auto outer = segment(-1 + 3 * dir, 9, seed);
                assert(isRail(outer, dir > 0 ? 0 : 15, 66, 7) && isRail(outer, dir > 0 ? 15 : 0, 54, 7));
            }
        }
    auto rareJson = defaults;
    rareJson["profile"] = "rarecities";
    Settings rare(rareJson);
    rare.highways = false;
    // RailChunkType ordinals, lane counts and levels from RailProbe on flat terrain.
    for (bool sparse : {false, true}) {
        auto const &model = sparse ? rare : tracks;
        Key signature = 1;
        for (int x = -96; x <= 96; x++)
            for (int z = -96; z <= 96; z++) {
                Plan p(model, 276, x, z);
                int kind = 0, lanes = 0, level = 0;
                if (p.railX || p.railZ) {
                    level = -3;
                    lanes = p.railZ ? (p.railX && !p.railBend ? 3 : 1) : p.tracks;
                    if (p.railZ)
                        kind = !p.railX ? 10 : p.railBend ? 11 : 9;
                    else if (p.railEnd)
                        kind = 12;
                    else {
                        auto platform = platformAt(model, 276, x, z, p.stationDelta);
                        if (platform.extension)
                            kind = platform.surface ? 3 : 4;
                        else if (!p.stationDelta && p.city)
                            kind = platform.surface ? 1 : 2;
                        else if (platform.surface && platform.distance == 1)
                            kind = 6;
                        else if (platform.surface && platform.distance == 2)
                            kind = 7;
                        else
                            kind = 8;
                        if (kind == 1 || kind == 3)
                            level = 0;
                        if (kind == 6)
                            level = -1;
                    }
                }
                for (int v : {kind, lanes, level})
                    signature = 31 * signature + v;
            }
        std::cout << "Rail sparse=" << sparse << " " << std::hex << signature << std::dec << "\n";
        if (signature != (sparse ? 0xcaae0d3152b918b2ULL : 0x52978f4101809ddbULL))
            throw std::runtime_error("Java rail planner mismatch");
    }
    bool left = false, right = false, absent = false;
    for (int x = -401; x <= 399; x += 10)
        for (int z = -401; z <= 399; z += 10) {
            Plan p(rare, 276, x, z);
            absent |= !p.railX;
            if (!p.railEnd)
                continue;
            left |= p.railEnd == -1;
            right |= p.railEnd == 1;
            assert(Plan(rare, 276, x + p.railEnd, z).railX);
            assert(!Plan(rare, 276, x - p.railEnd, z).railX);
        }
    assert(left && right && absent);
    auto lots = tracks;
    lots.doorChance = lots.building = 100;
    lots.complexes = lots.ruins = 0;
    lots.low = lots.high = 3;
    lots.railways = lots.terrainLevels = false;
    bool door = false, passage = false;
    for (int x = -8; x < 8; x++)
        for (int z = -8; z < 8; z++) {
            Plan l(lots, 276, x, z), r(lots, 276, x + 1, z);
            if (!buildingLot(lots, 276, x, z, l))
                continue;
            Tile a;
            cat.generate(a, lots, 276, x, z, elevation, l);
            auto lower = a.at(15, 72, 7);
            if (!buildingLot(lots, 276, x + 1, z, r)) {
                if (lower && lower->starts_with("wooden_door@")) {
                    door = true;
                    assert(a.at(15, 73, 7) && a.at(15, 73, 8) && *a.at(15, 73, 7) != *a.at(15, 73, 8));
                }
            } else if (a.at(15, 78, 7) == &air && a.at(15, 78, 8) == &air) {
                Tile b;
                cat.generate(b, lots, 276, x + 1, z, elevation, r);
                assert(b.at(0, 78, 7) == &air && b.at(0, 78, 8) == &air);
                passage = true;
            }
        }
    assert(passage && door);
    auto spaceJson = defaults;
    spaceJson["profile"] = "space";
    Settings space(spaceJson);
    bool station = false;
    for (int i = -56; i < 56; i += 16) {
        auto dome = sphereAt(space, 276, i, 8);
        assert(dome.x >= i * 16 - 8 && dome.x < i * 16 + 8 && dome.radius >= 50 && dome.radius < 98);
        for (int x = i - 8; x < i + 8; ++x) {
            Plan p(space, 276, x, 8);
            if (p.city)
                assert(p.dome.inside(x, 8));
            if (p.monoStation >= 0) {
                station = true;
                assert(p.dome.inside(x, 8));
            }
        }
    }
    assert(station);
    std::array<bool, 625> seen{};
    int previous = 0;
    for (auto [x, z] : landingColumns()) {
        int radius = std::max(std::abs(x), std::abs(z));
        assert(radius >= previous && radius <= 12);
        auto index = (x + 12) * 25 + z + 12;
        assert(!seen[index]);
        seen[index] = true;
        previous = radius;
    }
    Tile reusable;
    reusable.put(0, -64, 0, brick, 1, true);
    reusable.put(15, 319, 15, rock, 3, true);
    reusable.railDungeon = true;
    reusable.clear();
    assert(!reusable.at(0, -64, 0) && !reusable.at(15, 319, 15) && !reusable.railDungeon &&
           !reusable.bars.back() && !reusable.rotation.front());
    std::cout << "Station extensions, sparse routes, doorways, domes and landing search matched\n";
    bool oil = false, cabin = false, tower = false;
    for (int x = -120; x <= 120; x++)
        for (int z = -120; z <= 120; z++) {
            auto site = cat.scatter(276, x, z);
            auto ocean = cat.scatter(276, x, z, true);
            if (!ocean.u && !ocean.v && cat.scattered(ocean, true, 0) == "oilrig") {
                oil = true;
                for (int u = 0; u < 2; u++)
                    for (int v = 0; v < 2; v++) {
                        auto other = cat.scatter(276, x + u, z + v, true);
                        assert(other.u == u && other.v == v && cat.scattered(other, true, 0) == "oilrig");
                    }
            }
            cabin |= cat.scattered(site, false, 2) == "cabin";
            tower |= cat.scattered(site, false, 3) == "radiotower";
            assert(cat.scattered(site, false, 4).empty());
        }
    assert(oil && cabin && tower);
    int chunks = 0;
    for (auto const &choice : menu["config"]["files"][0]["sections"][0]["options"][1]["choices"]) {
        auto j = defaults;
        j["profile"] = choice["value"];
        j["spawnCity"] = true;
        j["minRadius"] = 128;
        Settings c(j);
        for (int z = -3; z <= 3; z++)
            for (int x = -3; x <= 3; x++) {
                auto run = [&](Tile &t) {
                    Plan p(c, 276, x, z);
                    if (!p.city)
                        throw std::runtime_error(c.profile);
                    cat.generate(t, c, 276, x, z, elevation, p);
                };
                Tile a, b;
                run(a);
                run(b);
                assert(a.cells == b.cells && a.rotation == b.rotation && a.bottom >= -64 && a.top < 320 &&
                       a.bottom <= a.top);
                ++chunks;
            }
    }
    for (int x = -500; x <= 500; ++x) {
        Plan a(cfg, 789, x, 0), b(cfg, 789, x + 1, 0);
        assert(!a.highX || a.streetX);
        assert(!b.highZ || b.streetZ);
        assert(mod(x, 4) >= 0 && mod(x, 4) < 4);
    }
    std::cout << chunks << " repeatable chunks across all profiles\n";
} catch (std::exception const &e) {
    std::cerr << "Failure: " << e.what() << "\n";
    return 1;
}
