#include "../src/Placement.h"
#include "../src/Spawn.h"
#include <fstream>
#include <bit>
#include <iostream>
#include <cassert>
using namespace lost;
int main() try {
    std::cout << std::unitbuf;
    Catalog cat(Json::parse(std::ifstream("catalog.json")));
    auto defaults = Json::parse(std::ifstream("defaults.json"));
    auto menu = Json::parse(std::ifstream("modmenu.json"));
    Settings cfg(defaults);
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
    while (BuildingRandom(slopeSeed + 9 * 2600003897ULL + Key(-1) * 43600002517ULL, 0, 0).chance() >= .5f)
        ++slopeSeed;
    for (int x = 3; x <= 7; ++x) {
        auto t = segment(x - 6, 9, slopeSeed);
        for (int lane : {5, 7, 9}) {
            assert(isRail(t, 0, x == 3 ? 54 : x == 4 || x == 7 ? 66 : 72, lane));
            assert(isRail(t, 15, x == 7 ? 54 : x == 3 || x == 6 ? 66 : 72, lane));
        }
    }
    std::cout << "Rail junction and both slopes matched\n";
    bool oil = false, cabin = false, tower = false;
    for (int x = -120; x <= 120; x++)
        for (int z = -120; z <= 120; z++) {
            auto site = cat.scatter(276, x, z);
            if (!site.candidate || site.u || site.v)
                continue;
            if (cat.scattered(site, true, 0) == "oilrig") {
                oil = true;
                for (int u = 0; u < 2; u++)
                    for (int v = 0; v < 2; v++) {
                        auto other = cat.scatter(276, x + u, z + v);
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
