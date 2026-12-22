#include "Placement.h"
namespace lost {
void Catalog::generate(Tile &t, Settings const &c, Key seed, int x, int z,
                       std::array<int, 256> const &heights, Plan const &p) const {
    auto k = p.key;
    int g = c.ground;
    auto pal = base(k, c.desertPalette, !p.city);
    bool highway = p.highX || p.highZ, rail = p.railX || p.railZ;
    bool street = p.streetX || p.streetZ;
    bool waterway = heights[136] <= 63;

    bool sphere = c.spheres && p.hub;
    int radius = (p.radius + 1) * 16;
    bool city = p.city;
    constexpr int ddx[] = {0, 1, 0, -1}, ddz[] = {-1, 0, 1, 0};
    auto edges = [&](bool highwayMode) {
        unsigned mask = 0;
        for (int d = 0; d < 4; d++) {
            Plan q(c, seed, x + ddx[d], z + ddz[d]);
            if (highwayMode) {
                if (d % 2 ? (p.highX && q.highX) : (p.highZ && q.highZ))
                    mask |= 1u << d;
            } else if (q.city && (q.streetX || q.streetZ) &&
                       (d % 2 ? (p.streetX || q.streetX) : (p.streetZ || q.streetZ)))
                mask |= 1u << d;
        }
        return mask;
    };
    if (!city && !highway && !rail && c.bridges && (p.primaryX || p.primaryZ) && !c.spheres && !c.floating &&
        !c.cave) {
        for (int axis = 0; axis < 2; axis++) {
            if (!(axis ? p.primaryZ : p.primaryX))
                continue;
            auto shore = [&](int sign) {
                for (int i = 1; i <= c.bridgeMax; i++) {
                    Plan q(c, seed, x + (axis ? 0 : sign * i), z + (axis ? sign * i : 0));
                    if (q.city)
                        return i;
                }
                return c.bridgeMax + 2;
            };
            int left = shore(-1), right = shore(1);
            if (left + right - 1 <= c.bridgeMax) {
                stamp(t, pal, select(left + right > 6 ? "bridges" : "largebridges", mix(k)), g, k, axis);
                for (int u = 0; u < 16; ++u)
                    for (int v = 0; v < 16; ++v)
                        if (heights[v * 16 + u] > g)
                            for (int y = g + 1; y <= g + 4; ++y)
                                if (!t.at(u, y, v))
                                    t.put(u, y, v, air);
                return;
            }
        }
    }
    bool special = c.cave || c.floating || c.flood || c.desert || sphere;
    if (!city && !highway && !rail && !special) {
        if (c.railways && mod(z + 1, c.railXSpacing) == 0 && k % 10 == 0 && Plan(c, seed, x, z + 1).railX) {
            t.railDungeon = true;
            stamp(t, pal, select("raildungeons", mix(k)), g - 18, k, 0, true);
            for (int u = 7; u <= 8; ++u)
                for (int v = 10; v < 16; ++v)
                    for (int y = 1; y < 4; ++y)
                        t.put(u, g - 18 + y, v, air);
            return;
        }
        if (!c.scattered)
            return;
        int min = *std::min_element(heights.begin(), heights.end()),
            max = *std::max_element(heights.begin(), heights.end());
        auto site = scatter(seed, x, z);
        if (c.deepOcean && waterway && scattered(site, true, 0) == "oilrig") {
            int ox = x - site.u, oz = z - site.v;
            for (int i = 0; i < 4; ++i) {
                Plan part(c, seed, ox + i % 2, oz + i / 2);
                if (part.city || part.railX || part.railZ || part.highX || part.highZ)
                    return;
            }
            string piece = "oilrig" + std::to_string(site.u) + std::to_string(site.v);
            stamp(t, pal, piece, 64, site.key);
            for (int u = 0; u < 16; u++)
                for (int v = 0; v < 16; v++)
                    if (auto support = t.at(u, 64, v))
                        for (int h = 63; h >= 32; --h)
                            t.put(u, h, v, *support);
            return;
        }
        if (waterway || c.shoreBiome || max > 270)
            return;
        string name;
        if (p.hub && p.dz == 1 && p.dx > p.radius && max - min <= 12 && max <= g + 9 &&
            Plan(c, seed, x, z - 1).highX) {
            if (p.dx == p.radius + 1)
                name = "highway_gas_station";
            if (p.dx == p.radius + 2)
                name = "highway_restaurant";
            if (p.dx == p.radius + 3)
                name = "highway_restaurant_parking";
        }
        if (!name.empty()) {
            for (int h = min - 1; h < g + 8; h++)
                stamp(t, pal, "roadside_supports", h, k);
            stamp(t, pal, name, g + 8, k, 0, true);
            return;
        }
        name = scattered(site, false, max - min);
        if (name.empty())
            return;
        int offset = data.at("scattered").at(name).value("heightoffset", 0);
        stamp(t, pal, name, max + offset, k);
        return;
    }
    bool bridge = highway && waterway && !city && c.bridges;
    bool tunnel = highway && !city && heights[136] > g + 18;
    for (int i = 0; i < 256; i++) {
        int u = i % 16, v = i / 16, h = heights[i];
        int xx = p.dx * 16 + u - 8, zz = p.dz * 16 + v - 8;
        int d = xx * xx + zz * zz;
        auto fill = [&](int lo, int hi, string const &block) {
            for (int y = lo; y <= hi; ++y)
                t.put(u, y, v, block);
        };
        if (c.floating)
            fill(-59, std::max(h + 1, g + 1), air);
        if (c.cave) {
            fill(g - 5, g, rock);
            fill(g + 1, g + 90, air);
            fill(g + 91, g + 104, rock);
        }
        if (c.desert) {
            fill(h - 5, h, sand);
            fill(h + 1, h + 6, air);
        }
        if (c.flood && !city)
            fill(h, 89, water);
        if (city) {
            if (!c.floating && !c.cave)
                fill(g + 1, std::max(h + 1, g + 1), air);
            fill(c.floating ? g - 8 : std::min(g - 4, h - 2), g - 1, rock);
            t.put(u, g, v, street ? road : (c.desert ? sand : grass));
        }
        if (sphere && d <= radius * radius) {
            int top = int(std::sqrt(radius * radius - d));
            int lo = int(std::sqrt(std::max(0, (radius - 2) * (radius - 2) - d)));
            fill(g + 1, g + lo, air);
            fill(g + lo, g + top, glass);
            if (c.floating)
                fill(g - top, g - lo, glass);
        }
        if (bridge && (u == 3 || u == 12) && (v == 3 || v == 12))
            fill(48, g + 7, brick);
    }
    if (city) {
        int a = mod(x, c.spacing) - 1, b = mod(z, c.spacing) - 1;
        Key lot = hash(seed, x - a, z - b, 9);
        if (street) {
            auto shape = junction(edges(false));
            string prefix = (p.primaryX || p.primaryZ) ? "street_large_" : "street_";
            stamp(t, pal, prefix + shape.name, g, k, shape.turns, false, true);
        } else if ((lot % 100 < c.complexes && c.building > 0) || mix(k + 11) % 100 < c.building) {
            building(t, c, seed, x, z, k);
        } else if (mix(k + 6) % 100 < c.parks) {
            stamp(t, pal, select("parks", mix(k)), g, k);
        } else if (mix(k + 7) % 4 == 0) {
            stamp(t, pal, select("fountains", mix(k)), g, k);
        }
        for (int i = 0; i < 256; ++i) {
            int u = i % 16, v = i / 16;
            auto rand = mix(k + i);
            if (rand % 100 < c.debris)
                t.put(u, g + 1, v, rubble);
            if (mix(rand) % 100 < c.foliage) {
                t.put(u, g + 1, v, leaves);
                if (!street && (u == 0 || v == 0 || u == 15 || v == 15)) {
                    int len = int(rand % 13) + 2;
                    for (int y = 2; y <= len; y++)
                        if (auto s = t.at(u, g + y, v); s && *s != "minecraft:air")
                            t.put(u, g + y, v, leaves);
                }
            }
            if (c.flood)
                for (int y = g + 1; y <= 89; ++y) {
                    auto s = t.at(u, y, v);
                    if (!s || *s == air || *s == "minecraft:air")
                        t.put(u, y, v, water);
                }
        }
    }
    if (rail) {
        int y = g - 18;
        // A horizontal line uses three tracks at z=5,7,9. The vertical
        // branch meets the splitter at x=8. Preserve the original rail states.
        int offset = mod(x, c.railZSpacing);
        int delta = offset - c.railZSpacing / 2;
        bool surface = false;
        if (p.railX && c.stations && !c.flood && c.railZSpacing >= 8 && std::abs(delta) <= 2) {
            Plan center(c, seed, x - delta, z);
            surface = center.city && mix(center.key + 65) % 3 == 0;
        }
        if (p.railX && p.railZ) {
            stamp(t, pal, "rails_3split", y, k);
        } else if (surface) {
            if (!delta)
                stamp(t, pal, mix(k) % 2 ? "station_openroof" : "station_open", g, k);
            else {
                // The two Java ramp pieces rise twelve and six blocks.
                // Mirror east/west without swapping the three tracks.
                bool outer = std::abs(delta) == 2;
                stamp(t, pal, outer ? "rails_down2" : "rails_down1", outer ? y : y + 12, k, 0, false, false,
                      delta > 0);
            }
        } else if (p.railX && c.stations && p.city && (offset == 1 || k % 10 == 0)) {
            stamp(t, pal, "station_underground_stairs", y, k);
            for (int i = 1; i <= 2; i++)
                stamp(t, pal, "station_staircase", y + 6 * i, k);
            stamp(t, pal, "station_staircase_surface", g, k);
        } else {
            string track = p.railX ? "rails_horizontal" : "rails_vertical";
            if (waterway && !city)
                track += "_water";
            stamp(t, pal, track, y, k);
            if (p.railX && !city && !c.floating && !c.flood && !c.cave && !c.desert && !sphere &&
                hash(seed, x, z - 1, 1) % 10 == 0) {
                Plan north(c, seed, x, z - 1);
                if (!north.city && !north.highX && !north.highZ) {
                    for (int u = 7; u <= 8; u++)
                        for (int v = 0; v <= 4; v++)
                            for (int h = 1; h <= 3; h++)
                                t.put(u, y + h, v, air);
                }
            }
        }
    }
    if (highway) {
        string shape = tunnel ? "highway_tunnel" : bridge ? "highway_bridge" : "highway_open";
        auto segment = junction(edges(true), true);
        if (segment.name == "all")
            shape += "_bi";
        if (segment.name == "bend" || segment.name == "t")
            shape += "_" + segment.name;
        stamp(t, pal, shape, g + 8, k, segment.name == "end" ? int(p.highZ) : segment.turns);
        if (!tunnel)
            for (int j : {2, 13})
                for (int y = g; y < g + 8; y++)
                    t.put(j, y, j, brick);
    }
    if (p.monoX || p.monoZ)
        stamp(t, pal,
              (p.dx == 0 && p.dz == 0) ? "monorails_station"
              : p.monoX && p.monoZ     ? "monorails_both"
                                       : "monorails_vertical",
              g + 28, k, p.monoX);
    // Evaluate neighbouring crater centres locally. No cross-chunk writes.
    if (city)
        for (int size = 0; size < 2; size++) {
            int reach = ((size ? c.blastMax : c.smallMax) + 15) / 16;
            double chance = size ? c.craters : c.miniCraters;
            if (!chance)
                continue;
            for (int a = -reach; a <= reach; ++a)
                for (int b = -reach; b <= reach; ++b) {
                    auto h = hash(seed, x + a, z + b, 77 + size);
                    if (h % 10000 >= chance * 100)
                        continue;
                    int cx = a * 16 + int(h >> 8 & 15), cz = b * 16 + int(h >> 12 & 15),
                        cy = size ? c.blastLow + int((h >> 16) % (c.blastHigh - c.blastLow))
                                  : c.smallLow + int((h >> 16) % (c.smallHigh - c.smallLow)),
                        r = size ? c.blastMin + int((h >> 24) % (c.blastMax - c.blastMin))
                                 : c.smallMin + int((h >> 24) % (c.smallMax - c.smallMin));
                    for (int u = 0; u < 16; ++u)
                        for (int v = 0; v < 16; ++v) {
                            int d = r * r - (cx - u) * (cx - u) - (cz - v) * (cz - v);
                            if (d < 0)
                                continue;
                            int n = int(std::sqrt(d));
                            for (int y = cy - n; y <= cy + n; y++)
                                t.put(u, y, v, c.flood && y <= 89 ? water : air);
                            if (cy - n <= g + 1)
                                t.put(u, cy - n - 1, v, rubble);
                        }
                }
        }
}
} // namespace lost
