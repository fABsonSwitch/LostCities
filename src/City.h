#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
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
struct Settings {
    string profile;
    double frequency, craters;
    int minRadius, maxRadius, threshold, emptyChest, emptyBuilding, miniCraters, radius, ground, building,
        low, high, cellars, complexes, parks, spacing, ruins, debris, foliage;
    bool enabled, origin, scattered, highways, railways, stations, bridges, loot, spawners, lighting;
    bool desertPalette = false, spheres = false, floating = false, cave = false, desert = false,
         flood = false;
    explicit Settings(Json const &j) {
        auto number = [&](char const *key, int a = 0, int b = 100) {
            return std::clamp(j.at(key).get<int>(), a, b);
        };
        profile = j.at("profile");
        enabled = j.at("enabled");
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
        if (profile == "rarecities")
            frequency /= 4;
        if (profile == "tallbuildings") {
            low = std::max(low, 12);
            high = std::max(high, 24);
        }
        if (profile == "safe") {
            spawners = loot = false;
            lighting = true;
        }
        if (profile == "nodamage")
            ruins = miniCraters = debris = craters = 0;
        if (profile == "ancient") {
            foliage = 24;
            ruins = 75;
            debris = 12;
        }
        spheres = profile == "space" || profile == "biosphere" || profile == "biosphere_caves";
        floating = profile == "space" || profile == "floating";
        cave = profile == "cavern" || profile == "biosphere_caves";
        desert = profile == "wasteland";
        flood = profile == "atlantis";
        if (desert)
            foliage = 0;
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
inline bool isCenter(Settings const &c, int x, int z) {
    return (c.origin && x == 0 && z == 0) ||
           JavaRandom(Key(z) * 797003437 + Key(x) * 295075153).fraction() < c.frequency / 100.;
}
inline int radiusAt(Settings const &c, int x, int z) {
    return c.minRadius + JavaRandom(Key(z) * 100001653 + Key(x) * 295075153).bound(c.maxRadius - c.minRadius);
}
inline bool covered(Settings const &c, int x, int z) {
    float factor = 0;
    for (int a = -c.radius; a <= c.radius; ++a)
        for (int b = -c.radius; b <= c.radius; ++b) {
            if (!isCenter(c, x + a, z + b))
                continue;
            int r = radiusAt(c, x + a, z + b), d = (a * a + b * b) * 256;
            if (d < r * r)
                factor += (r - std::sqrt(float(d))) / r;
        }
    return factor > c.threshold / 100.f;
}
struct Plan {
    int dx, dz, radius, span;
    Key key;
    bool city, streetX, streetZ, highX, highZ, railX, railZ, hub;
    Plan(Settings const &c, Key seed, int x, int z) {
        span = c.radius * 2 + 10;
        int rx = divFloor(x + span / 2, span), rz = divFloor(z + span / 2, span);
        dx = x - rx * span;
        dz = z - rz * span;
        auto region = hash(seed, rx, rz);
        key = hash(seed, x, z, 1);
        radius = c.radius - int(mix(region) % std::max(1, c.radius / 3));
        hub = region % 10000 < std::min(10000., c.frequency * 7000) || (rx == 0 && rz == 0 && c.origin) ||
              c.profile == "onlycities";
        city = c.profile == "onlycities" ||
               (c.spheres ? (hub && dx * dx + dz * dz <= radius * radius) : covered(c, x, z));
        streetX = mod(z, c.spacing) == 0;
        streetZ = mod(x, c.spacing) == 0;
        auto active = [&](int a, int b) {
            return c.profile == "onlycities" || (a == 0 && b == 0 && c.origin) ||
                   hash(seed, a, b) % 10000 < std::min(10000., c.frequency * 7000);
        };
        bool east = active(rx + (dx >= 0 ? 1 : -1), rz), south = active(rx, rz + (dz >= 0 ? 1 : -1));
        highX = c.highways && hub && east && dz == 0;
        highZ = c.highways && hub && south && dx == 0;
        railX = c.railways && hub && dz == 0 && (east || city);
        railZ = c.railways && hub && dx == 0 && (south || city);
        streetX |= highX || railX;
        streetZ |= highZ || railZ;
    }
};
struct Tile {
    // An empty cell leaves original terrain intact. Explicit air carves a cell.
    std::vector<string const *> cells = std::vector<string const *>(384 * 256);
    int bottom = 320, top = -65;
    void put(int x, int y, int z, string const &s) {
        if (y < -64 || y >= 320 || x < 0 || x >= 16 || z < 0 || z >= 16)
            return;
        cells[(y + 64) * 256 + z * 16 + x] = &s;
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
struct Catalog {
    Json data;
    // The catalog owns all strings used in a tile for its entire lifetime.
    using Palette = std::array<Json const *, 256>;
    explicit Catalog(Json j) : data(std::move(j)) {}
    static void merge(Palette &p, Json const &obj) {
        for (auto const &v : obj.at("palette"))
            p[(unsigned char)v.at("char").get_ref<string const &>()[0]] = &v;
    }
    Palette base(Key k, bool desert) const {
        Palette p{};
        for (auto const &group : data.at("styles").at("standard").at("randompalettes")) {
            auto name = group[k % group.size()].at("palette").get<string>();
            if (desert && name == "default")
                name = "default_desert";
            if (desert && name.starts_with("bricks_"))
                name = "bricks_desert";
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
    int stamp(Tile &t, Palette p, string const &name, int y, Key k, bool rotate = false) const {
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
                    if (s && *s != "minecraft:structure_void")
                        t.put(rotate ? 15 - z : x, y, rotate ? x : z, *s);
                    ++x;
                }
                ++z;
            }
            ++y;
        }
        return y;
    }
    string building(Tile &t, Settings const &c, Key seed, int x, int z, Key k) const {
        int a = mod(x, c.spacing) - 1, b = mod(z, c.spacing) - 1;
        Key group = hash(seed, x - a, z - b, 9);
        string name = "building" + std::to_string(k % 8 + 1);
        if (group % 100 < c.complexes) {
            std::vector<Json const *> valid;
            for (auto const &[id, m] : data.at("multibuildings").items()) {
                if (id != "oilrig" && id != "highway_restaurant" && m.at("dimx") < c.spacing &&
                    m.at("dimz") < c.spacing)
                    valid.push_back(&m);
            }
            if (!valid.empty()) {
                auto const &m = *valid[mix(group) % valid.size()];
                if (a >= 0 && b >= 0 && a < m.at("dimx").get<int>() && b < m.at("dimz").get<int>()) {
                    name = m.at("buildings").at(a).at(b).get<string>();
                    k = group;
                }
            }
        }
        auto const &def = data.at("buildings").at(name);
        auto pal = base(k, c.desertPalette);
        if (def.contains("palette"))
            merge(pal, def.at("palette"));
        int floors = c.low + int(mix(k) % (c.high - c.low + 1));
        floors = std::min(std::max(floors, def.value("minfloors", 1)), def.value("maxfloors", 32));
        floors = std::min(floors, (310 - c.ground) / 6);
        int down = std::min(int(mix(k + 2) % (1 + c.cellars)), def.value("maxcellars", 5));
        if (c.floating)
            down = 0;
        bool ruined = mix(k + 5) % 100 < c.ruins;
        if (ruined)
            floors = 1 + int(mix(k + 3) % floors);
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
            if (part.empty())
                continue;
            int start = y;
            y = stamp(t, pal, part, y, k + f);
            if (def.contains("parts2")) {
                auto extra = choose(def.at("parts2"));
                if (!extra.empty())
                    stamp(t, pal, extra, start, k + f);
            }
            if (f == 0)
                for (int i = 7; i <= 8; ++i)
                    for (int j = 1; j <= 2; ++j)
                        for (int d = 0; d < 3; ++d) {
                            t.put(i, start + j, d, air);
                            t.put(d, start + j, i, air);
                            t.put(i, start + j, 15 - d, air);
                            t.put(15 - d, start + j, i, air);
                        }
            if (c.lighting && c.profile == "safe")
                t.put(6, start, 6, lamp);
        }
        return name;
    }
    void generate(Tile &, Settings const &, Key, int, int, std::array<int, 256> const &, Plan const &) const;
};
} // namespace lost
