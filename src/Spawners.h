#pragma once
#include "City.h"

namespace lost {
// Compiled at mod startup. Generation workers never read other mods or files.
class SpawnerPool {
    static constexpr char const *ids[] = {"minecraft:zombie", "minecraft:skeleton", "minecraft:spider",
                                          "minecraft:blaze", "minecraft:witch"};
    std::array<bool, 5> allowed{};
    std::array<int, 5> choices{};
    int count = 0;
    bool automatic = false;

  public:
    SpawnerPool(Settings const &cfg, Json const &config, bool undeadLoaded) {
        if (!cfg.spawners)
            return;
        automatic = undeadLoaded && config.value("zombiesOnlyWithUndead", true);
        if (automatic)
            allowed[0] = true;
        else
            allowed = {config.value("allowZombie", true), config.value("allowSkeleton", true),
                       config.value("allowSpider", true), config.value("allowBlaze", true),
                       undeadLoaded && config.value("allowWitch", false)};
        for (int i = 0; i < int(allowed.size()); ++i)
            if (allowed[i])
                choices[count++] = i;
    }
    char const *select(Key key, bool hard) const {
        if (!count)
            return nullptr;
        // Keep the old normal and difficult room assignments whenever allowed.
        int original = hard ? (key % 2 ? 3 : 4) : int((key % 3 + 1) % 3);
        return ids[allowed[original] ? original : choices[mix(key) % count]];
    }
    string summary() const {
        if (!count)
            return "off";
        if (automatic)
            return "zombie (Undead Apocalypse)";
        string result;
        for (int i = 0; i < count; i++) {
            if (i)
                result += ", ";
            result += ids[choices[i]] + 10;
        }
        return result;
    }
};
} // namespace lost
