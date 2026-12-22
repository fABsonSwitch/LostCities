// Intercity network v1. A generation worker computes a planning cell once.
// Never request other world chunks from inside the decoration hook.
class HighwayNetwork {
    using Point = std::pair<int, int>;
    struct Hub {
        Point pos;
        int score = -1;
    };
    struct Candidate {
        int distance, penalty;
        Key rank, tie;
        Point target;
        int sector;
        auto operator<=>(Candidate const &) const = default;
    };
    using Grid = std::array<unsigned char, 128 * 128>;
    std::map<Point, Grid> grids;
    std::map<Point, Hub> hubs;
    std::map<Point, std::vector<Point>> links;
    Key seed = 0, dimension = 0;
    int rx = 0, rz = 0, low = 0, high = 0;
    double frequency = -1;
    bool large = false;
    Key stream(Key salt, Point p, int extra) const {
        return mix(seed ^ dimension ^ 0x494e544552563101ULL ^ salt ^
                   mix(Key(uint32_t(p.first)) + 0x9e3779b97f4a7c15ULL) ^
                   mix(Key(uint32_t(p.second)) - 4417276706812531889ULL) ^
                   mix(Key(uint32_t(extra)) + 1609587929392839161ULL));
    }
    Key pairHash(Key salt, Point a, Point b) const {
        if (a > b)
            std::swap(a, b);
        Key v = mix(uint32_t(b.first) ^ (Key(uint32_t(b.second)) << 32));
        return stream(salt, a, int(v ^ (v >> 32)));
    }
    int score(int x, int z) const {
        float value = 0;
        if (large)
            value = largeFactor(seed, x, z);
        else {
            int span = (high + 15) / 16;
            for (int u = x - span; u <= x + span; u++)
                for (int v = z - span; v <= z + span; v++) {
                    if (JavaRandom(Key(v) * 797003437 + Key(u) * 295075153).fraction() >= frequency / 100.)
                        continue;
                    int r = low + JavaRandom(Key(v) * 100001653 + Key(u) * 295075153).bound(high - low);
                    int sq = ((u - x) * (u - x) + (v - z) * (v - z)) * 256;
                    if (sq < r * r)
                        value += float((r - std::sqrt(double(sq))) / r);
                    if (value >= 1)
                        return 1000000;
                }
        }
        return int(std::lround(std::min(1.f, value) * 1000000.f));
    }
    Hub hub(Point cell) {
        auto [it, fresh] = hubs.try_emplace(cell);
        Hub &best = it->second;
        if (!fresh)
            return best;
        int dx = stream(2879128996538896590ULL, cell, 0) % 16,
            dz = stream(2879128996538896590ULL, cell, 1) % 16;
        auto h = int64_t(stream(7028662049576040780ULL, cell, 0)) % 2147483647LL;
        int extra = int(h < 0 ? h + 2147483647LL : h);
        Key prev = 0;
        for (int i = dx; i < 128; i += 16)
            for (int j = dz; j < 128; j += 16) {
                int x = 128 * cell.first + i, z = 128 * cell.second + j;
                if (mod(x + 1, rx) == rx / 2 || mod(x + 1, rx) == 0)
                    x += i == 127 ? -1 : 1;
                if (mod(z + 1, rz) == 0)
                    z += j == 127 ? -1 : 1;
                auto tie = stream(6717584272930270193ULL, {x, z}, extra);
                if (best.score == 1000000 && tie >= prev)
                    continue;
                int value = score(x, z);
                if (value >= 200000 && (value > best.score || (value == best.score && tie < prev))) {
                    best = {{x, z}, value};
                    prev = tie;
                }
            }
        return best;
    }
    std::vector<Point> const &neighbours(Point source) {
        auto [it, fresh] = links.try_emplace(source);
        auto &list = it->second;
        if (!fresh)
            return list;
        auto a = hub(source);
        if (a.score < 0)
            return list;
        std::vector<Candidate> choices;
        for (int i = -2; i <= 2; i++)
            for (int j = -2; j <= 2; j++) {
                Point target = {source.first + i, source.second + j};
                auto b = hub(target);
                if (b.score < 0)
                    continue;
                int dx = b.pos.first - a.pos.first, dz = b.pos.second - a.pos.second;
                int d = dx * dx + dz * dz;
                if (d < 64 * 64 || d > 320 * 320)
                    continue;
                int dir = std::abs(dx) >= std::abs(dz) ? (dx >= 0 ? 0 : 1) : (dz >= 0 ? 2 : 3);
                choices.push_back({d, -b.score, pairHash(3805111893525112560ULL, source, target),
                                   pairHash(8265535682276220840ULL, source, target), target, dir});
            }
        std::sort(choices.begin(), choices.end());
        if (!choices.empty()) {
            list.push_back(choices[0].target);
            for (auto const &candidate : choices)
                if (candidate.sector != choices[0].sector) {
                    list.push_back(candidate.target);
                    break;
                }
            if (list.size() == 1 && choices.size() > 1)
                list.push_back(choices[1].target);
        }
        return list;
    }
    static int dist(Point a, Point b) { return std::abs(b.first - a.first) + std::abs(b.second - a.second); }
    void build(Grid &grid, Point cell) {
        int x0 = cell.first * 128, z0 = cell.second * 128;
        for (int i = -2; i <= 2; i++)
            for (int j = -2; j <= 2; j++) {
                Point first = {cell.first + i, cell.second + j};
                for (auto second : neighbours(first)) {
                    if (first >= second)
                        continue;
                    Point a = hub(first).pos, b = hub(second).pos;
                    if (std::max(a.first, b.first) < x0 || std::max(a.second, b.second) < z0 ||
                        std::min(a.first, b.first) >= x0 + 128 || std::min(a.second, b.second) >= z0 + 128)
                        continue;
                    auto const &peers = neighbours(second);
                    if (std::find(peers.begin(), peers.end(), first) == peers.end())
                        continue;
                    auto line = [&](Point p, Point q, bool draw) {
                        int dx = (q.first > p.first) - (q.first < p.first),
                            dz = (q.second > p.second) - (q.second < p.second);
                        int sum = 0, length = dist(p, q);
                        if (!length)
                            return 0;
                        for (int n = 0; n <= length; n += draw ? 1 : 8) {
                            int x = p.first + dx * n, z = p.second + dz * n;
                            if (draw) {
                                if (unsigned(x - x0) < 128 && unsigned(z - z0) < 128)
                                    grid[(z - z0) * 128 + x - x0] |= dx ? 1 : 2;
                            } else if (dist({x, z}, a) > 16 && dist({x, z}, b) > 16)
                                sum += score(x, z);
                        }
                        return sum;
                    };
                    Point bend = {b.first, a.second}, other = {a.first, b.second};
                    if (a.first != b.first && a.second != b.second) {
                        int h = line(a, bend, false) + line(bend, b, false);
                        int v = line(a, other, false) + line(other, b, false);
                        if (v < h || (h == v && (pairHash(1866956758046288880ULL, first, second) & 1)))
                            bend = other;
                    }
                    line(a, bend, true);
                    line(bend, b, true);
                }
            }
    }

  public:
    int at(Settings const &c, Key world, int x, int z) {
        if (!c.highways || (!c.large && !c.frequency))
            return 0;
        if (seed != world || dimension != c.dimensionKey || rx != c.railXSpacing || rz != c.railZSpacing ||
            low != c.minRadius || high != c.maxRadius || frequency != c.frequency || large != c.large) {
            grids.clear();
            links.clear();
            hubs.clear();
            seed = world;
            dimension = c.dimensionKey;
            rx = c.railXSpacing;
            rz = c.railZSpacing;
            low = c.minRadius;
            high = c.maxRadius;
            frequency = c.frequency;
            large = c.large;
        }
        Point key = {divFloor(x, 128), divFloor(z, 128)};
        if (grids.size() >= 32 && !grids.contains(key)) {
            grids.clear();
            links.clear();
            hubs.clear();
        }
        auto [it, fresh] = grids.try_emplace(key);
        if (fresh)
            build(it->second, key);
        return it->second[mod(z, 128) * 128 + mod(x, 128)];
    }
};
inline int highwayAt(Settings const &c, Key seed, int x, int z) {
    thread_local HighwayNetwork roads;
    return roads.at(c, seed, x, z);
}
