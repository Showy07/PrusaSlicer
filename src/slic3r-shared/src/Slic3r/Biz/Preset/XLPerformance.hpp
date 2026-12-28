#pragma once

#include "Slic3r/Domain/Preset/PresetTree.hpp"

namespace Slic3r::Biz::Preset::XLPerformance {

// Stable IDs let 3MF projects, last selection and "Save as" distinguish both
// families even though they have the same layer height.
inline constexpr std::string_view print_id = "b37c59d4-0e91-46be-99cc-966ffdf0d3bd";
inline constexpr std::string_view tool_id  = "76dcb147-0098-46ae-aa33-35141dcfd1af";

inline bool belongs_to(const auto& preset, std::string_view id)
{
    if (preset.origin == Domain::Preset::PresetOrigin::System)
        return preset.id == id;
    const auto parent = preset.features.find("based_id");
    if (parent == preset.features.end())
        return false;
    const auto* base = std::get_if<std::string>(&parent->second);
    return base && *base == id;
}

} // namespace Slic3r::Biz::Preset::XLPerformance
