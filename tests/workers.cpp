#include "../src/Placement.h"
#include <future>
#include <iostream>
#include <fstream>
#include <chrono>
using namespace lost;
int main() {
    Catalog cat(Json::parse(std::ifstream("catalog.json")));
    auto defaults = Json::parse(std::ifstream("defaults.json"));
    auto menu = Json::parse(std::ifstream("modmenu.json"));
    std::vector<Settings> profiles;
    for (auto const &v : menu["config"]["files"][0]["sections"][0]["options"][1]["choices"]) {
        defaults["profile"] = v.at("value");
        defaults["spawnCity"] = true;
        profiles.emplace_back(defaults);
    }
    auto run = [&](int id) {
        std::vector<Key> values(profiles.size() * 64);
        Tile t;
        for (int n = 0; n < int(values.size()); ++n) {
            int slot = (id % 2) ? int(values.size()) - 1 - n : n;
            auto c = profiles[slot / 64];
            int x = slot % 8 - 4, z = slot / 8 % 8 - 4;
            Key seed = 276;
            Plan plan(c, seed, x, z);
            t.clear();
            std::array<int, 256> heights;
            for (int i = 0; i < 256; ++i)
                heights[i] = 60 + ((slot + i) % 47);
            if (!plan.highX && !plan.highZ && !plan.railX && !plan.railZ && plan.city)
                c.level = c.terrainLevel(heights[136]);
            c.ground += 6 * c.level;
            c.border = c.large && plan.density < .4f;
            cat.generate(t, c, seed, x, z, heights, plan);
            Key value = 1;
            for (size_t i = 0; i < t.cells.size(); i++)
                if (t.cells[i]) {
                    value = mix(value ^ i ^ std::hash<string>{}(*t.cells[i]) ^ t.rotation[i]);
                }
            values[slot] = value;
        }
        return values;
    };
    auto start = std::chrono::steady_clock::now();
    auto other = std::async(std::launch::async, run, 1);
    auto result = run(0);
    if (result != other.get())
        return 1;
    std::cout << result.size() << " identical chunks across independent opposite-order workers in "
              << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << "s\n";
}