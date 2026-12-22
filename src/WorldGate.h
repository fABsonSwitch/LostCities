#pragma once
#include <filesystem>
#include <fstream>
#include <string>

namespace lost {
// Positive identification only. A seed, a level name or a low tick count
// cannot distinguish a new save from an existing world.
enum class Access { Protected, NewChunks, City };
inline Access worldAccess(std::filesystem::path root, bool newLevel, bool expand) {
    namespace fs = std::filesystem;
    if (root.empty())
        return Access::Protected;
    root = root.lexically_normal();
    if (root.filename().empty())
        root = root.parent_path();
    if (root.empty() || !fs::is_directory(root / "db"))
        return Access::Protected;
    auto marker = root / "fabs-lostcities.world";
    constexpr char signature[] = "fABs LostCities world v1";
    auto status = fs::symlink_status(marker);
    if (!fs::exists(status)) {
        if (status.type() != fs::file_type::not_found)
            return Access::Protected;
        // A temporary opt-in must never promote an existing save.
        if (!newLevel)
            return expand ? Access::NewChunks : Access::Protected;
        std::ofstream output(marker, std::ios::binary);
        output << signature;
        output.close();
        if (!output)
            return Access::Protected;
    } else if (!fs::is_regular_file(status))
        return Access::Protected;
    if (fs::file_size(marker) != sizeof(signature) - 1)
        return Access::Protected;
    std::ifstream input(marker, std::ios::binary);
    std::string saved;
    return std::getline(input, saved) && saved == signature ? Access::City : Access::Protected;
}
} // namespace lost
