#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <compare>
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace lost {
using Json = nlohmann::json;
using std::string;
using Key = uint64_t;
inline Key mix(Key x) {
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}
inline Key hash(Key seed, int x, int z, int salt = 0) {
    return mix((seed + 0x9e3779b97f4a7c15ULL * (salt + 1)) ^ (Key(uint32_t(x)) << 32) ^ uint32_t(z));
}
inline int mod(int x, int d) { return (x % d + d) % d; }
inline int divFloor(int x, int d) { return (x - mod(x, d)) / d; }
inline Key dimensionSalt(string const &);
struct Settings {
    Key dimensionKey = dimensionSalt("minecraft:overworld");
    int mainSpacingZ, forceEvery, secondaryMinX, secondaryMaxX, secondaryMinZ, secondaryMaxZ, edge, shortMin,
        shortMax;
    int floorLow = 4, floorHigh = 6, ruinLow = 80, ruinHigh = 100;
    int doorChance, frontChance, fountainChance, dungeonChance, level = 0;
    bool allowWater = true;
    bool surfaceStations, terrainLevels, large = false, border = false;
    int baseY = 71;
    int terrainLevel(int h) const {
        if (!terrainLevels || cave || floating || spheres || flood)
            return 0;
        return std::clamp((h - 75 + 8) / 8, 0, 8);
    }

    string profile;
    double frequency, craters, miniCraters;
    int blastLow = 75, blastHigh = 90, blastMin = 15, blastMax = 35;
    int smallLow = 60, smallHigh = 100, smallMin = 5, smallMax = 12;
    int sphereChance = 90;
    bool monorail = false, dimension = false, dimensionOnly = false, nether = false;
    string bedBase, spawnMode;
    int spawnRadius;
    int mainSpacing = 8, railXSpacing = 10, railZSpacing = 10, primaryChance = 45, tertiaryChance = 40;
    int bridgeMax = 12;
    int minRadius, maxRadius, threshold, emptyChest, emptyBuilding, radius, ground, building, low, high,
        cellars, complexes, parks, spacing, ruins, debris, foliage;
    bool enabled, origin, scattered, highways, railways, stations, bridges, loot, spawners, lighting;
    float biomeFactor = 1.0f;
    bool shoreBiome = false, deepOcean = false;
    bool desertPalette = false, spheres = false, floating = false, cave = false, desert = false,
         flood = false;
    explicit Settings(Json const &j) {
        auto number = [&](char const *key, int a = 0, int b = 100) {
            return std::clamp(j.at(key).get<int>(), a, b);
        };
        profile = j.at("profile");
        enabled = j.at("enabled");
        nether = j.value("nether", false);
        dimension = j.value("dimension", false);
        dimensionOnly = dimension && j.value("dimensionOnly", false);
        bedBase = j.value("bedBase", "minecraft:diamond_block");
        if (bedBase.empty() || bedBase == "minecraft:air")
            throw std::runtime_error("Invalid bed foundation");
        spawnMode = j.value("spawnMode", "vanilla");
        spawnRadius = number("spawnRadius", 4, 64);
        if ((profile == "floating" || profile == "space" || profile == "biosphere" ||
             profile == "biosphere_caves") &&
            spawnMode == "vanilla")
            spawnMode = "city";
        origin = j.at("spawnCity");
        frequency = std::clamp(j.at("frequency").get<double>(), 0., 100.);
        minRadius = number("minRadius", 16, 256);
        maxRadius = number("maxRadius", minRadius, 256);
        threshold = number("threshold");
        radius = (maxRadius + 15) / 16;
        emptyChest = number("emptyChest");
        emptyBuilding = number("emptyBuilding");
        ground = number("ground", 40, 140);
        building = number("building");
        low = number("minFloors", 1, 24);
        high = number("maxFloors", low, 32);
        cellars = number("cellars", 0, 5);
        complexes = number("complexes");
        parks = number("parks");
        spacing = number("streetSpacing", 3, 8);
        mainSpacing = number("primarySpacing", 8, 32);
        mainSpacingZ = number("primarySpacingZ", 8, 32);
        forceEvery = number("primaryForceEvery", 1, 16);
        secondaryMinX = number("secondaryMinX", 0, 8);
        secondaryMaxX = number("secondaryMaxX", secondaryMinX, 8);
        secondaryMinZ = number("secondaryMinZ", 0, 8);
        secondaryMaxZ = number("secondaryMaxZ", secondaryMinZ, 8);
        edge = number("roadEdge", 2, 12);
        shortMin = number("shortMin", 1, 12);
        shortMax = number("shortMax", shortMin, 16);
        doorChance = number("doors");
        frontChance = number("fronts");
        fountainChance = number("fountains");
        dungeonChance = number("dungeons");
        surfaceStations = j.at("surfaceStations");
        terrainLevels = j.at("terrainLevels");
        primaryChance = number("primaryChance");
        tertiaryChance = number("tertiaryChance");
        railXSpacing = number("railXSpacing", 4, 48);
        railZSpacing = number("railZSpacing", 4, 48);
        bridgeMax = number("bridgeMax", 1, 24);
        ruins = number("ruins");
        craters = std::clamp(j.at("craters").get<double>(), 0., 100.);
        miniCraters = number("miniCraters");
        debris = number("debris");
        foliage = number("foliage");
        scattered = j.at("scattered");
        highways = j.at("highways");
        railways = j.at("railways");
        stations = j.at("stations");
        bridges = j.at("bridges");
        loot = j.at("loot");
        spawners = j.at("spawners");
        lighting = j.at("lighting");
        // ProfileSetup overrides from Fabric 26.4-13.0.1. Preserve explicit slider edits.
        auto preset = [](auto &v, auto base, auto preferred) {
            if (v == base)
                v = preferred;
        };
        spheres = profile == "space" || profile == "biosphere" || profile == "biosphere_caves";
        floating = profile == "space" || profile == "floating";
        cave = profile == "cavern" || profile == "biosphere_caves";
        desert = profile == "wasteland";
        flood = profile == "atlantis";
        if (profile == "largecities") {
            large = true;
            lighting = true;
            floorHigh = 7;
            preset(building, 30, 40);
            preset(high, 8, 9);
            preset(threshold, 20, 10);
        } else if (profile == "rarecities") {
            preset(frequency, 1., 0.1);
            preset(ruins, 5, 0);
        } else if (profile == "onlycities") {
            preset(frequency, 1., 20.);
            preset(maxRadius, 128, 256);
        } else if (profile == "tallbuildings") {
            preset(low, 1, 5);
            floorLow = 8;
            floorHigh = 15;
            preset(high, 8, 19);
            preset(ruins, 5, 1);
            preset(craters, 0.2, 0.6);
            preset(miniCraters, 3, 9);
            blastLow = 130;
            blastHigh = 256;
            blastMax = 60;
            smallHigh = 256;
            smallMin = 3;
            smallMax = 14;
        } else if (profile == "safe") {
            spawners = loot = false;
            lighting = true;
        } else if (profile == "nodamage") {
            ruins = debris = 0;
            miniCraters = craters = 0;
        } else if (profile == "ancient") {
            preset(foliage, 3, 5);
            ruinLow = 0;
            ruinHigh = 90;
            preset(ruins, 5, 90);
            preset(craters, 0.2, 0.);
            preset(miniCraters, 3, 0);
        } else if (desert) {
            preset(ruins, 5, 50);
            ruinLow = 50;
            ruinHigh = 90;
            foliage = 0;
        } else if (flood) {
            preset(ruins, 5, 10);
        } else if (profile == "cavern") {
            preset(ground, 71, 40);
            railways = false;
            lighting = true;
            preset(craters, 0.2, 0.);
            preset(miniCraters, 3, 0);
        } else if (profile == "floating") {
            preset(ground, 71, 50);
            preset(frequency, 1., 3.);
            preset(cellars, 3, 1);
            railways = stations = false;
        } else if (spheres) {
            railways = stations = highways = false;
            lighting = true;
            preset(debris, 3, 0);
            preset(threshold, 20, 5);
            if (profile == "space") {
                monorail = true;
                preset(frequency, 1., 70.);
                preset(maxRadius, 128, 90);
                preset(craters, 0.2, 0.01);
                preset(miniCraters, 3, 0.1);
            } else {
                sphereChance = 50;
                ruinLow = 30;
                ruinHigh = 80;
                preset(frequency, 1., cave ? 90. : 80.);
                preset(maxRadius, 128, 65);
                preset(craters, 0.2, 0.);
                preset(miniCraters, 3, 1);
                smallHigh = 75;
                smallMax = 10;
                preset(ruins, 5, 70);
            }
        }
        baseY = ground;
        high = std::max(low, high);
        maxRadius = std::max(minRadius, maxRadius);
        radius = (maxRadius + 15) / 16;
        if (spheres)
            radius = std::min(radius, 9);
    }
};
// java.util.Random, as used by City.isCityCenter and City.getCityRadius.
// These two streams in the supplied Fabric build depend on coordinates alone.
struct JavaRandom {
    Key state;
    explicit JavaRandom(Key seed) : state((seed ^ 0x5deece66dULL) & ((1ULL << 48) - 1)) {}
    Key bits(int n) {
        state = (state * 0x5deece66dULL + 11) & ((1ULL << 48) - 1);
        return state >> (48 - n);
    }
    double fraction() {
        Key hi = bits(26);
        return ((hi << 27) + bits(27)) / 9007199254740992.;
    }

    int bound(int n) {
        if (n <= 1)
            return 0;
        if ((n & (n - 1)) == 0)
            return int((n * bits(31)) >> 31);
        for (;;) {
            Key a = bits(31), r = a % n;
            if (a - r + n - 1 < (1ULL << 31))
                return int(r);
        }
    }
};
#include "Streets.inc"
#include "Distribution.inc"
#include "Highways.inc"
inline bool isCenter(Settings const &c, int x, int z) {
    return (c.origin && x == 0 && z == 0) ||
           JavaRandom(Key(z) * 797003437 + Key(x) * 295075153).fraction() < c.frequency / 100.;
}
inline int radiusAt(Settings const &c, int x, int z) {
    return c.minRadius + JavaRandom(Key(z) * 100001653 + Key(x) * 295075153).bound(c.maxRadius - c.minRadius);
}
inline float coverage(Settings const &c, Key seed, int x, int z) {
    if (c.origin && x == 0 && z == 0)
        return true;
    float factor = c.large ? largeFactor(seed, x, z) : 0;
    if (!c.large || c.origin)
        for (int a = -c.radius; a <= c.radius; ++a)
            for (int b = -c.radius; b <= c.radius; ++b) {
                if ((c.large && (x + a || z + b)) || !isCenter(c, x + a, z + b))
                    continue;
                int r = radiusAt(c, x + a, z + b), d = (a * a + b * b) * 256;
                if (d < r * r)
                    factor += (r - std::sqrt(float(d))) / r;
            }
    return std::clamp(factor * c.biomeFactor, 0.f, 1.f);
}
struct Plan {
    float density;
    bool railMirror = false, railBend = false;
    int stationDelta = 0, tracks = 0;
    int dx, dz, radius, span;
    Key key;
    bool city, streetX, streetZ, highX, highZ, railX, railZ, hub, monoX, monoZ, primaryX, primaryZ;
    Plan(Settings const &c, Key seed, int x, int z) {
        span = c.radius * 2 + 10;
        int rx = divFloor(x + span / 2, span), rz = divFloor(z + span / 2, span);
        dx = x - rx * span;
        dz = z - rz * span;
        auto region = hash(seed, rx, rz);
        key = hash(seed, x, z, 1);
        radius = c.radius - int(mix(region) % std::max(1, c.radius / 3));
        auto active = [&](int a, int b) {
            auto chance = c.spheres ? c.sphereChance * 100. : std::min(10000., c.frequency * 7000);
            return (a == 0 && b == 0 && c.origin) || hash(seed, a, b) % 10000 < chance;
        };
        hub = active(rx, rz);
        density = c.spheres ? float(hub) : coverage(c, seed, x, z);
        city = c.spheres ? (hub && (std::abs(dx) * 16 + 8) * (std::abs(dx) * 16 + 8) +
                                           (std::abs(dz) * 16 + 8) * (std::abs(dz) * 16 + 8) <
                                       (radius * 16 + 13) * (radius * 16 + 13))
                         : density > c.threshold / 100.f;
        auto roads = streetAt(c, seed, x, z);
        streetX = roads.eastWest;
        streetZ = roads.northSouth;
        primaryX = roads.rank == 3 && streetX;
        primaryZ = roads.rank == 3 && streetZ;
        bool east = active(rx + (dx >= 0 ? 1 : -1), rz), south = active(rx, rz + (dz >= 0 ? 1 : -1));
        monoX = c.monorail && hub && east && dz == 0;
        monoZ = c.monorail && hub && south && dx == 0;
        int highway = highwayAt(c, seed, x, z);
        highX = highway & 1;
        highZ = highway & 2;
        // A period has two east-west corridors and two north-south
        // branches. The row with two tracks folds into the two verticals.
        int sx = c.railXSpacing, sz = c.railZSpacing, half = sx / 2;
        int mx = mod(x + 1, 2 * sx), mz = mod(z + 1, 2 * sz);
        bool enabled = c.railways && (c.frequency > 0 || c.origin || c.large);
        railX = enabled && (mz == sz || (mz == 0 && mx >= half && mx <= sx + half));
        railZ = enabled && (mx == half || mx == sx + half);
        railMirror = mx == half;
        railBend = railX && railZ && mz == 0;
        if (railX) {
            bool middle = mx > half && mx < sx + half;
            tracks = mz == 0 ? 2 : middle ? 1 : 3;
            stationDelta = mx - (middle ? sx : mx <= half ? 0 : 2 * sx);
        }
        streetX |= highX || railX;
        streetZ |= highZ || railZ;
    }
};
inline bool buildingLot(Settings const &c, Key seed, int x, int z, Plan const &p) {
    if (!p.city || p.streetX || p.streetZ || !c.building)
        return false;
    if (c.spheres && std::hypot(p.dx, p.dz) > .7 * (p.radius + 1))
        return false;
    bool border = c.large && p.density < .4f;
    Key lot = hash(seed, x - mod(x, c.spacing) + 1, z - mod(z, c.spacing) + 1, 9);
    return (!border && lot % 100 < c.complexes) ||
           BuildingRandom(seed, x, z).chance() < (border ? .2f : c.building / 100.f);
}
struct Tile {
    // An empty cell leaves original terrain intact. Explicit air carves a cell.
    std::vector<string const *> cells = std::vector<string const *>(384 * 256);
    std::vector<unsigned char> rotation = std::vector<unsigned char>(384 * 256);
    bool railDungeon = false;
    std::vector<unsigned char> bars = std::vector<unsigned char>(384 * 256);
    string const *observe = nullptr;
    int match = -65;
    int bottom = 320, top = -65;
    void put(int x, int y, int z, string const &s, int turns = 0, bool damageable = false) {
        if (y < -64 || y >= 320 || x < 0 || x >= 16 || z < 0 || z >= 16)
            return;
        bars[(y + 64) * 256 + z * 16 + x] = damageable;
        cells[(y + 64) * 256 + z * 16 + x] = &s;
        rotation[(y + 64) * 256 + z * 16 + x] = static_cast<unsigned char>(turns & 3);
        bottom = std::min(bottom, y);
        top = std::max(top, y);
    }
    string const *at(int x, int y, int z) const { return cells[(y + 64) * 256 + z * 16 + x]; }
};
inline const string hardSpawner = "spawner", air = "air", rock = "stone", brick = "stone_bricks",
                    glass = "glass", road = "gray_concrete", grass = "grass_block", leaves = "oak_leaves",
                    sand = "sandstone", water = "water", lamp = "glowstone", rubble = "cobblestone",
                    railNS = "rail", railEW = "rail[shape=east_west]", ladder = "ladder[facing=north]",
                    web = "cobweb", chest = "chest", vine = "vine", dirt = "dirt";
inline void checkPart(Json const &j) {
    auto bad = []() { throw std::runtime_error("Invalid exported block palette or layers"); };
    if (j.at("xsize") != 16 || j.at("zsize") != 16 || j.contains("refpalette"))
        bad();
    auto const &layers = j.at("slices");
    if (!layers.is_array() || layers.empty() || layers.size() > 64)
        bad();
    std::array<bool, 256> seen{};
    for (auto const &entry : j.at("palette").at("palette")) {
        auto id = entry.at("block").get<string>(), ch = entry.at("char").get<string>();
        if (!id.starts_with("minecraft:") || entry.size() != 2 || ch.size() != 1 ||
            seen[(unsigned char)ch[0]])
            bad();
        auto at = id.find('@');
        if (at == string::npos || at + 1 >= id.size() ||
            id.find_first_not_of("0123456789", at + 1) != string::npos ||
            std::stoi(id.substr(at + 1)) > 65535)
            bad();
        seen[(unsigned char)ch[0]] = true;
    }
    for (auto const &layer : layers) {
        if (!layer.is_array() || layer.size() != 16)
            bad();
        for (auto const &row : layer) {
            auto chars = row.get<string>();
            if (chars.size() != 16)
                bad();
            for (unsigned char c : chars)
                if (!seen[c])
                    bad();
        }
    }
}
struct Catalog {
    Json data;
    // The catalog owns all strings used in a tile for its entire lifetime.
    using Palette = std::array<Json const *, 256>;
    explicit Catalog(Json j) : data(std::move(j)) {}
    static void merge(Palette &p, Json const &obj) {
        for (auto const &v : obj.at("palette"))
            p[(unsigned char)v.at("char").get_ref<string const &>()[0]] = &v;
    }
    // All four chunks of an oil platform must agree on one origin.
    // Use floor division so negative coordinates select the same area.
    struct Scatter {
        int u, v;
        Key key;
        bool candidate;
    };
    Scatter scatter(Key seed, int x, int z) const {
        auto const &rules = data.at("worldstyles").at("standard").at("scattered");
        int width = rules.at("areasize");
        Key key = hash(seed, divFloor(x, width), divFloor(z, width), 25);
        int u = mod(x, width) - int((key >> 16) % (width - 1)),
            v = mod(z, width) - int((key >> 32) % (width - 1));
        return {u, v, mix(key),
                u >= 0 && u <= 1 && v >= 0 && v <= 1 &&
                    key % 10000 < rules.at("chance").get<double>() * 10000};
    }
    string scattered(Scatter const &site, bool ocean, int relief) const {
        if (!site.candidate || (!ocean && (site.u || site.v)))
            return {};
        auto const &rules = data.at("worldstyles").at("standard").at("scattered");
        int total = rules.at("weightnone");
        string selected;
        Key key = site.key;
        for (auto const &entry : rules.at("list")) {
            if (entry.value("nearhighway", false) || relief > entry.at("maxheightdiff") ||
                ocean != (entry.at("name") == "oilrig"))
                continue;
            int weight = entry.at("weight");
            total += weight;
            if ((key = mix(key + 1)) % total < weight)
                selected = entry.at("name");
        }
        return selected;
    }
    // Select from the source city's factor tables using a stable per-lot stream.
    string select(string const &kind, Key key, int spacing = 0, bool border = false) const {
        auto const &rules = data.at("citystyles")
                                .at(border ? "citystyle_border" : "citystyle_common")
                                .at("selectors")
                                .at(kind);
        auto weight = [&](Json const &rule) {
            if (spacing) {
                auto const &m = data.at("multibuildings").at(rule.at("value").get<string>());
                if (m.at("dimx") >= spacing || m.at("dimz") >= spacing)
                    return 0;
            }
            return int(std::lround(rule.at("factor").get<double>() * 10000));
        };
        int total = 0;
        for (auto const &row : rules)
            total += weight(row);
        if (!total)
            return {};
        int n = int(key % total);
        for (auto const &row : rules)
            if ((n -= weight(row)) < 0)
                return row.at("value").get<string>();
        return {};
    }
    Palette base(Key k, bool desert, bool outside = false, bool border = false) const {
        Palette p{};
        for (auto const &group : data.at("styles")
                                     .at(outside  ? "outside"
                                         : desert ? "desert"
                                         : border ? "standard_border"
                                                  : "standard")
                                     .at("randompalettes")) {
            auto name = group[k % group.size()].at("palette").get<string>();
            merge(p, data.at("palettes").at(name));
            k = mix(k);
        }
        return p;
    }
    string const *resolve(Palette const &p, unsigned char ch, Key k) const {
        auto v = p[ch];
        if (v && v->contains("frompalette"))
            v = p[(unsigned char)v->at("frompalette").get_ref<string const &>()[0]];
        if (!v)
            return nullptr;
        if (v->contains("variant"))
            v = &data.at("variants").at(v->at("variant").get<string>());
        if (v->contains("blocks")) {
            int r = int(k % 128);
            for (auto const &b : v->at("blocks")) {
                r -= b.at("random").get<int>();
                if (r < 0) {
                    v = &b;
                    break;
                }
            }
        }
        if (!v->contains("block"))
            return nullptr;
        return &v->at("block").get_ref<string const &>();
    }
    int stamp(Tile &t, Palette p, string const &name, int y, Key k, int turns = 0, bool excavate = false,
              bool preserveVoid = false, bool mirrorX = false) const {
        if (t.observe && name == *t.observe)
            t.match = y;
        auto const &part = data.at("parts").at(name);
        if (part.contains("refpalette"))
            merge(p, data.at("palettes").at(part.at("refpalette").get<string>()));
        if (part.contains("palette"))
            merge(p, part.at("palette"));
        for (auto const &layer : part.at("slices")) {
            int z = 0;
            for (auto const &row : layer) {
                int x = 0;
                for (unsigned char ch : row.get_ref<string const &>()) {
                    auto s = resolve(p, ch, k = mix(k + 1));
                    if (ch == '4' && s && *s == "minecraft:spawner")
                        s = &hardSpawner;
                    // Java template spaces are transparent overlays. Hard air explicitly clears terrain.
                    if (s && *s == "minecraft:air")
                        s = excavate ? &air : nullptr;
                    if (s && *s == "minecraft:structure_void")
                        s = preserveVoid ? nullptr : &air;
                    if (s) {
                        int u = mirrorX ? 15 - x : x, v = z;
                        if (mirrorX && s->starts_with("minecraft:rail[")) {
                            static const string ne = "minecraft:rail[shape=north_east]",
                                                nw = "minecraft:rail[shape=north_west]",
                                                se = "minecraft:rail[shape=south_east]",
                                                sw = "minecraft:rail[shape=south_west]";
                            if (*s == ne)
                                s = &nw;
                            else if (*s == nw)
                                s = &ne;
                            else if (*s == se)
                                s = &sw;
                            else if (*s == sw)
                                s = &se;
                        }
                        if (mirrorX && (ch == 'i' || ch == 'j')) {
                            static const string up = "minecraft:rail[shape=ascending_west]";
                            static const string powered =
                                "minecraft:powered_rail[powered=true,shape=ascending_west]";
                            s = ch == 'i' ? &powered : &up;
                        }
                        for (int r = 0; r < turns; r++) {
                            int old = u;
                            u = 15 - v;
                            v = old;
                        }
                        t.put(u, y, v, *s, turns, p[ch] && p[ch]->contains("damaged"));
                    }
                    ++x;
                }
                ++z;
            }
            ++y;
        }
        return y;
    }
    string building(Tile &t, Settings const &c, Key seed, int x, int z, Key k,
                    string const &forced = {}) const {
        int a = mod(x, c.spacing) - 1, b = mod(z, c.spacing) - 1;
        Key group = hash(seed, x - a, z - b, 9);
        string name = select("buildings", k, 0, c.border);
        if (!c.border && group % 100 < c.complexes) {
            auto complex = select("multibuildings", mix(group), c.spacing);
            if (!complex.empty()) {
                auto const &m = data.at("multibuildings").at(complex);
                bool fits = true;
                for (int u = 0; u < m.at("dimx").get<int>(); ++u)
                    for (int v = 0; v < m.at("dimz").get<int>(); ++v) {
                        Plan neighbor(c, seed, x - a + u, z - b + v);
                        if (!neighbor.city || neighbor.streetX || neighbor.streetZ)
                            fits = false;
                    }
                if (fits && a >= 0 && b >= 0 && a < m.at("dimx").get<int>() && b < m.at("dimz").get<int>()) {
                    name = m.at("buildings").at(a).at(b).get<string>();
                    k = group;
                    x -= a;
                    z -= b;
                }
            }
        }
        if (!forced.empty())
            name = forced;
        auto const &def = data.at("buildings").at(name);
        auto pal = base(k, c.desertPalette, false, c.border);
        if (def.contains("palette"))
            merge(pal, def.at("palette"));
        BuildingRandom random(seed, x, z);
        float density = coverage(c, seed, x, z);
        int spread = int(c.floorLow + (density + .1f) * (c.floorHigh - c.floorLow));
        int floors = std::min(c.high, c.low + random.bound(spread));
        floors = std::min(std::max(floors, def.value("minfloors", 1)), def.value("maxfloors", 32));
        floors = std::clamp(floors, 1, (310 - c.ground) / 6);
        int limit = std::min(c.cellars + (c.cellars ? c.level : 0), def.value("maxcellars", 32));
        if (c.border) {
            limit = std::min(limit, 1);
            floors = 1;
        }
        int down = std::min(limit, std::max(0, def.value("mincellars", 0)) + random.bound(limit + 1));
        if (c.floating)
            down = 0;
        float cutoff = (c.ruinLow + (c.ruinHigh - c.ruinLow) * random.chance()) / 100.f;
        bool ruined = random.chance() < c.ruins / 100.f;
        int y = c.ground - down * 6;
        for (int f = -down; f <= floors; ++f) {
            if (f == floors && ruined)
                break;
            auto matches = [&](Json const &v) {
                if (v.value("top", false) != (f == floors) || v.value("floor", f) != f ||
                    v.value("cellar", f < 0) != (f < 0) || v.value("ground", f == 0) != (f == 0))
                    return false;
                if (v.contains("range")) {
                    auto r = v.at("range").get<string>();
                    return f >= std::stoi(r) && f <= std::stoi(r.substr(r.find(',') + 1));
                }
                return true;
            };
            auto choose = [&](Json const &rules) {
                std::vector<string> candidates;
                for (auto const &v : rules)
                    if (matches(v))
                        candidates.push_back(v.at("part"));
                return candidates.empty() ? string{} : candidates[mix(k + f) % candidates.size()];
            };
            auto part = choose(def.at("parts"));
            if (part.empty()) {
                if (f < 0)
                    y += 6;
                continue;
            }
            int start = y;
            y = stamp(t, pal, part, y, k + f, 0, true);
            if (def.contains("parts2")) {
                auto extra = choose(def.at("parts2"));
                if (!extra.empty())
                    stamp(t, pal, extra, start, k + f);
            }
            if (f == 0 && forced.empty()) {
                int exits = 0;
                for (int side = 0; side < 4; side++) {
                    if (random.chance() >= c.doorChance / 100.f && (side < 3 || exits))
                        continue;
                    ++exits;
                    for (int i = 7; i <= 8; ++i)
                        for (int j = 1; j <= 2; ++j)
                            for (int d = 0; d < 3; d++) {
                                int edge = (side >= 2) ? 15 - d : d;
                                t.put(side % 2 ? edge : i, start + j, side % 2 ? i : edge, air);
                            }
                }
            }
            // The common style enables the rubble tag. Place hanging columns only
            // against a ceiling and never overwrite furniture or openings.
            if (c.debris && start >= -64 && y <= 319 && y - start >= 4) {
                for (auto const &[id, rule] : data.at("stuff").items()) {
                    if (!rule.contains("tags") || !rule.value("inbuilding", false))
                        continue;
                    auto ch = rule.at("column").get_ref<string const &>()[0];
                    int lo = rule.at("mincount"), hi = rule.at("maxcount");
                    Key roll = hash(k, f, ch, 88);
                    int n = lo + int(roll % (hi - lo + 1));
                    for (int i = 0; i < n; i++)
                        for (int j = 0; j < rule.value("attempts", 1); j++) {
                            roll = mix(roll + 1);
                            int u = 1 + int(roll % 14), v = 1 + int((roll >> 8) % 14);
                            auto ceiling = t.at(u, y - 1, v);
                            if (!ceiling || *ceiling == air || t.at(u, y - 2, v) != &air)
                                continue;
                            if (auto block = resolve(pal, ch, roll))
                                t.put(u, y - 2, v, *block);
                            break;
                        }
                }
            }
            if (c.lighting && c.profile == "safe")
                t.put(6, start, 6, lamp);
        }
        if (ruined) {
            int top = t.top;
            for (int u = 0; u < 16; u++)
                for (int v = 0; v < 16; v++) {
                    int cut =
                        c.ground + std::max(1, int(floors * 6 * cutoff) + int(hash(k, u, v, 97) % 5) - 2);
                    for (int h = cut; h <= top; h++)
                        if (auto state = t.at(u, h, v); state && *state != air) {
                            static const string bars = "iron_bars";
                            t.put(u, h, v,
                                  (h == cut && t.bars[(h + 64) * 256 + v * 16 + u] &&
                                   hash(k, u, v, 99) % 3 == 0)
                                      ? bars
                                      : air);
                        }
                }
        }
        return name;
    }
    void generate(Tile &, Settings const &, Key, int, int, std::array<int, 256> const &, Plan const &) const;
};
} // namespace lost
