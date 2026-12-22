#include "Placement.h"
namespace lost {
void Catalog::generate(Tile &t, Settings const &c, Key seed, int x, int z,
                       std::array<int, 256> const &heights, Plan const &p) const {
    auto k = p.key;
    int g = c.ground;
    auto pal = base(k, c.desertPalette, !p.city, c.border);
    bool highway = p.highX || p.highZ, rail = p.railX || p.railZ;
    bool street = p.streetX || p.streetZ;
    bool waterway = heights[136] <= 63;

    bool sphere = c.spheres && p.hub;
    int radius = int(p.dome.radius);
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
        if (c.railways && mod(z + 2, c.railZSpacing) == 0 && k % 100 < c.dungeonChance &&
            Plan(c, seed, x, z + 1).railX) {
            t.railDungeon = true;
            stamp(t, pal, select("raildungeons", mix(k)), c.baseY - 18, k, 0, true);
            for (int u = 7; u <= 8; ++u)
                for (int v = 10; v < 16; ++v)
                    for (int y = 1; y < 4; ++y)
                        t.put(u, c.baseY - 18 + y, v, air);
            return;
        }
        if (!c.scattered)
            return;
        int min = *std::min_element(heights.begin(), heights.end()),
            max = *std::max_element(heights.begin(), heights.end());
        auto site = scatter(seed, x, z, c.deepOcean, &c);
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
        auto name = scattered(site, false, max - min);
        if (name.empty())
            return;
        if (name.starts_with("highway_")) {
            if (max > g + 9)
                return;
            for (int h = min - 1; h < g + 8; h++)
                stamp(t, pal, "roadside_supports", h, site.key, site.turn);
            stamp(t, pal, name, g + 8, site.key, site.turn, true);
            return;
        }
        int offset = data.at("scattered").at(name).value("heightoffset", 0);
        stamp(t, pal, name, max + offset, k);
        return;
    }
    bool bridge = highway && waterway && !city && c.bridges;
    bool tunnel = highway && !city && heights[136] > g + 18;
    for (int i = 0; i < 256; i++) {
        int u = i % 16, v = i / 16, h = heights[i];
        int xx = x * 16 + u - p.dome.x, zz = z * 16 + v - p.dome.z;
        int d = sphere ? xx * xx + zz * zz : 0;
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
            fill(g - top, g - lo, brick);
            if (c.floating) {
                fill(g + top + 1, std::max(g + top + 8, h + 1), air);
                if (!city && lo > 1)
                    fill(std::max(g - lo + 1, g - 8), g, rock);
            } else
                fill(g + top + 1, g + top + 30, air);
        }
        if (bridge && (u == 3 || u == 12) && (v == 3 || v == 12))
            fill(48, g + 7, brick);
    }
    if (city) {
        if (street) {
            auto shape = junction(edges(false));
            string prefix = (p.primaryX || p.primaryZ) ? "street_large_" : "street_";
            int slope = -1;
            if (shape.name == "straight" && !highway && !rail && c.terrainLevels) {
                for (int side = 0; side < 4; side++) {
                    if ((side % 2 == 0 && !p.streetZ) || (side % 2 && !p.streetX))
                        continue;
                    int index[] = {8, 143, 248, 128};
                    if (c.terrainLevel(heights[index[side]]) == c.level + 1) {
                        slope = side;
                        break;
                    }
                }
            }
            if (slope >= 0)
                stamp(t, pal, prefix + "stair", g, k, (slope + 1) % 4, false, true);
            else
                stamp(t, pal, prefix + shape.name, g, k, shape.turns, false, true);
            if (!highway && !rail && slope < 0 && c.frontChance > 0)
                for (int side = 0; side < 4; side++) {
                    if (mix(k + 120 + side) % 100 >= c.frontChance)
                        continue;
                    int nx = x + ddx[side], nz = z + ddz[side];
                    if (buildingLot(c, seed, nx, nz, Plan(c, seed, nx, nz)))
                        stamp(t, pal, select("fronts", mix(k + side)), g + 1, k, (side + 1) % 4);
                }
        } else if (buildingLot(c, seed, x, z, p)) {
            building(t, c, seed, x, z, k, {}, &heights);
        } else if (mix(k + 6) % 100 < c.parks) {
            stamp(t, pal, select("parks", mix(k)), g, k);
        } else if (mix(k + 7) % 100 < c.fountainChance) {
            stamp(t, pal, select("fountains", mix(k)), g, k);
        }
        for (int i = 0; i < 256; ++i) {
            int u = i % 16, v = i / 16;
            auto rand = mix(k + i);
            if (rand % 100 < c.debris && (!t.at(u, g + 1, v) || t.at(u, g + 1, v) == &air))
                t.put(u, g + 1, v, rubble);
            if (mix(rand) % 100 < c.foliage && (!t.at(u, g + 1, v) || t.at(u, g + 1, v) == &air)) {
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
        int y = c.baseY - 18;
        int delta = p.stationDelta;
        auto platform = p.railX && !p.railZ && !p.railEnd ? platformAt(c, seed, x, z, delta) : Platform{};
        if (p.railX && p.railZ) {
            stamp(t, pal, p.railBend ? "rails_bend" : "rails_3split", y, k, 0, false, false, p.railMirror);
        } else if (p.railEnd) {
            stamp(t, pal, "rails_horizontal_end", y, k, 0, false, false, p.railEnd > 0);
        } else if (platform.extension) {
            stamp(t, pal, platform.surface ? "station_open" : "station_underground", platform.surface ? g : y,
                  k);
        } else if (platform.surface && platform.distance <= 2) {
            if (!delta)
                stamp(t, pal, platform.roof ? "station_openroof" : "station_open", g, k);
            else {
                // The two Java ramp pieces rise twelve and six blocks.
                // Mirror east/west without swapping the three tracks.
                bool outer = platform.distance == 2;
                stamp(t, pal, outer ? "rails_down2" : "rails_down1", outer ? y : y + 12, k, 0, false, false,
                      delta > 0);
            }
        } else if (p.railX && c.stations && p.city && delta == 0) {
            stamp(t, pal, "station_underground_stairs", y, k);
            for (int i = 1; i <= 2 + c.level; i++)
                stamp(t, pal, "station_staircase", y + 6 * i, k);
            stamp(t, pal, "station_staircase_surface", g, k);
        } else {
            string track = p.railX ? "rails_horizontal" : "rails_vertical";
            if (waterway && !city)
                track += "_water";
            stamp(t, pal, track, y, k, 0, false, false, p.railMirror);
            if (p.railX && !city && !c.floating && !c.flood && !c.cave && !c.desert && !sphere &&
                hash(seed, x, z - 1, 1) % 100 < c.dungeonChance) {
                Plan north(c, seed, x, z - 1);
                if (!north.city && !north.highX && !north.highZ) {
                    for (int u = 7; u <= 8; u++)
                        for (int v = 0; v <= 4; v++)
                            for (int h = 1; h <= 3; h++)
                                t.put(u, y + h, v, air);
                }
            }
        }
        if (p.railX && !p.railZ && !p.railEnd && p.tracks < 3) {
            for (int lane : {5, 7, 9}) {
                if ((p.tracks == 1) == (lane == 7))
                    continue;
                for (int u = 0; u < 16; u++)
                    for (int h = y + 1; h <= g + 1; h++) {
                        auto cell = t.at(u, h, lane);
                        if (cell && cell->find("rail[") != string::npos)
                            t.put(u, h, lane, brick);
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
        if (c.scattered && !tunnel && !bridge && !c.shoreBiome) {
            for (int d = 0; d < 4; d++) {
                auto site = scatter(seed, x + ddx[d], z + ddz[d], false, &c);
                if (!site.candidate || !site.name.starts_with("highway_") || site.turn != (d + 2) % 4)
                    continue;
                for (int i = 0; i < 16; i++)
                    for (int h = g + 9; h <= t.top; h++) {
                        int u = d == 1 ? 15 : d == 3 ? 0 : i, v = d == 0 ? 0 : d == 2 ? 15 : i;
                        auto s = t.at(u, h, v);
                        if (s && s->ends_with("iron_bars"))
                            t.put(u, h, v, air);
                    }
            }
        }
        if (!tunnel && !c.floating)
            for (int j : {2, 13})
                for (int y = g; y < g + 8; y++)
                    t.put(j, y, j, brick);
    }
    if (p.monoStation >= 0)
        stamp(t, pal, "monorails_station", g - 2, k, p.monoStation, true);
    else if ((p.monoX || p.monoZ) && !(sphere && p.monoX && p.monoZ))
        stamp(t, pal, p.monoX && p.monoZ ? "monorails_both" : "monorails_vertical", g - 2, k,
              p.monoX && !p.monoZ, true);
    // Roll the same explosion from either side of a chunk boundary. Only
    // its source needs to be a city. The protected blocks are never replaced.
    if (c.craters == 0 && c.miniCraters == 0)
        return;
    std::vector<Explosion> blasts;
    for (bool big : {true, false}) {
        if (!(big ? c.craters : c.miniCraters))
            continue;
        int reach = ((big ? c.blastMax : c.smallMax) + 15) / 16;
        for (int a = -reach; a <= reach; a++)
            for (int b = -reach; b <= reach; b++) {
                auto blast = explosionAt(c, seed, x + a, z + b, 0, big);
                if (!blast.radius)
                    continue;
                int cx = blast.x - x * 16, cz = blast.z - z * 16, r = blast.radius;
                if (cx + r < 0 || cx - r > 15 || cz + r < 0 || cz - r > 15)
                    continue;
                if (!(a || b) ? !p.city : !Plan(c, seed, x + a, z + b).city)
                    continue;
                // Centre heights use the closest available terrain sample, without
                // forcing another chunk to load on a generation worker.
                blast.y += 6 * c.terrainLevel(heights[std::clamp(cz, 0, 15) * 16 + std::clamp(cx, 0, 15)]);
                blasts.push_back(blast);
            }
    }
    if (blasts.empty())
        return;
    // Java adds all overlapping blast contributions before rolling a block
    // once. Bound scratch space and iteration to the current vertical column.
    static const string bars = "iron_bars";
    for (int u = 0; u < 16; u++)
        for (int v = 0; v < 16; v++) {
            std::array<float, 384> column{};
            int low = 320, high = -65;
            for (auto const &blast : blasts) {
                double dx = blast.x + .5 - (16 * x + u), dz = blast.z + .5 - (16 * z + v);
                double remaining = blast.radius * blast.radius - dx * dx - dz * dz;
                if (remaining <= 0)
                    continue;
                int height = int(std::ceil(std::sqrt(remaining)));
                int first = std::max(-64, blast.y - height + 1), last = std::min(319, blast.y + height);
                low = std::min(low, first);
                high = std::max(high, last);
                for (int y = first; y <= last; y++)
                    column[y + 64] += blast.damage(16 * x + u, y, 16 * z + v);
            }
            for (int y = low; y <= high; y++) {
                float damage = column[y + 64];
                if (!damage)
                    continue;
                auto state = t.at(u, y, v);
                if (state && (*state == air || state->find("bedrock") != string::npos ||
                              state->find("end_portal") != string::npos || state->ends_with("end_gateway")))
                    continue;
                if (state && (state->find("glass") != string::npos || state->ends_with("dirt") ||
                              state->ends_with("podzol") || state->ends_with("_sapling") ||
                              state->ends_with("_leaves")))
                    damage *= 2.5f;
                auto roll = hash(k, u * 16 + v, y, 156);
                if (double(roll >> 11) * 0x1p-53 > damage)
                    continue;
                bool metal = damage < .7f && t.bars[(y + 64) * 256 + v * 16 + u] && mix(roll) % 10 < 7;
                bool wet = c.allowWater && !c.desert && !c.floating && y <= (c.flood ? 89 : c.cave ? 32 : 63);
                t.put(u, y, v, metal ? bars : wet ? water : air);
            }
        }
}
} // namespace lost
