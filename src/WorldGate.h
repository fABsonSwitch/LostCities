#pragma once
#include <filesystem>
#include <fstream>
#include <string>

namespace lost {
// Positive identification only. A seed, a level name or a low tick count
// cannot distinguish a new save from an existing world.
inline bool cityWorld(std::filesystem::path root, bool newLevel) {
    namespace fs = std::filesystem;
    if (root.empty())
        return false;
    root = root.lexically_normal();
    if (root.filename().empty())
        root = root.parent_path();
    if (root.empty() || !fs::is_directory(root / "db"))
        return false;
    auto marker = root / "fabs-lostcities.world";
    constexpr char signature[] = "fABs LostCities world v1";
    auto status = fs::symlink_status(marker);
    if (!fs::exists(status)) {
        if (!newLevel)
            return false;
        std::ofstream output(marker, std::ios::binary);
        output << signature;
        output.close();
        if (!output)
            return false;
    } else if (!fs::is_regular_file(status))
        return false;
    if (fs::file_size(marker) != sizeof(signature) - 1)
        return false;
    std::ifstream input(marker, std::ios::binary);
    std::string saved;
    return std::getline(input, saved) && saved == signature;
}
} // namespace lost
