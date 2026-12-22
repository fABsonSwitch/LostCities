#include "../src/City.h"
#include <fstream>
#include <iostream>
#include <cassert>
using namespace lost;
int main() {
    Catalog cat(Json::parse(std::ifstream("catalog.json")));
    auto defaults = Json::parse(std::ifstream("defaults.json"));
    auto menu = Json::parse(std::ifstream("modmenu.json"));
    Settings cfg(defaults);
    assert(cfg.profile == "default");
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
    std::cout << "Java centre and radius fixtures matched\n";
    std::array<int, 256> elevation;
    elevation.fill(69);
    int count = 0, loot = 0, spawners = 0;
    auto pal = cat.base(123, false);
    for (auto const &[id, part] : cat.data.at("parts").items()) {
        Tile t;
        cat.stamp(t, pal, id, 72, 123);
        assert(t.top >= 72);
        ++count;
        for (auto *s : t.cells)
            if (s) {
                loot += s->starts_with("minecraft:chest");
                spawners += s->starts_with("minecraft:spawner") || s == &hardSpawner;
            }
    }
    assert(count == 207 && loot > 0 && spawners > 0);
    std::cout << count << " parts, " << loot << " chest and " << spawners << " spawner cells\n";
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
                    assert(p.city);
                    cat.generate(t, c, 276, x, z, elevation, p);
                };
                Tile a, b;
                run(a);
                run(b);
                assert(a.cells == b.cells && a.bottom >= -64 && a.top < 320 && a.bottom <= a.top);
                ++chunks;
            }
    }
    for (int x = -500; x <= 500; ++x) {
        Plan a(cfg, 789, x, 0), b(cfg, 789, x + 1, 0);
        if (a.dx == a.span / 2 - 1)
            assert(a.highX == b.highX);
        assert(mod(x, 4) >= 0 && mod(x, 4) < 4);
    }
    std::cout << chunks << " repeatable chunks across all profiles\n";
}
