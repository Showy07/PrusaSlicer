#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string>
#include <vector>

namespace Slic3r::Biz {
class ProjectInteractor;
namespace XLTools {

inline constexpr auto test_profile = "XL+ | Test 0.20mm";

struct Head {
    unsigned number{}; // Physical, 1-based, never a row index.
    std::string material, color;
    double limit{};
};

enum class Scope { Keep, Selection, Plate };
struct Assignment {
    Scope scope{Scope::Keep};
    unsigned head{};
    std::array<unsigned, 5> replacements{};
};
struct Scene {
    std::vector<size_t> plate, selection, signature;
    std::vector<unsigned> missing;
    bool shared{}, overrides{};
    bool operator==(const Scene&) const = default;
};

inline bool accepts(const Assignment& choice, const std::vector<Head>& loaded, const Scene& scene)
{
    const auto present = [&](unsigned head) {
        return std::ranges::any_of(loaded, [head](const auto& h) { return h.number == head; });
    };
    if (loaded.empty() || (choice.scope == Scope::Keep ? choice.head != 0 : !present(choice.head)))
        return false;
    if ((choice.scope == Scope::Selection && scene.selection.empty())
        || (choice.scope == Scope::Plate && scene.plate.empty()))
        return false;
    for (unsigned from : scene.missing)
        if (!from || from > 5 || !present(choice.replacements[from - 1]))
            return false;
    return true;
}

struct Ramp {
    // At 0.20 mm, each band has ten full layers above a 1 mm base.
    static constexpr double base = 1., band = 2., width = .50, layer = .20;
    double start{}, step{1.};
    unsigned count{11};
    double rate(unsigned i) const { return start + step * i; }
    double height() const { return base + count * band; }
    static constexpr double area = layer * (width - layer * (1. - 3.141592653589793 / 4.));
    double speed(unsigned i) const { return rate(i) / area; }
    bool valid() const {
        return count >= 2 && count <= 20 && std::isfinite(start) && std::isfinite(step)
            && start >= 1. && step >= .1 && step <= 3. && rate(count - 1) <= 30.;
    }
};
inline std::optional<double> safe_limit(double good, double margin)
{
    if (!std::isfinite(good) || !std::isfinite(margin) || good < 1 || good > 30
        || margin < 5 || margin > 25)
        return {};
    return std::floor(good * (100. - margin) / 10. + 1e-8) / 10.;
}
struct Calibration {
    unsigned head{};
    Ramp ramp;
    std::optional<double> result;
};
#ifdef __APPLE__
std::optional<Assignment> choose_assignment(const std::vector<Head>& heads, const Scene& scene);
std::optional<Calibration> choose_calibration(const std::vector<Head>& heads);
void message(const std::string& title, const std::string& detail);
void calibrate(ProjectInteractor& project);
#endif
void make_tower(ProjectInteractor& project, unsigned head, Ramp ramp);
Scene inspect(ProjectInteractor& project, const std::vector<bool>& enabled);
void assign(ProjectInteractor& project, const std::vector<bool>& enabled,
            const Scene& scene, const Assignment& choice);
} // namespace XLTools
} // namespace Slic3r::Biz
