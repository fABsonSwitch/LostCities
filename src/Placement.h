#pragma once
#include "City.h"
namespace lost {
// Bedrock 26.60 pane and bar data. N/E/S/W flags measured with all 16 neighbour layouts.
constexpr unsigned paneConnection(int dx, int dz) {
    return dz < 0 ? 1u : dx > 0 ? 2u : dz > 0 ? 4u : dx < 0 ? 8u : 0u;
}
struct Piece {
    string name;
    int turns;
};
inline unsigned rotateMask(unsigned mask, int turns) {
    return ((mask << turns) | (mask >> (4 - turns))) & 15;
}
// N,E,S,W in the original templates. Bends and junctions face different
// directions in the street and highway registries.
inline Piece junction(unsigned edges, bool highway = false) {
    for (int turn = 0; turn < 4; turn++) {
        if (edges == rotateMask(10, turn))
            return {"straight", turn};
        if (edges == rotateMask(8, turn))
            return {"end", turn};
        if (edges == rotateMask(highway ? 12 : 9, turn))
            return {"bend", turn};
        if (edges == rotateMask(highway ? 14 : 11, turn))
            return {"t", turn};
    }
    return {edges == 15 ? "all" : "none", 0};
}
inline int stateData(string const &name, string const &raw, int turns) {
    auto has = [&](char const *value) { return raw.find(value) != string::npos; };
    int face = (turns + (has("facing=east") ? 1 : has("facing=south") ? 2 : has("facing=west") ? 3 : 0)) % 4;
    constexpr int stair[] = {3, 0, 2, 1}, side[] = {2, 5, 3, 4}, torch[] = {4, 1, 3, 2};
    if (name == "barrel")
        return side[face];
    if (name == "lantern")
        return has("hanging=true") ? 1 : 0;
    if (name == "lever")
        return torch[face] + (has("powered=true") ? 8 : 0);
    if (name == "anvil")
        return (face + 2) % 4;
    if (name.ends_with("_slab"))
        return has("type=top") ? 8 : 0;
    if (name.ends_with("_stairs"))
        return stair[face] + (has("half=top") ? 4 : 0);
    if (name == "ladder" || name == "chest" || name == "furnace")
        return side[face];
    if (name == "torch" || name == "redstone_torch")
        return has("facing=") ? torch[face] : 5;
    if (name == "iron_door")
        return has("half=upper") ? 8 + (has("hinge=right") ? 1 : 0)
                                 : ((face + 3) % 4) + (has("open=true") ? 4 : 0);
    if (name == "iron_trapdoor")
        return (side[face] ^ 1) - 2 + (has("half=top") ? 4 : 0) + (has("open=true") ? 8 : 0);
    if (name == "rail" || name == "golden_rail") {
        int shape = has("east_west")         ? 1
                    : has("ascending_east")  ? 2
                    : has("ascending_west")  ? 3
                    : has("ascending_north") ? 4
                    : has("ascending_south") ? 5
                    : has("south_east")      ? 6
                    : has("south_west")      ? 7
                    : has("north_west")      ? 8
                    : has("north_east")      ? 9
                                             : 0;
        constexpr int clockwise[] = {1, 0, 5, 4, 2, 3, 7, 8, 9, 6};
        while (turns-- > 0)
            shape = clockwise[shape];
        return shape + (name == "golden_rail" && has("powered=true") ? 8 : 0);
    }
    return 0;
}
inline string chestPath(string const &id) {
    static std::map<string, string> const aliases = {
        {"buried_treasure", "buriedtreasure"},
        {"jungle_temple_dispenser", "dispenser_trap"},
        {"shipwreck_supply", "shipwrecksupply"},
        {"shipwreck_treasure", "shipwrecktreasure"},
        {"village/village_fisher", "village/village_plains_house"},
        {"lostcitychest", "fabs_lostcities/city"},
        {"raildungeonchest", "fabs_lostcities/rail_dungeon"}};
    auto name = id.substr(id.find('/') + 1);
    if (auto i = aliases.find(name); i != aliases.end())
        name = i->second;
    return "loot_tables/chests/" + name + ".json";
}
inline string lootPath(Catalog const &cat, int floor, bool dungeon, Key key) {
    int total = 0;
    string selected;
    for (auto const &rule : cat.data.at("conditions").at("chestloot").at("values")) {
        if (rule.contains("range")) {
            auto r = rule.at("range").get<string>();
            if (floor < std::stoi(r) || floor > std::stoi(r.substr(r.find(',') + 1)))
                continue;
        }
        if (rule.contains("inpart") && (!dungeon || rule.at("inpart") != "rail_dungeon1"))
            continue;
        int weight = rule.at("factor").get<int>();
        total += weight;
        if ((key = mix(key + 1)) % total < weight)
            selected = rule.at("value");
    }
    return chestPath(selected);
}
} // namespace lost
