struct Sphere {
    int x = 0, z = 0;
    float radius = 0;
    bool enabled = false, north = false, south = false, west = false, east = false;
    bool inside(int cx, int cz) const {
        int u = std::max(std::abs(cx * 16 - x), std::abs(cx * 16 + 15 - x));
        int v = std::max(std::abs(cz * 16 - z), std::abs(cz * 16 + 15 - z));
        return enabled && u * u + v * v <= (radius - 2) * (radius - 2);
    }
    bool intersects(int cx, int cz) const {
        int u = std::clamp(x - cx * 16, 0, 15) + cx * 16 - x;
        int v = std::clamp(z - cz * 16, 0, 15) + cz * 16 - z;
        return enabled && u * u + v * v <= radius * radius;
    }
};
// Java chooses the sphere independently from the city at its centre.
// An explicit origin override translates the whole grid by eight chunks.
inline Sphere sphereAt(Settings const &c, Key seed, int cx, int cz) {
    JavaRandom random(seed + Key(cx) * 961744153ULL + Key(cz) * 837971201ULL);
    auto chance = [&] { return float(random.bits(24)) * 0x1p-24f; };
    bool enabled = chance() < c.sphereChance / 100.f || (c.origin && !cx && !cz);
    int range = c.maxRadius - c.minRadius;
    float r = c.minRadius + 1.2f * random.bound(range);
    if (range == 1)
        random.bits(31);
    return {cx * 16 + random.bound(16) - 8,
            cz * 16 + random.bound(16) - 8,
            r,
            enabled,
            chance() < .8f,
            chance() < .8f,
            chance() < .8f,
            chance() < .8f};
}
inline Sphere activeSphere(Settings const &c, Key seed, int cx, int cz) {
    auto sphere = sphereAt(c, seed, cx, cz);
    if (!sphere.enabled || c.minRadius + 1.2f * (c.maxRadius - c.minRadius) < 120)
        return sphere;
    for (int dx : {-16, 0, 16})
        for (int dz : {-16, 0, 16}) {
            if (!dx && !dz)
                continue;
            auto other = sphereAt(c, seed, cx + dx, cz + dz);
            int x = other.x - sphere.x, z = other.z - sphere.z;
            float r = other.radius + sphere.radius;
            if (other.enabled && other.radius > sphere.radius && x * x + z * z <= r * r)
                sphere.enabled = false;
        }
    return sphere;
}
inline bool monorailAt(Settings const &c, Key seed, int x, int z, bool eastWest) {
    int offset = c.origin ? 0 : 8;
    if (!c.monorail || mod((eastWest ? z : x) - offset, 16))
        return false;
    for (int sign : {-1, 1}) {
        bool ok = false;
        int m = mod(sign * (offset - (eastWest ? x : z)), 16);
        for (int n = m ? m : 16; n < 64; n += 16) {
            auto other = activeSphere(c, seed, x + (eastWest ? n * sign : 0), z + (eastWest ? 0 : n * sign));
            if (!other.enabled)
                continue;
            ok = eastWest ? (sign > 0 ? other.west : other.east) : (sign > 0 ? other.north : other.south);
            break;
        }
        if (!ok)
            return false;
    }
    return true;
}
