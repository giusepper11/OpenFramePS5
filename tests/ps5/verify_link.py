"""Check the PS5 probe's static entry points and dynamic dependencies."""
import os
import re
import subprocess
import sys
from pathlib import Path


def output(*args):
    return subprocess.check_output(args, text=True)


def require(condition, message):
    if not condition:
        sys.exit(message)


def modules(path):
    dynamic = output("llvm-readelf", "-dW", path)
    names = re.findall(r"\(NEEDED\).*?\[(.*?)\]", dynamic)
    expected = {"libSceAgc.prx", "libSceAgcDriver.prx", "libSceVideoOut.sprx",
                "libSceLibcInternal.sprx", "libSceSystemService.sprx", "libkernel.sprx"}
    if sponza or present:
        expected.update(("libScePad.sprx", "libSceUserService.sprx"))
    if path == elf:
        expected = {name.replace(".sprx", ".prx") for name in expected}
    require(sorted(names) == sorted(expected), f"Unexpected modules in {path}: {names}")
    return dynamic, names


lab_viewer = sys.argv[3:] in (["lab-hangar"], ["lab-sponza"])
require(lab_viewer or len(sys.argv) == 3 or (len(sys.argv) == 4 and sys.argv[3] in ("probe", "sponza", "hangar", "present")),
        "Expected PIE ELF [probe|sponza|hangar|present|lab-hangar|lab-sponza]")
present = lab_viewer or sys.argv[3:] == ["present"]
sponza = sys.argv[-1] in ("sponza", "hangar")
pie, elf = map(Path, sys.argv[1:3])
symbols = output("llvm-nm", "--defined-only", pie)
code = {name: int(addr, 16) for addr, name in
        re.findall(r"^([0-9a-f]+) [tT] (\w+)$", symbols, re.M)}
common = ("_start", "main", "vk_icdGetInstanceProcAddr", "radv_CreateInstance",
          "vk_common_EnumeratePhysicalDevices")
probe = ("probe_ps5_radv", "probe_radv", "radv_CreateComputePipelines",
         "vk_common_CmdDispatch", "drift_run", "drift_render", "of_fsr_radv_open",
         "of_fsr_radv_create", "of_fsr_schedule_frame", "playback_create")
scene = ("sp_load", "sp_create", "sp_draw_inputs", "radv_CreateGraphicsPipelines",
         "sp_effects_run_ex", "fg_record_frame", "temporal_record", "flow_record")
if "of_fg_record" in code:
    scene = scene[:5] + ("of_fg_record", "of_fg_complete", "of_fg_pending_views",
                         "of_embedded_fg_record_frame", "of_embedded_flow_record")
required = ("lab_plan", "gpu_source", "lab_confirm", "lab_check", "producer_start",
            "gpu_render", "radv_CreateComputePipelines", "vk_common_CmdDispatch") if present else (
                scene if sponza else probe)
if lab_viewer:
    required += ("sp_create", "sp_load", "viewer_frame", "radv_CreateGraphicsPipelines")
    if os.environ.get("OF_SURFACE41") == "1":
        require(sys.argv[3] == "lab-sponza", "Live OGM requires Sponza")
        required += ("sp_record_live", "ngp_record")
        require(not {"sp_record_final", "replay_load"}.intersection(code),
                "Unexpected legacy or replay source in live OGM")
    else:
        required += ("sp_record_final",)
    require(not {"sp_effects_run_ex", "fg_record_frame", "of_fg_record"}.intersection(code),
            "Unexpected embedded interpolation backend")
for symbol in common + required:
    require(symbol in code, f"Missing code for {symbol}")

for path in (pie, elf):
    header = output("llvm-readelf", "-hW", path)
    entry = re.search(r"Entry point address:\s+(0x\w+)", header)
    require(entry and int(entry[1], 16) == code["_start"], f"Incorrect entry in {path}")
    require("X86-64" in header and "ELF64" in header, f"Wrong architecture in {path}")
require("fe10" in header and "FreeBSD" in header, "Unexpected target ELF type")
modules(pie)
dynamic, names = modules(elf)
imports = output("llvm-nm", "-D", "-u", pie).splitlines()
require("sceSystemServiceLoadExec" in {line.split()[-1] for line in imports},
        "Missing shell exit request")
for line in imports:
    require(re.fullmatch(r"\s*U (?!vk|radv_|readlink$|mkstemp$)\S+", line),
            f"Unexpected import: {line}")
# The converter keeps one ELF64 symbol per import plus STN_UNDEF.
size = re.search(r"^\s*0x0*6100003f\s+.*\s(0x\w+)$", dynamic, re.M)
require(size and int(size[1], 16) == 24 * (1 + len(imports)), "Import count mismatch")
print(f"_start={code['_start']:#x} imports={len(imports)}")
print(*names, sep="\n")
print(*(line.split()[-1] for line in imports), sep="\n")
