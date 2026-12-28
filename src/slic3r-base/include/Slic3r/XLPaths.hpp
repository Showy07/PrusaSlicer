#pragma once

#include <filesystem>

// Keep the display name and the fork's data directory independent of the
// upstream serialization ID, translation catalogue and prerelease suffix.
namespace Slic3r::XLPaths {
inline constexpr char app[] = "Prusa Slicer XL+";
inline constexpr char official_beta[] = "PrusaSlicer3-dev";

// Never start the fork with the beta directory as its data directory, even
// via --datadir. Check the user preset tree before normal saves can touch it.
inline bool independent(const std::filesystem::path& support, const std::filesystem::path& data)
{
    namespace fs = std::filesystem;
    try {
        if (data.empty() || fs::is_symlink(fs::symlink_status(data)))
            return false;
        const auto source = support / official_beta;
        if (fs::exists(source)) {
            auto current = fs::weakly_canonical(fs::absolute(data));
            for (;;) {
                if (fs::exists(current) && fs::equivalent(current, source))
                    return false;
                if (current == current.root_path())
                    break;
                current = current.parent_path();
            }
        }
        const auto presets = data / "presets";
        const auto user = presets / "user";
        if (fs::is_symlink(fs::symlink_status(presets)) || fs::is_symlink(fs::symlink_status(user)))
            return false;
        if (fs::exists(user)) {
            for (const auto& entry : fs::recursive_directory_iterator(user)) {
                if (entry.is_symlink() || (entry.is_regular_file() && fs::hard_link_count(entry.path()) > 1))
                    return false;
            }
        }
        return true;
    } catch (const fs::filesystem_error&) {
        return false;
    }
}
} // namespace Slic3r::XLPaths
