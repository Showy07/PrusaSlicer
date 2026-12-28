"""Exercise the packaged slicer with an empty, isolated data directory."""
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

XL5 = "Prusa XL+ 5T " + ", ".join(["0.4 HF"] * 5)
STANDARD = "0.20mm"
BALANCED = "0.20mm Balanced ★ @XL+ 0.4HF"
PERFORMANCE = "0.20mm XL+ Performance"
FAST_TOOL = "XL+ Performance @XL+ 0.4HF"
ACCELERATIONS = {
    "perimeter_acceleration": 4500,
    "infill_acceleration": 5500,
    "solid_infill_acceleration": 5000,
}


def check(exe, work):
    data = work / "data"
    data.mkdir()
    home = work / "home"
    home.mkdir()
    env = dict(os.environ, HOME=str(home), CFFIXED_USER_HOME=str(home))

    def run(*args):
        result = subprocess.run([exe, "--datadir", data, *args], cwd=work, env=env,
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
        if result.returncode:
            raise RuntimeError(result.stdout[-3000:])

    def query(printer):
        out = work / "query.json"
        run("--printer-profile", printer, "--query-print-tool-filament-profiles", "-o", out)
        rows = json.loads(out.read_text())["print_profiles"]
        out.unlink()
        profiles = {row["name"]: row for row in rows}
        assert len(profiles) == len(rows)
        return profiles

    def snapshot(name):
        out = work / "selected.json"
        # Deliberately omit --tool-print-profile. The GUI selects the print
        # preset alone and all heads must follow the corresponding family.
        run("--printer-profile", XL5, "--print-profile", name,
            "--material-profile", material, "--save", out)
        selection = json.loads(out.read_text())
        out.unlink()
        assert selection["preset"]["print"]["name"] == name
        return selection

    for other in ("Prusa XL+ 0.4 HF", "Prusa XL+ 2T 0.4 HF, 0.4 HF",
                  "Prusa XL 5T 0.4, 0.4, 0.4, 0.4, 0.4"):
        assert PERFORMANCE not in query(other), other

    profiles = query(XL5)
    assert profiles[STANDARD]["tool_print_profiles"] == [BALANCED] * 5
    assert profiles[PERFORMANCE]["tool_print_profiles"] == [FAST_TOOL] * 5
    assert profiles[STANDARD]["filament_profiles"] == profiles[PERFORMANCE]["filament_profiles"]
    material = next(m for m in profiles[STANDARD]["filament_profiles"] if m.startswith("Generic PLA@"))
    vendor = data / "presets/local/prusa-research-fff/PrusaResearch"
    files = [vendor / ("preset-" + n + "-xlp.yaml") for n in ("print", "tool", "printer")]

    def hashes():
        return [hashlib.sha256(p.read_bytes()).digest() for p in files]

    original = hashes()
    base = snapshot(STANDARD)
    perf = snapshot(PERFORMANCE)
    assert base["preset"]["print"]["id"] != perf["preset"]["print"]["id"]
    for s, tool in [(base, BALANCED), (perf, FAST_TOOL)]:
        assert [p["name"] for p in s["preset"]["tools"]] == [tool] * 5
        assert s["configuration"]["printer_settings"]["default_print"] == STANDARD
    expected = copy.deepcopy(base["configuration"])
    assert expected["print_settings"]["layer_height"] == 0.2
    assert expected["print_settings"]["default_tool_print"] == "0.20mm Balanced ★"
    expected["print_settings"]["default_tool_print"] = "XL+ Performance"
    for key, value in ACCELERATIONS.items():
        expected["print_settings"][key] = value
        expected["toolprint_settings"][key] = [value] * 5
    assert perf["configuration"] == expected, "Unexpected change outside internal accelerations"
    assert snapshot(STANDARD)["configuration"] == base["configuration"]
    assert hashes() == original
    assert not list((data / "presets/user").rglob("*.yaml"))

    # Change only tool five in the throwaway printer definition.
    hw_file = vendor / "vendor.yaml"
    assert hw_file.resolve().is_relative_to(work.resolve())
    hw = hw_file.read_text()
    start = hw.index("id: xl+5t\n")
    needle = "- tool: '0.4HF'\n"
    end = hw.index(needle, start) + len(needle)
    hw_file.write_text(hw[:end] + needle * 3 + "- tool: '0.6HF'\n" + hw[end:])
    assert PERFORMANCE not in query(XL5.rsplit(", ", 1)[0] + ", 0.6 HF")
    hw_file.write_text(hw)

    # Simulate a future Prusa bundle without the reference tool preset.
    # This file is a disposable copy populated by the CLI in the temporary directory.
    assert files[1].resolve().is_relative_to(work.resolve())
    src = files[1].read_text()
    assert "ypRtNe4nRGC3gICJcgRN7Q" in src
    files[1].write_text(src.replace("ypRtNe4nRGC3gICJcgRN7Q", "test-other-tool-id"))
    fallback = query(XL5)
    assert PERFORMANCE not in fallback and STANDARD in fallback


if __name__ == "__main__":
    with tempfile.TemporaryDirectory(prefix="xl-performance-") as tmp:
        check(Path(sys.argv[1]).resolve(), Path(tmp))
    print("XL+ Performance and Prusa 0.20mm are independent on all five tools")
