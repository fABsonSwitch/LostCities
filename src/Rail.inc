// Railway.getRailChunkTypeInternal. Determine endpoints from city candidates
// only. Never recurse through Plan or request terrain from a neighbouring chunk.
struct RailReach {
    Settings const &c;
    Key seed;
    bool city(int x, int z) const { return coverage(c, seed, x, z) > c.threshold / 100.f; }
    unsigned station(int x, int z, int tracks) const {
        if (city(x, z))
            return 3;
        int sx = c.railXSpacing, sz = c.railZSpacing;
        auto diagonals = [&](int a) { return city(a, z - sz) || city(a, z + sz); };
        bool east = tracks != 2 && city(x + sx, z);
        // In 13.0.1 both three-track tests include the same eastern city.
        bool west = tracks == 3 ? east : tracks == 1 && city(x - sx, z);
        if (tracks != 1) {
            east = east || diagonals(x + sx);
            west = west || diagonals(x - sx);
        }
        return unsigned(west) | (unsigned(east) << 1);
    }
    bool bend(int x, int z) const {
        int half = c.railXSpacing / 2, sz = c.railZSpacing;
        int d = mod(x + 1, 2 * c.railXSpacing) == half ? half : -half;
        return city(x + d, z) || city(x - d, z - sz) || city(x - d, z + sz);
    }
    bool branch(int x, int z) const {
        int half = c.railXSpacing / 2, sz = c.railZSpacing;
        if (!mod(z + 1, 2 * sz))
            return bend(x, z);
        return city(x - half, z) || city(x + half, z) || bend(x, z - sz) || bend(x, z + sz);
    }
};

inline BuildingRandom stationRoll(Key seed, int x, int z) {
    return BuildingRandom(seed + Key(z) * 2600003897ULL + Key(x) * 43600002517ULL, 0, 0);
}
struct Platform {
    bool station = false, surface = false, roof = false, extension = false;
    int distance = 0;
};
inline Platform platformAt(Settings const &c, Key seed, int x, int z, int delta) {
    Platform result;
    if (!c.stations || std::abs(delta) > 3)
        return result;
    int origin = x - delta;
    if (coverage(c, seed, origin, z) <= c.threshold / 100.f)
        return result;
    auto random = stationRoll(seed, origin, z);
    result.station = true;
    result.surface = c.surfaceStations && !c.flood && c.railXSpacing >= 6 && random.chance() < .5f &&
                     !highwayAt(c, seed, origin, z) && !(highwayAt(c, seed, origin - 1, z) & 2) &&
                     !(highwayAt(c, seed, origin + 1, z) & 2);
    result.roof = result.surface && random.chance() >= .5f;
    result.distance = std::abs(delta);
    if (delta) {
        int d = delta > 0 ? 1 : -1;
        bool extend = stationRoll(seed, origin + d, z).chance() < .4f &&
                      (!result.surface || (c.railXSpacing >= 8 && !highwayAt(c, seed, origin + 2 * d, z)));
        if (extend) {
            result.extension = result.distance == 1;
            --result.distance;
        }
    }
    return result;
}
