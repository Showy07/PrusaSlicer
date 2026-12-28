#include "Slic3r/Biz/PhysicalPrinter/XLTools.hpp"
#include "Slic3r/Domain/Bed.hpp"
#include "Slic3r/Domain/ConfigDefsFDM.hpp"

#include "Slic3r/Biz/ProjectInteractor.hpp"
#include "Slic3r/Biz/Scene/SceneInteractor.hpp"
#include "Slic3r/Biz/Preset/PresetInteractor.hpp"
#include "Slic3r/Domain/Model.hpp"
#include "Slic3r/Domain/ModelInstance.hpp"
#include "Slic3r/Domain/ModelObject.hpp"
#include "Slic3r/Domain/ModelVolume.hpp"
#include "Slic3r/Domain/Project.hpp"
#include "Slic3r/Domain/ConfigContainer.hpp"
#include "Slic3r/Uuid.hpp"

#include <fmt/format.h>
#include <stdexcept>

namespace Slic3r::Biz::XLTools {

Scene inspect(ProjectInteractor& pi, const std::vector<bool>& enabled)
{
    Scene result;
    const auto& scene = pi.scene_interactor();
    const auto bed = scene.bed_selection().last_selected_bed();
    result.signature = {bed.config_container_id, bed.instance_id};
    for (const auto* object : pi.selected_project().model().objects) {
        const auto id = object->id().id;
        result.signature.insert(result.signature.end(), {id,
            static_cast<size_t>(object->object_settings.items.opt("extruder").get<int>())});
        bool on_plate = false;
        for (const auto* instance : object->instances) {
            const auto& where = instance->get_last_bed();
            result.signature.insert(result.signature.end(),
                {instance->id().id, where.config_container_id, where.instance_id});
            on_plate |= where == bed || where == Domain::BedRef{};
        }
        for (const auto* part : object->volumes)
            result.signature.push_back(part->id().id);
        if (!on_plate)
            continue;
        result.plate.push_back(id);
        result.shared |= object->instances.size() > 1;
        if (std::ranges::any_of(scene.object_selection().elements,
                [id](const auto& item) { return item.object_id == id; }))
            result.selection.push_back(id);
    }
    const auto usages = pi.extruder_interactor().find_usages(
        pi.selected_project_id(), pi.selected_config_container_id(), std::vector<bool>(5, false));
    for (const auto& use : usages) {
        if (!enabled.at(use.extruder_id - 1))
            result.missing.push_back(use.extruder_id);
        result.overrides |= !use.painted_volumes.empty() || !use.height_ranges.empty()
            || !use.tool_change_beds.empty() || std::ranges::any_of(use.objects,
                [](const auto& ref) { return ref.has_volume(); });
    }
    return result;
}

void assign(ProjectInteractor& pi, const std::vector<bool>& enabled,
            const Scene& scene, const Assignment& choice)
{
    ExtruderTargets map;
    for (unsigned from : scene.missing)
        map[from] = choice.replacements.at(from - 1);
    // Use the ordinary merge path for any disabled references, including
    // support, part, paint, height range and tool-change assignments.
    auto& presets = pi.preset_interactor();
    if (!map.empty())
        pi.extruder_interactor().merge_extruders(pi.selected_project_id(),
            pi.selected_config_container_id(), map, enabled);
    else if (presets.selected_printer_preset().enabled_extruders != enabled)
        presets.set_enabled_extruders(enabled);
    if (choice.scope == Scope::Keep)
        return;

    const auto& ids = choice.scope == Scope::Selection ? scene.selection : scene.plate;
    auto& objects = pi.scene_interactor();
    const auto old = objects.object_selection();
    const auto bed = objects.bed_selection().last_selected_bed();
    Biz::Scene::ObjectSelection target;
    for (auto id : ids) {
        const auto* object = pi.selected_project().find_object_by_id(id);
        for (const auto* instance : object->instances)
            if (instance->get_last_bed() == bed || instance->get_last_bed() == Domain::BedRef{})
                target.elements.emplace_back(id, instance->id().id);
    }
    if (!target.empty()) {
        // set_item_value writes the current object selection, not just its first element.
        objects.set_object_selection(target);
        const auto* first = pi.selected_project().find_object_by_id(ids.front());
        presets.set_item_value(first->object_settings.items.opt("extruder"),
                               Domain::ConfigValue{static_cast<int>(choice.head)});
        objects.set_object_selection(old);
    }
}

namespace {
bool compatible(const Domain::Preset::SelectedPreset& preset, size_t i)
{
    const auto& hw = preset.hw_config;
    if (hw.model.model != "XLP" || hw.tools.size() != 5 || preset.materials.size() != 5
        || !hw.feeders.empty() || i >= 5 || !preset.is_extruder_enabled(i))
        return false;
    const auto& f = hw.tools[i].features;
    return Domain::Preset::get_feature<bool>(f, "nozzle_high_flow").value_or(false)
        && Domain::Preset::get_feature<double>(f, "nozzle_diameter").value_or(0.) == .4;
}

// Long straight walls leave room to reach the requested rate between turns.
Domain::TriangleMesh tower_mesh(float height)
{
    indexed_triangle_set mesh;
    for (float z : {0.f, height}) {
        mesh.vertices.emplace_back(-80.f, -12.f, z);
        mesh.vertices.emplace_back( 80.f, -12.f, z);
        mesh.vertices.emplace_back( 80.f,  12.f, z);
        mesh.vertices.emplace_back(-80.f,  12.f, z);
    }
    for (int i = 0; i < 4; ++i) {
        const int j = (i + 1) % 4;
        mesh.indices.push_back({i, j, j + 4});
        mesh.indices.push_back({i, j + 4, i + 4});
    }
    mesh.indices.push_back({0, 2, 1});
    mesh.indices.push_back({0, 3, 2});
    mesh.indices.push_back({4, 5, 6});
    mesh.indices.push_back({4, 6, 7});
    return Domain::TriangleMesh(std::move(mesh));
}
} // namespace

void make_tower(ProjectInteractor& pi, unsigned head, Ramp ramp)
{
    using namespace Domain;
    const auto& preset = pi.preset_interactor().selected_printer_preset();
    const size_t slot = head - 1;
    if (!ramp.valid() || !compatible(preset, slot) || !preset.has_tool_print_preset(slot)
        || preset.print.config_box().items.opt("layer_height").get<double>() != .20)
        throw std::runtime_error("Choisissez une tête active de 0,4 HF et un profil de 0,20 mm.");
    const auto& cc = pi.selected_config_container();
    auto metadata = preset.metadata();
    auto config = cc.build_print_config();
    auto& pack = std::get<ConfigPackFDM>(config);
    pack.macro_overrides.clear();
    pack.virtual_extruders.clear();
    metadata.enabled_extruders.assign(5, false);
    metadata.enabled_extruders[slot] = true;
    const auto name = fmt::format("XL+ T{} | {} | {:g} + {:g} mm3-s | {} x 2 mm",
                                  head, preset.materials[slot].short_name(), ramp.start, ramp.step, ramp.count);
    // New identities keep the test settings project-local on save and reopen.
    auto isolate = [](auto& record, const std::string& label) {
        record.id = generate_uuid();
        record.root_id = generate_uuid();
        record.name = label;
        record.features.erase("based_id");
        record.features.erase("based_root_id");
    };
    isolate(metadata.print, test_profile);
    isolate(metadata.tools.at(slot), "XL+ | Test 0.4 HF");
    isolate(metadata.materials.at(slot), "XL+ Test T" + std::to_string(head) + " - "
                                            + std::string(preset.materials[slot].short_name()));
    if (slot < metadata.material_matdb_uuids.size())
        metadata.material_matdb_uuids[slot].clear();

    auto& filament = pack.filament.at(slot);
    filament.items.opt("filament_max_volumetric_speed").set(ramp.rate(ramp.count - 1));
    filament.items.opt("slowdown_below_layer_time").set(1);
    auto& print = pack.print.items;
    auto& tool = pack.tool.at(slot);
    auto set = [&](const std::string& key, const auto& value) {
        print.opt(key).set(value);
        if (tool.overrides.find(key))
            tool.overrides.set(key, value);
    };
    auto classic = print.opt("perimeter_generator").get<EnumWrapper>();
    classic.set(PerimeterGeneratorType::Classic);
    set("perimeter_generator", classic);
    set("first_layer_height", FloatOrPercentage{Ramp::layer});
    set("perimeters", 2);
    set("fill_density", Percentage{0.});
    set("top_solid_layers", 0);
    set("top_solid_min_thickness", 0.);
    set("bottom_solid_layers", 3);
    set("bottom_solid_min_thickness", .6);
    set("spiral_vase", false);
    set("wipe_tower", false);
    set("perimeter_extrusion_width", FloatOrPercentage{Ramp::width});
    set("external_perimeter_extrusion_width", FloatOrPercentage{Ramp::width});
    set("perimeter_speed", ramp.speed(0));
    set("external_perimeter_speed", FloatOrPercentage{ramp.speed(0)});
    for (const char* key : {"perimeter_extruder", "infill_extruder", "solid_infill_extruder",
                            "support_material_extruder", "support_material_interface_extruder",
                            "bed_temperature_extruder", "wipe_tower_extruder"})
        if (print.find(key))
            set(key, static_cast<int>(head));

    auto mesh = tower_mesh(static_cast<float>(ramp.height()));
    const auto id = pi.new_project_with_preset(metadata, config);
    if (!id || pi.selected_project_id() != *id)
        throw std::runtime_error("Impossible de créer le projet de calibration.");
    const auto center = pi.selected_config_container().bed().center();
    pi.scene_interactor().new_object_from_mesh(std::move(mesh), *id, [&](ModelObject& object) {
        object.name = name;
        object.volumes.front()->name = name;
        object.instances.front()->set_offset(Vec3d{center.x(), center.y(), 0.});
        object.object_settings.items.opt("extruder").set(static_cast<int>(head));
        for (unsigned i = 0; i < ramp.count; ++i) {
            const double z = Ramp::base + i * Ramp::band;
            auto& overrides = object.layer_config_ranges[{z, z + Ramp::band}].overrides;
            overrides.set("perimeter_speed", ramp.speed(i));
            overrides.set("external_perimeter_speed", FloatOrPercentage{ramp.speed(i)});
        }
    });
    pi.undo_provider().take_snapshot(UndoSnapshotType::AddObject);
}

#ifdef __APPLE__
void calibrate(ProjectInteractor& pi)
{
    try {
        const auto id = pi.selected_project_id();
        const auto group = pi.selected_config_container_id();
        const auto& preset = pi.preset_interactor().selected_printer_preset();
        std::vector<Head> heads;
        std::array<std::string, 5> ids;
        for (unsigned i = 0; i < 5; ++i) {
            if (!compatible(preset, i))
                continue;
            const auto& mat = preset.materials[i];
            ids[i] = mat.id;
            heads.push_back({i + 1, std::string(mat.short_name()), {},
                mat.config_box().items.opt("filament_max_volumetric_speed").get<double>()});
        }
        if (heads.empty())
            return message("Calibration du débit", "Activez une tête de 0,4 mm haut débit sur la XL+ 5T.");
        if (preset.print.name == test_profile) {
            std::string guide = "Hauteur depuis le plateau et débit visé sur les grandes lignes";
            for (const auto* object : pi.selected_project().model().objects) {
                if (!object->name.starts_with("XL+ T"))
                    continue;
                guide += "\n" + object->name + "\n";
                for (const auto& [range, settings] : object->layer_config_ranges) {
                    if (const auto* speed = settings.overrides.find("perimeter_speed"))
                        guide += fmt::format("\n{:g} – {:g} mm     →     {:.4g} mm³/s",
                            range.first, range.second, speed->get<double>() * Ramp::area);
                }
                break;
            }
            guide += "\n\nNotez le dernier palier entièrement réussi. Dans l’onglet du projet d’origine, choisissez la même tête puis « Saisir la mesure… ».";
            return message("Tour de calibration", guide);
        }
        const auto request = choose_calibration(heads);
        if (!request)
            return;
        const size_t slot = request->head - 1;
        const auto& now = pi.preset_interactor().selected_printer_preset();
        if (id != pi.selected_project_id() || group != pi.selected_config_container_id()
            || !compatible(now, slot) || now.materials[slot].id != ids[slot])
            throw std::runtime_error("La sélection a changé. Relancez la calibration.");
        if (request->result) {
            const auto name = pi.preset_interactor().save_xl_flow_copy(slot, *request->result);
            message("Copie de filament créée", name + "\n\nLa copie est sélectionnée sur cette tête. Le profil d’origine reste disponible.");
        } else {
            make_tower(pi, request->head, request->ramp);
        }
    } catch (const std::exception& e) {
        message("Calibration du débit", e.what());
    }
}
#endif

} // namespace Slic3r::Biz::XLTools
