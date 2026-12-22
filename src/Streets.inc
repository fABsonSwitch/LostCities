// Hierarchical grid v1. Coordinate inputs are zero-extended before mixing.
// Java's floorMod on signed long differs from unsigned remainder.
struct Street {
    int rank = 0;
    bool eastWest = false, northSouth = false;
};
inline Key dimensionSalt(string const &id) {
    Key value = 14695981039346656037ULL;
    for (unsigned char ch : id)
        value = (value ^ ch) * 1099511628211ULL;
    return mix(value);
}
inline Street streetAt(Settings const &c, Key seed, int x, int z) {
    auto stream = [&](Key salt, int a = 0, int b = 0, int n = 0) {
        return mix(seed ^ c.dimensionKey ^ 0x4847524944563101ULL ^ salt ^
                   mix(Key(uint32_t(a)) + 0x9e3779b97f4a7c15ULL) ^
                   mix(Key(uint32_t(b)) - 4417276706812531889ULL) ^
                   mix(Key(uint32_t(n)) + 1609587929392839161ULL));
    };
    auto unit = [](Key k) { return double(k >> 11) * 0x1p-53; };
    auto index = [](Key k, int n) { return mod(int(int64_t(k) % n), n); };
    auto bound = [&](bool vertical, int pos) {
        int spacing = vertical ? c.mainSpacing : c.mainSpacingZ;
        int shift = index(stream(vertical ? 6875903210333358961ULL : 8294145508488908685ULL), spacing);
        auto active = [&](int i) {
            return i % c.forceEvery == 0 ||
                   unit(vertical ? stream(3198955005938981865ULL, i) : stream(6404971636552527345ULL, 0, i)) <
                       c.primaryChance * .01f;
        };
        int a = divFloor(pos - shift, spacing);
        while (!active(a))
            --a;
        int b = a + 1;
        while (!active(b))
            ++b;
        return std::array<int, 3>{a, shift + a * spacing, shift + b * spacing};
    };
    auto [bx, x0, x1] = bound(true, x);
    auto [bz, z0, z1] = bound(false, z);
    if (x == x0 || z == z0)
        return {3, z == z0, x == x0};
    double density = unit(stream(2806881186627771953ULL, bx, bz));
    auto subdivision = [&](bool vertical, int pos, int &lo, int &hi) {
        int minimum = vertical ? c.secondaryMinX : c.secondaryMinZ,
            maximum = vertical ? c.secondaryMaxX : c.secondaryMaxZ;
        double variation = unit(stream(vertical ? 1788714611344642110ULL : 5163674781993882360ULL, bx, bz));
        int count = minimum + int((density * .75 + variation * .25) * (maximum - minimum + 1));
        Key salt = vertical ? 6968561696605253175ULL : 4172333008996019190ULL;
        std::array<int, 8> selected{};
        int used = 0;
        for (; used < count; ++used) {
            int best = -1;
            Key priority = 0;
            for (int j = c.edge; j <= hi - lo - c.edge; j++) {
                bool valid = true;
                for (int i = 0; i < used; i++)
                    if (std::abs(j - selected[i]) < c.spacing) {
                        valid = false;
                        break;
                    }
                if (!valid)
                    continue;
                auto rank = stream(salt, bx, bz, j);
                if (best < 0 || rank < priority) {
                    best = j;
                    priority = rank;
                }
            }
            if (best < 0)
                break;
            selected[used] = best;
        }
        int start = lo, cell = 0;
        for (int i = 0; i < used; i++) {
            int v = start + selected[i];
            if (pos == v)
                return -1;
            if (pos < v)
                hi = std::min(hi, v);
            else {
                lo = std::max(lo, v);
                ++cell;
            }
        }
        return cell;
    };
    int a = subdivision(true, x, x0, x1), b = subdivision(false, z, z0, z1);
    if (a < 0 || b < 0)
        return {2, b < 0, a < 0};
    auto random = [&](Key salt) { return stream(salt, bx, bz, a * 257 + b); };
    if (unit(random(8872584829059946125ULL)) >= c.tertiaryChance * .01f)
        return {};
    int first = index(random(1502222246920568400ULL), 4);
    for (int n = 0; n < 4; n++) {
        int dir = (first + n) % 4;
        bool vertical = dir < 2;
        int across = vertical ? x1 - x0 : z1 - z0, along = vertical ? z1 - z0 : x1 - x0;
        if (across < 4 || along - 2 < c.shortMin)
            continue;
        int len = c.shortMin +
                  index(random(7783330291406502885ULL), std::min(c.shortMax, along - 2) - c.shortMin + 1);
        int origin = 2 + index(random(5957857806260780280ULL), across - 3);
        int distance = dir == 0 ? z1 - z : dir == 1 ? z - z0 : dir == 2 ? x1 - x : x - x0;
        if (distance <= len && (vertical ? x - x0 : z - z0) == origin)
            return {1, !vertical, vertical};
        break;
    }
    return {};
}
