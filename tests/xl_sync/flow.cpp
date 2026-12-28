#include "Slic3r/Biz/PhysicalPrinter/XLTools.hpp"

#include <cassert>
#include <iostream>
#include <limits>

using namespace Slic3r::Biz::XLTools;

int main()
{
    const Ramp ramp{14., 1., 11};
    assert(ramp.valid() && ramp.height() == 23. && ramp.rate(10) == 24.);
    // Independent check of the nominal speeds from a reference slice.
    assert(std::abs(ramp.speed(0) * 60 - 9188.771) < .01);
    assert(std::abs(ramp.speed(10) * 60 - 15752.179) < .01);
    assert((Ramp{1., .1, 20}.valid()));
    assert((Ramp{27., 3., 2}.valid()));
    assert((!Ramp{27.1, 3., 2}.valid()));
    assert((!Ramp{1., .1, 21}.valid()));
    assert((!Ramp{1., .1, 0}.valid()));
    assert((!Ramp{1., 0., 4}.valid()));
    assert((!Ramp{std::numeric_limits<double>::quiet_NaN(), 1., 4}.valid()));
    assert(safe_limit(21., 10.) == 18.9);
    assert(safe_limit(19.8, 10.) == 17.8);
    assert(safe_limit(1., 25.) == .7);
    assert(!safe_limit(0., 10.) && !safe_limit(31., 10.));
    assert(!safe_limit(20., 4.) && !safe_limit(20., 26.));
    assert(!safe_limit(std::numeric_limits<double>::infinity(), 10.));

    for (unsigned mask = 1; mask < 32; ++mask) {
        Scene scene;
        scene.plate = {9, 10};
        scene.selection = {10};
        std::vector<Head> loaded;
        for (unsigned h = 1; h <= 5; ++h) {
            if (mask & (1u << (h - 1)))
                loaded.push_back({h, "PLA", "#ABCDEF", 20.});
            else
                scene.missing.push_back(h);
        }
        Assignment pick;
        assert(accepts(pick, loaded, scene) == scene.missing.empty());
        pick.replacements.fill(loaded.front().number);
        assert(accepts(pick, loaded, scene));
        for (auto scope : {Scope::Selection, Scope::Plate}) {
            pick.scope = scope;
            for (unsigned h = 1; h <= 5; ++h) {
                pick.head = h;
                assert(accepts(pick, loaded, scene) == bool(mask & (1u << (h - 1))));
            }
        }
        pick.head = loaded.back().number;
        scene.plate.clear();
        assert(!accepts(pick, loaded, scene));
        pick.scope = Scope::Selection;
        scene.selection.clear();
        assert(!accepts(pick, loaded, scene));
    }
    assert(!accepts({}, {}, {}));
    std::cout << "XL+ flow, margin and extruder assignments passed\n";
}
