#pragma once

#include "Slic3r/XLPaths.hpp"

#include <algorithm>
#include <cerrno>
#include <filesystem>
#include <fstream>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace Slic3r::Biz::Preset::IO::XLImport {

namespace fs = std::filesystem;

struct Identity {
    std::string id;
    std::set<std::string> names;
};

struct File {
    fs::path relative;
    std::string bytes;
    bool operator==(const File&) const = default;
};

struct Preview {
    std::vector<File> files;
    size_t conflicts{};
    size_t invalid{};
};

using Parser = std::optional<Identity> (*)(std::string_view);

inline bool filament(const fs::path& path)
{
    const auto name = path.filename().string();
    return name.starts_with("filament-") && name.ends_with(".yaml")
        && name.size() > 14 && name.find_first_of("\r\n") == std::string::npos;
}

// Check every directory, including presets and user. A linked directory must
// never turn a read from the beta or a write to the fork into a different path.
inline bool directory(const fs::path& path)
{
    const auto status = fs::symlink_status(path);
    if (!fs::exists(status))
        return false;
    if (!fs::is_directory(status))
        throw fs::filesystem_error("Expected a real directory", path,
                                   std::make_error_code(std::errc::not_a_directory));
    return true;
}

inline bool user_tree(const fs::path& app)
{
    return directory(app) && directory(app / "presets") && directory(app / "presets" / "user");
}

inline std::optional<std::string> read_profile(const fs::path& path)
{
    if (!fs::is_regular_file(fs::symlink_status(path)))
        return {};
    const auto size = fs::file_size(path);
    if (size == 0 || size > 4 * 1024 * 1024)
        return {};
    std::ifstream input(path, std::ios::binary);
    std::string bytes(size, '\0');
    if (!input.read(bytes.data(), static_cast<std::streamsize>(size)) || input.peek() != EOF
        || bytes.find('\0') != std::string::npos)
        return {};
    return bytes;
}

struct Index {
    std::set<std::string> ids;
    std::set<std::string> names;

    bool add(const Identity& profile)
    {
        if (ids.contains(profile.id) || std::any_of(profile.names.begin(), profile.names.end(),
                [this](const auto& name) { return names.contains(name); }))
            return false;
        ids.insert(profile.id);
        names.insert(profile.names.begin(), profile.names.end());
        return true;
    }
};

// Read only presets/user/<repository>/<vendor>/filament-*.yaml. In particular,
// no printer, account, API key store, project, script or application setting.
inline Preview scan(const fs::path& support, Parser parse)
{
    Preview result;
    const auto source = support / XLPaths::official_beta;
    const auto target = support / XLPaths::app;
    if (!user_tree(source))
        return result;
    const bool target_exists = user_tree(target);
    for (const auto& repo : fs::directory_iterator(source / "presets" / "user")) {
        if (!fs::is_directory(repo.symlink_status()))
            continue;
        for (const auto& vendor : fs::directory_iterator(repo.path())) {
            if (!fs::is_directory(vendor.symlink_status()))
                continue;
            const auto group = repo.path().filename() / vendor.path().filename();
            const auto dst = target / "presets" / "user" / group;
            Index known;
            if (target_exists && directory(dst.parent_path()) && directory(dst)) {
                for (const auto& entry : fs::directory_iterator(dst)) {
                    if (!filament(entry.path()))
                        continue;
                    if (const auto bytes = read_profile(entry.path()))
                        if (auto info = parse(*bytes))
                            known.add(*info);
                }
            }
            std::vector<fs::path> paths;
            for (const auto& entry : fs::directory_iterator(vendor.path()))
                if (filament(entry.path()))
                    paths.push_back(entry.path());
            std::sort(paths.begin(), paths.end());
            for (const auto& file : paths) {
                auto bytes = read_profile(file);
                auto info = bytes ? parse(*bytes) : std::nullopt;
                if (!info || info->id.empty() || info->names.empty()) {
                    ++result.invalid;
                } else if (fs::exists(fs::symlink_status(dst / file.filename())) || !known.add(*info)) {
                    ++result.conflicts;
                } else {
                    result.files.push_back({group / file.filename(), std::move(*bytes)});
                }
            }
        }
    }
    return result;
}

namespace Detail {
class Directory {
public:
    explicit Directory(const fs::path& path) : fd(::open(path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC)) {}
    Directory(const Directory&) = delete;
    Directory& operator=(const Directory&) = delete;
    ~Directory() { if (fd >= 0) ::close(fd); }

    bool enter(const fs::path& name)
    {
        if (fd < 0 || name.empty() || name == "." || name == ".." || name.has_parent_path())
            return false;
        if (::mkdirat(fd, name.c_str(), 0700) != 0 && errno != EEXIST)
            return false;
        const int next = ::openat(fd, name.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
        if (next < 0)
            return false;
        ::close(fd);
        fd = next;
        return true;
    }

    int fd;
};

// Only create fresh files. Never truncate even when another instance saves a
// profile between the second scan and this call. No link to the original.
inline bool copy_new(const fs::path& support, const File& file)
{
    Directory dir(support);
    if (!dir.enter(XLPaths::app) || !dir.enter("presets") || !dir.enter("user"))
        return false;
    for (const auto& part : file.relative.parent_path())
        if (!dir.enter(part))
            return false;
    const auto filename = file.relative.filename();
    const int fd = ::openat(dir.fd, filename.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC | O_NOFOLLOW, 0600);
    if (fd < 0)
        return false;
    std::string_view pending(file.bytes);
    while (!pending.empty()) {
        const auto written = ::write(fd, pending.data(), pending.size());
        if (written < 0 && errno == EINTR)
            continue;
        if (written <= 0)
            break;
        pending.remove_prefix(static_cast<size_t>(written));
    }
    if (::close(fd) == 0 && pending.empty())
        return true;
    ::unlinkat(dir.fd, filename.c_str(), 0);
    return false;
}
} // namespace Detail

// Copy only files the user actually previewed, still identical at confirmation.
inline size_t apply(const fs::path& support, const Preview& preview, Parser parse)
{
    const auto current = scan(support, parse);
    size_t copied = 0;
    for (const auto& file : current.files)
        if (std::find(preview.files.begin(), preview.files.end(), file) != preview.files.end()
            && Detail::copy_new(support, file))
            ++copied;
    return copied;
}

} // namespace Slic3r::Biz::Preset::IO::XLImport
