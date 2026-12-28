#include "Slic3r/Biz/Preset/IO/XLProfileImport.hpp"

#include <iostream>
#include <stdexcept>

namespace Import = Slic3r::Biz::Preset::IO::XLImport;
namespace fs = std::filesystem;
static int checks = 0;
#define REQUIRE_XL(expr) do { ++checks; if (!(expr)) throw std::runtime_error(#expr); } while (false)

// A small fixture decoder keeps these filesystem tests independent of the GUI.
// The application uses PresetLoader::load_from_string, including its type checks.
static std::optional<Import::Identity> parse(std::string_view yaml)
{
    if (!yaml.starts_with("kind: filament\nid: "))
        return {};
    const auto id = yaml.find("id: ") + 4;
    const auto end = yaml.find('\n', id);
    const auto name = yaml.find("name: ");
    if (name == yaml.npos || end == yaml.npos)
        return {};
    return Import::Identity{std::string(yaml.substr(id, end-id)), {std::string(yaml.substr(name+6))}};
}

static void put(const fs::path& path, const std::string& data)
{
    fs::create_directories(path.parent_path());
    std::ofstream out(path);
    out << data;
    if (!out)
        throw std::runtime_error("Could not write fixture");
}

int main(int argc, char** argv)
{
    if (argc != 2 || !fs::create_directory(argv[1]))
        return 2;
    const fs::path root(argv[1]);
    const auto official = root / Slic3r::XLPaths::official_beta;
    const auto fork = root / Slic3r::XLPaths::app;
    const auto relative = fs::path("presets/user/fff/Vendor");
    const auto src = official / relative;
    const auto dst = fork / relative;
    const auto name = "filament-Échantillon PLA+.yaml";
    const std::string pla = "kind: filament\nid: 111\nname: Échantillon PLA+";
    const std::string petg = "kind: filament\nid: 222\nname: PETG";

    REQUIRE_XL(Import::scan(root, parse).files.empty());
    REQUIRE_XL(!fs::exists(official) && !fs::exists(fork));
    put(src / name, pla);
    put(src / "printer-XL.yaml", "kind: printer");
    put(src / "filament-wrong.yaml", "kind: printer");
    put(src / "filament-blank.yaml", "");
    put(src / "filament-ignored.yml", pla);
    put(official / "presets/local/fff/Vendor" / name, pla);
    put(official / "physical_printer" / name, pla);
    fs::create_symlink(src / name, src / "filament-link.yaml");
    fs::create_directory_symlink(src, src.parent_path() / "Linked");
    auto preview = Import::scan(root, parse);
    REQUIRE_XL(preview.files.size() == 1 && preview.invalid == 3);
    REQUIRE_XL(!fs::exists(fork)); // declining the prompt writes nothing

    put(src / name, petg);
    REQUIRE_XL(Import::apply(root, preview, parse) == 0);
    put(src / name, pla);
    put(src / "filament-second.yaml", petg);
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, official));
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, src / "new"));
    REQUIRE_XL(Slic3r::XLPaths::independent(root, fork));
    REQUIRE_XL(Import::apply(root, preview, parse) == 1);
    REQUIRE_XL(Slic3r::XLPaths::independent(root, fork));
    REQUIRE_XL(!fs::exists(dst / "filament-second.yaml"));
    REQUIRE_XL(!fs::exists(dst / "printer-XL.yaml"));
    REQUIRE_XL(!fs::exists(fork / "physical_printer"));
    REQUIRE_XL(Import::read_profile(dst / name) == pla);
    REQUIRE_XL(!fs::equivalent(src / name, dst / name));
    REQUIRE_XL(Import::apply(root, preview, parse) == 0);
    put(dst / name, "kind: filament\nid: 333\nname: My edits");
    REQUIRE_XL(Import::read_profile(src / name) == pla);
    REQUIRE_XL(Import::apply(root, preview, parse) == 0);
    REQUIRE_XL(Import::read_profile(dst / name)->ends_with("My edits"));
    put(dst / "filament-other.yaml", "kind: filament\nid: 222\nname: Renamed");
    REQUIRE_XL(Import::scan(root, parse).conflicts == 2);
    put(dst / "filament-other.yaml", "kind: filament\nid: 444\nname: PETG");
    REQUIRE_XL(Import::scan(root, parse).conflicts == 2);

    fs::remove_all(fork);
    REQUIRE_XL(Import::read_profile(src / name) == pla);
    REQUIRE_XL(Import::read_profile(src / "filament-second.yaml") == petg);
    preview = Import::scan(root, parse);
    fs::create_directory_symlink(official, fork);
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, fork));
    bool refused = false;
    try { Import::apply(root, preview, parse); }
    catch (const fs::filesystem_error&) { refused = true; }
    REQUIRE_XL(refused);
    fs::remove(fork);
    fs::create_directories(dst.parent_path());
    fs::create_directory_symlink(src, dst);
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, fork));
    refused = false;
    try { Import::apply(root, preview, parse); }
    catch (const fs::filesystem_error&) { refused = true; }
    REQUIRE_XL(refused);
    fs::remove(dst);
    fs::create_directories(dst);
    fs::create_hard_link(src / name, dst / name);
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, fork));
    fs::remove(dst / name);
    fs::create_symlink(src / name, dst / name);
    REQUIRE_XL(!Slic3r::XLPaths::independent(root, fork));
    REQUIRE_XL(Import::apply(root, preview, parse) == 1);
    REQUIRE_XL(fs::is_symlink(dst / name));
    REQUIRE_XL(Import::read_profile(src / name) == pla);
    REQUIRE_XL(Import::read_profile(dst / "filament-second.yaml") == petg);
    std::cout << checks << " profile import and isolation checks passed\n";
}
