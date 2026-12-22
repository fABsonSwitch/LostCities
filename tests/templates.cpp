#include "../src/City.h"
#include <chrono>
#include <fstream>
#include <iostream>
using namespace lost;
int main() {
    Catalog cat(Json::parse(std::ifstream("catalog.json")));
    Key sum = 0;
    int count = 0;
    auto start = std::chrono::steady_clock::now();
    for (Key r = 0; r < 16; r++) {
        auto pal = cat.base(mix(r), r % 2);
        for (auto const &[name, part] : cat.data.at("parts").items()) {
            Tile t;
            cat.stamp(t, pal, name, 72, r, 0, r % 3 == 0, r % 3 == 1);
            for (int i = (72 + 64) * 256; i < (t.top + 65) * 256; ++i) {
                if (t.cells[i]) {
                    for (auto ch : *t.cells[i])
                        sum = sum * 31 + ch;
                    sum = sum * 31 + t.bars[i] + i;
                }
            }
            ++count;
        }
    }
    if (count != 3312 || sum != 0x27e69e5a6379a193ULL)
        return 1;
    std::cout << count << " " << std::hex << sum << " " << std::dec
              << std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() << "s\n";
}
