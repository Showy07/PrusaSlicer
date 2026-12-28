#include "Slic3r/Biz/PhysicalPrinter/XLFilamentSync.hpp"

#include "Slic3r/Biz/ConnectPrinter/SelectionRefresh.hpp"

#include <fstream>
#include <iostream>
#include <stdexcept>

namespace XL = Slic3r::Biz::PhysicalPrinter::XL;
using Json = nlohmann::json;

static int checks = 0;
#define CHECK_XL(expr) do { ++checks; if (!(expr)) throw std::runtime_error(#expr); } while (false)

int main(int argc, char** argv)
{
    if (argc != 2)
        return 2;
    Slic3r::Biz::ConnectPrinter::SelectionRefresh refresh;
    int hits = 0;
    CHECK_XL(refresh.ticket() == 0);
    refresh.request([&](bool) { hits += 100; });
    const auto old = refresh.ticket();
    refresh.request([&](bool ok) { hits += ok ? 1 : 10; });
    const auto latest = refresh.ticket();
    refresh.complete(old, true);
    refresh.complete(0, true);
    CHECK_XL(hits == 0);
    refresh.complete(latest, true);
    refresh.complete(latest, true);
    CHECK_XL(hits == 1 && refresh.ticket() == 0);
    refresh.request([&](bool ok) { hits += ok ? 1 : 10; });
    refresh.complete(refresh.ticket(), false);
    CHECK_XL(hits == 11);
    refresh.request([&](bool) { ++hits; });
    const auto logged_out = refresh.ticket();
    refresh.request({});
    refresh.complete(logged_out, true);
    CHECK_XL(hits == 11);

    std::ifstream file(argv[1]);
    Json src;
    file >> src;
    auto read = [](const Json& j) { return XL::read_plan(j.dump()); };
    const auto plan = read(src);
    CHECK_XL(plan.has_value());
    CHECK_XL(plan->enabled == std::vector<bool>({false, true, true, true, true}));
    CHECK_XL(plan->slots[1].type == "PLA" && plan->slots[1].rgb == "#008fbe");
    CHECK_XL(plan->slots[3].type == "PETG" && plan->slots[3].rgb == "#194c55");
    CHECK_XL(plan->slots[1].uuid == "f7bf0baf-0419-51ee-89ec-f6fc6020f7b6");

    using State = Slic3r::Biz::ConnectPrinter::ConnectPrinterState;
    for (const State state : {State::Ready, State::Idle, State::Finished, State::Printing, State::Paused})
        CHECK_XL(XL::can_read_filaments(state));
    for (const State state : {State::Unknown, State::Offline, State::Stopped, State::Attention, State::Busy, State::Error})
        CHECK_XL(!XL::can_read_filaments(state));

    // Reproduce a live job with head 1 empty. Do not copy the job's color
    // overrides or promote a missing tool to an unloaded one.
    for (const char* state : {"PRINTING", "PAUSED"}) {
        auto active = src;
        active["connect_state"] = state;
        active["job"] = {{"filament", "ABS"}, {"color", "#FFFFFF"}};
        const auto snapshot = read(active);
        CHECK_XL(snapshot && snapshot->enabled == plan->enabled);
        CHECK_XL(snapshot->slots[1].type == "PLA" && snapshot->slots[1].rgb == "#008fbe");
        CHECK_XL(snapshot->slots[3].type == "PETG" && snapshot->slots[3].rgb == "#194c55");
        active["tools"].erase("0");
        CHECK_XL(!read(active));
    }

    constexpr auto mpi = "material_package_instance";
    Json data = src;
    data["model"] = "XLP";
    auto& tools = data["tools"];
    auto& mat = tools["1"][mpi]["package"]["material"];
    mat.erase("type");
    mat.erase("uuid");
    mat["abbreviation"] = "ASA";
    mat["primary_color"]["color_rgba"] = "#000000";
    tools["1"]["type"] = "FFF_PRINT_HEAD";
    tools["2"][mpi] = nullptr;
    tools["3"][mpi] = nullptr;
    const auto sparse = read(data);
    CHECK_XL(sparse && sparse->enabled == std::vector<bool>({false, true, false, false, true}));
    CHECK_XL(sparse->slots[1].type == "ASA" && sparse->slots[1].rgb == "#000000");
    CHECK_XL(sparse->slots[1].uuid.empty());
    CHECK_XL(sparse->slots[4].rgb == "#f0d6bf");
    mat["primary_color"]["color_rgba"] = "#abcd👎";
    CHECK_XL(read(data)->slots[1].rgb.empty());
    mat.erase("primary_color");
    CHECK_XL(read(data)->slots[1].rgb.empty());
    mat.erase("abbreviation");
    CHECK_XL(!read(data));
    tools["1"][mpi] = nullptr;
    tools["4"][mpi] = nullptr;
    CHECK_XL(!read(data));
    CHECK_XL(!XL::read_plan("{"));
    data = src; data["tools"].erase("4"); CHECK_XL(!read(data));
    data = src; data["tools"]["2"].erase(mpi); CHECK_XL(!read(data));
    data = src; data["tools"]["3"][mpi] = Json::object(); CHECK_XL(!read(data));
    data = src; data["model"] = "COREONE"; CHECK_XL(!read(data));
    data = src; data["tool_count"] = 2; CHECK_XL(!read(data));
    data = src; data["tools"]["0"]["type"] = "FFF_FEEDER_SLOT"; CHECK_XL(!read(data));
    data = src; data["tools"]["0.1"] = Json::object(); CHECK_XL(!read(data));
    CHECK_XL(XL::rgb("#aB12cdFF") == "#aB12cd");
    CHECK_XL(XL::rgb("#aB12cdXX").empty());
    std::vector<XL::Candidate> choices{
        {"wrong", "PETG", "PETG", 999, false},
        {"custom", "PLA", "My PLA", 0, false},
        {"generic", "PLA", "Generic PLA", 0, true},
        {"known", "PLA", "Prusament PLA", 10, false}
    };
    CHECK_XL(XL::choose(choices, plan->slots[1], "custom")->id == "known");
    CHECK_XL(XL::choose(choices, {"PLA", "", ""}, "custom")->id == "custom");
    CHECK_XL(XL::choose(choices, {"PLA", "", ""}, "wrong")->id == "generic");
    CHECK_XL(!XL::choose(choices, {"ASA", "", ""}, "custom"));
    CHECK_XL(!XL::choose(choices, {"PLA-CF", "", ""}, "custom"));
    choices.push_back({"t3", "PLA", "Generic PLA [XL+ T3 - 18.9 mm3-s]", 999, true});
    CHECK_XL(XL::choose(choices, {"PLA", "", ""}, "t3", 3)->id == "t3");
    CHECK_XL(XL::choose(choices, {"PLA", "", ""}, "t3", 4)->id == "generic");
    CHECK_XL(XL::choose(choices, {"PLA", "uuid", ""}, "t3", 3, "uuid")->id == "t3");
    CHECK_XL(XL::choose(choices, {"PLA", "other", ""}, "t3", 3, "uuid")->id == "known");
    CHECK_XL(XL::choose(choices, {"PLA", "uuid", ""}, "generic", 3, "uuid")->id == "known");
    for (unsigned int mask = 1; mask < 32; ++mask) {
        data = src;
        for (std::size_t i = 0; i < XL::heads; ++i)
            data["tools"][std::to_string(i)][mpi] =
                (mask & (1u << i)) ? src["tools"]["1"][mpi] : Json(nullptr);
        const auto all = read(data);
        CHECK_XL(all.has_value());
        for (std::size_t i = 0; i < XL::heads; ++i)
            CHECK_XL(all->enabled[i] == bool(mask & (1u << i)));
    }
    std::cout << checks << " XL checks passed (31 non-empty masks + empty case)\n";
}
