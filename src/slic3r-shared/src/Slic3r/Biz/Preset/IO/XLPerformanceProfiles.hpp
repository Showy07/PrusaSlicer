#pragma once

#include "../XLPerformance.hpp"
#include "Slic3r/Biz/Preset/IO/PresetLoader.hpp"

namespace Slic3r::Biz::Preset::IO {

// These are two linked presets, just like Prusa's print and per-tool presets.
// Keep them in memory. Neither the installed vendor files nor user files are
// patched, and a vendor update can still supply all non-overridden settings.
inline void add_xl_performance(PresetLoader& loader)
{
    using namespace Domain::Preset;
    const auto available = [&](PresetKind kind, std::string_view parent_id,
                               std::string_view id, std::string_view name) {
        const auto group = loader.presets().find(kind);
        if (group == loader.presets().end())
            return false;
        bool found = false;
        for (const auto& root : group->second) {
            const auto visit = [&](const auto& self, const PresetNode& node) -> bool {
                if (node.id == id || node.short_name() == name)
                    return false;
                if (root.origin == PresetOrigin::System && node.id == parent_id)
                    found = true;
                for (const auto& child : node.variants)
                    if (!self(self, child))
                        return false;
                return true;
            };
            if (!visit(visit, root))
                return false;
        }
        return found;
    };
    // Never shadow a user's preset or create a dangling inheritance reference.
    if (!available(PresetKind::FdmPrint, "H0dEfkCZTTi/g1MmId1o8Q",
                   XLPerformance::print_id, "0.20mm XL+ Performance")
        || !available(PresetKind::FdmToolPrint, "ypRtNe4nRGC3gICJcgRN7Q",
                      XLPerformance::tool_id, "XL+ Performance"))
        return;

    loader.load_from_string(R"yaml(
kind: print
id: e064a6ea-e7bb-4407-b553-f2f6dcea7fa3
variants:
  - name: 0.20mm XL+ Performance
    id: b37c59d4-0e91-46be-99cc-966ffdf0d3bd
    condition: printer.model == "XLP" and printer.tool_count == 5 and not any_tool(not tool.nozzle_high_flow or tool.nozzle_diameter != 0.4)
    unconditional_inherits: [H0dEfkCZTTi/g1MmId1o8Q]
    values:
      default_tool_print: XL+ Performance
      perimeter_acceleration: 4500
      infill_acceleration: 5500
      solid_infill_acceleration: 5000
---
kind: tool_print
id: 98a4fabc-8db0-4435-97e2-763124d51f01
variants:
  - name: XL+ Performance @XL+ 0.4HF
    id: 76dcb147-0098-46ae-aa33-35141dcfd1af
    condition: printer.model == "XLP" and printer.tool_count == 5 and tool.nozzle_high_flow and tool.nozzle_diameter == 0.4 and print.layer_height == 0.20
    unconditional_inherits: [ypRtNe4nRGC3gICJcgRN7Q]
    values:
      perimeter_acceleration: 4500
      infill_acceleration: 5500
      solid_infill_acceleration: 5000
)yaml");
}

} // namespace Slic3r::Biz::Preset::IO
