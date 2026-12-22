// BuildingInfo uses QualityRandom. Centres, explosion origins and the
// permutation table use the 48-bit java.util.Random sequence instead.
struct BuildingRandom {
    Key u, v = 4101842887655102017ULL, w = 1;
    BuildingRandom(Key seed, int x, int z) {
        u = (seed + Key(z) * 341873128712ULL + Key(x) * 132897987541ULL) ^ v;
        next();
        v = u;
        next();
        w = v;
        next();
    }
    Key next() {
        u = u * 2862933555777941757ULL + 7046029254386353087ULL;
        v ^= v >> 17;
        v ^= v << 31;
        v ^= v >> 8;
        w = 4294957665ULL * uint32_t(w) + (w >> 32);
        Key x = u ^ (u << 21);
        x ^= x >> 35;
        x ^= x << 4;
        return (x + v) ^ w;
    }
    float chance() { return float(next() >> 40) * 0x1p-24f; }
    int bound(int n) {
        if (n <= 0)
            return 0;
        for (;;) {
            Key a = next() >> 33;
            if ((n & (n - 1)) == 0)
                return int((a * n) >> 31);
            if (a - a % n + n - 1 < (1ULL << 31))
                return int(a % n);
        }
    }
};

class RarityMap {
    std::array<unsigned char, 256> table{};

  public:
    double ox = 0, oz = 0;
    double noise(double x, double z) const {
        constexpr double f = .3660254037844386, g = .21132486540518713;
        double skew = (x + z) * f;
        int a = int(std::floor(x + skew)), b = int(std::floor(z + skew));
        double t = (a + b) * g;
        x -= a - t;
        z -= b - t;
        int i = x > z, j = 1 - i;
        auto corner = [&](int u, int v, double dx, double dz) {
            constexpr int gx[] = {1, -1, 1, -1, 1, -1, 1, -1, 0, 0, 0, 0},
                          gz[] = {1, 1, -1, -1, 0, 0, 0, 0, 1, -1, 1, -1};
            int id = table[(a + u + table[(b + v) & 255]) & 255] % 12;
            double q = .5 - dx * dx - dz * dz;
            if (q < 0)
                return 0.;
            q *= q;
            return q * q * (dx * gx[id] + dz * gz[id]);
        };
        return 70. * (corner(0, 0, x, z) + corner(i, j, x - i + g, z - j + g) +
                      corner(1, 1, x - 1 + 2 * g, z - 1 + 2 * g));
    }

  public:
    Key seed = 0;
    RarityMap() = default;
    explicit RarityMap(Key value) : seed(value) {
        JavaRandom random(seed);
        init(random);
    }
    void init(JavaRandom &random) {
        ox = random.fraction() * 256;
        oz = random.fraction() * 256;
        random.fraction();
        for (int i = 0; i < 256; i++)
            table[i] = static_cast<unsigned char>(i);
        for (int i = 0; i < 256; i++)
            std::swap(table[i], table[i + random.bound(256 - i)]);
    }
    float factor(int x, int z) const {
        double v = 0;
        for (int scale : {1, 2, 4, 8})
            v += noise(x / 7. / scale, z / 7. / scale) * scale;
        return float(std::max(0., v * .1 - .2));
    }
};
// LostCityTerrainFeature allocates rubble, leaves, then ruin noise from
// a single LegacyRandomSource. Each octave consumes the final nextInt(1).
struct RuinField {
    Key seed;
    std::array<RarityMap, 12> layers;
    explicit RuinField(Key value) : seed(value) {
        JavaRandom random(seed);
        for (auto &layer : layers) {
            layer.init(random);
            random.bits(31);
        }
    }
    double sample(int first, double x, double z) const {
        double total = 0, scale = 1, weight = .55;
        for (int i = first; i < first + 4; i++) {
            auto const &layer = layers[i];
            total += layer.noise(x * scale + layer.ox, z * scale + layer.oz) * weight;
            scale *= first == 4 ? 2. : .5;
            weight *= 2;
        }
        return total;
    }
    int cut(int x, int z, int u, int v) const { return int(sample(8, x + u / 16., z + v / 16.)); }
    int growth(int x, int z, int u, int v, int divisor) const {
        return int(sample(4, x + u / 64., z + v / 64.) / divisor);
    }
};
inline RuinField const &ruinField(Key seed) {
    thread_local RuinField field(seed);
    if (field.seed != seed)
        field = RuinField(seed);
    return field;
}
inline float largeFactor(Key seed, int x, int z) {
    thread_local RarityMap map(seed);
    if (map.seed != seed)
        map = RarityMap(seed);
    return map.factor(x, z);
}

struct Explosion {
    int radius = 0, x = 0, y = 0, z = 0;
    float damage(int u, int h, int v) const {
        double dx = x + .5 - u, dy = y + .5 - h, dz = z + .5 - v;
        double d = dx * dx + dy * dy + dz * dz;
        return d < radius * radius ? float(3. * (radius - std::sqrt(d)) / radius) : 0.f;
    }
};
inline Explosion explosionAt(Settings const &c, Key seed, int x, int z, int level, bool big) {
    JavaRandom roll(seed + Key(z) * (big ? 295075153ULL : 1400305337ULL) +
                    Key(x) * (big ? 797003437ULL : 573259391ULL));
    if (float(roll.bits(24)) * 0x1p-24f >= float((big ? c.craters : c.miniCraters) / 100.))
        return {};
    int rad = big ? c.blastMin : c.smallMin, low = big ? c.blastLow : c.smallLow;
    return {rad + roll.bound((big ? c.blastMax : c.smallMax) - rad), x * 16 + roll.bound(16),
            level * 6 + low + roll.bound((big ? c.blastHigh : c.smallHigh) - low), z * 16 + roll.bound(16)};
}
