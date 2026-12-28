#pragma once

// XL Sync reads a single, complete Connect snapshot. Tool numbers are zero-based,
// even if an earlier head is empty. Never infer "empty" from a missing field.
#include "Slic3r/Biz/ConnectPrinter/ConnectPrinter.hpp"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace Slic3r::Biz::PhysicalPrinter::XL {

inline constexpr std::size_t heads = 5;

// This is a read of Connect's tool inventory, never permission to start a
// print or change the printer. Use the live state, which may be newer than
// the connect_state field in the printer list when MQTT updates are active.
inline constexpr bool can_read_filaments(ConnectPrinter::ConnectPrinterState state)
{
    using State = ConnectPrinter::ConnectPrinterState;
    return state == State::Ready || state == State::Idle || state == State::Finished
        || state == State::Printing || state == State::Paused;
}

struct Filament
{
    std::string type;
    std::string uuid;
    std::string rgb;
};

struct Plan
{
    std::array<Filament, heads> slots{};
    std::vector<bool> enabled = std::vector<bool>(heads, false);
};

inline bool is_xl(std::string_view model)
{
    return model == "XL" || model == "XLP" || model == "XL+";
}

inline std::string field(const nlohmann::json& object, const char* key)
{
    const auto it = object.find(key);
    return it != object.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

inline std::string rgb(std::string_view color)
{
    if ((color.size() != 7 && color.size() != 9) || color[0] != '#'
        || color.find_first_not_of("0123456789ABCDEFabcdef", 1) != std::string_view::npos)
        return {};
    return std::string(color.substr(0, 7));
}

inline std::optional<Plan> read_plan(std::string_view body)
{
    using Json = nlohmann::json;
    const auto data = Json::parse(body, nullptr, false);
    if (!data.is_object() || !is_xl(field(data, "model"))
        || !data.contains("tools") || !data.at("tools").is_object()
        || data.at("tools").size() != heads
        || (data.contains("tool_count") && data.at("tool_count") != heads))
        return std::nullopt;

    Plan plan;
    const auto& tools = data.at("tools");
    const Json::json_pointer material_path("/package/material");
    for (std::size_t i = 0; i < heads; ++i) {
        const auto tool = tools.find(std::to_string(i));
        if (tool == tools.end() || !tool->contains("material_package_instance"))
            return std::nullopt;
        const auto kind = field(*tool, "type");
        if (!kind.empty() && kind != "PRINT_HEAD" && kind != "FFF_PRINT_HEAD")
            return std::nullopt;
        const auto& package = tool->at("material_package_instance");
        if (package.is_null())
            continue;
        if (!package.is_object() || !package.contains(material_path))
            return std::nullopt;
        const auto& mat = package.at(material_path);
        auto& slot = plan.slots[i];
        slot.type = field(mat, "type");
        if (slot.type.empty())
            slot.type = field(mat, "abbreviation");
        if (slot.type.empty() || slot.type.size() > 64 || slot.type.find_first_of("\r\n") != std::string::npos)
            return std::nullopt;
        slot.uuid = field(mat, "uuid");
        if (slot.uuid.size() != 36 || slot.uuid.find_first_not_of("0123456789abcdefABCDEF-") != std::string::npos)
            slot.uuid.clear();
        if (mat.contains("primary_color"))
            slot.rgb = rgb(field(mat.at("primary_color"), "color_rgba"));
        plan.enabled[i] = true;
    }
    // PrusaSlicer requires at least one enabled extruder.
    if (std::none_of(plan.enabled.begin(), plan.enabled.end(), [](bool on) { return on; }))
        return std::nullopt;
    return plan;
}

struct Candidate
{
    std::string id;
    std::string type;
    std::string name;
    std::size_t rank{}; // MatDB match rank; zero means no match.
    bool generic{};
    bool calibrated() const { return name.find(" [XL+ T") != std::string::npos; }
};

// Only consider profiles already compatible with this nozzle and print preset.
// Without a database match, keep a matching selection or use an unambiguous
// generic profile. Never choose an arbitrary vendor's or composite filament.
inline const Candidate* choose(const std::vector<Candidate>& candidates,
                               const Filament& filament, std::string_view current,
                               std::size_t head = 0, std::string_view linked_uuid = {})
{
    const Candidate* ranked = nullptr;
    const Candidate* existing = nullptr;
    const Candidate* generic = nullptr;
    for (const auto& c : candidates) {
        if (c.type != filament.type || c.id.empty())
            continue;
        // Never pick a measured Generic copy as an automatic fallback for
        // another head. Preserve a matching calibration on a repeated sync.
        if (c.calibrated()) {
            if (c.id == current && (filament.uuid.empty() || filament.uuid == linked_uuid) &&
                c.name.find(" [XL+ T" + std::to_string(head) + " - ") != std::string::npos)
                return &c;
            continue;
        }
        if (!filament.uuid.empty() && c.rank > 0
            && (!ranked || c.rank > ranked->rank || (c.rank == ranked->rank && c.id == current)))
            ranked = &c;
        if (c.id == current)
            existing = &c;
        if (c.generic && (!generic || c.name.size() < generic->name.size()))
            generic = &c;
    }
    if (ranked)
        return ranked;
    if (existing && filament.uuid.empty())
        return existing;
    return generic ? generic : existing;
}

} // namespace Slic3r::Biz::PhysicalPrinter::XL
