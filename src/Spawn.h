#pragma once
#include "City.h"
#include <optional>

namespace lost {
inline auto const &landingColumns() {
    static constexpr auto columns = [] {
        std::array<std::pair<int, int>, 625> result{};
        int index = 0;
        for (int r = 0; r <= 12; r++)
            for (int u = -r; u <= r; u++)
                for (int v = -r; v <= r; v++)
                    if (u == r || u == -r || v == r || v == -r)
                        result[index++] = {u, v};
        return result;
    }();
    return columns;
}
struct SpawnCandidate {
    int x, z;
};
// Search in concentric rings without loading terrain. Validate walkability against
// the finished blocks before changing any world spawn point.
inline std::optional<SpawnCandidate> spawnCandidate(Settings const &c, Key seed, int sx, int sz) {
    for (int radius = 0; radius <= c.spawnRadius; radius++) {
        for (int u = -radius; u <= radius; u++)
            for (int v = -radius; v <= radius; v++) {
                if (std::max(abs(u), abs(v)) != radius)
                    continue;
                int x = sx + u, z = sz + v;
                Plan p(c, seed, x, z);
                bool street = p.streetX || p.streetZ;
                if (c.spawnMode == "wilderness") {
                    if (p.city || p.railX || p.railZ || p.highX || p.highZ || c.floating || c.flood)
                        continue;
                } else {
                    if (!p.city)
                        continue;
                    if (c.spawnMode == "building") {
                        if (street)
                            continue;
                        if (!buildingLot(c, seed, x, z, p))
                            continue;
                    } else if (!street || p.highX || p.highZ)
                        continue;
                }
                return SpawnCandidate{x, z};
            }
    }
    return std::nullopt;
}
} // namespace lost
