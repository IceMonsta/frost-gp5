"""Build the experimental 48 kHz Frost with native NAM in place of the FCM block. Linux/WSL only. Never flashes."""
import argparse
import hashlib
import json
import os
import shutil
import struct
import sys
import zlib
from pathlib import Path

from build_native_nam import (
    HOT_CODE, adapt_hot_code, adapt_kernel, check_hot_code, read_assets, replace_once, shorten_request_wait, write_array,
)
from build_native_nam_baseline import NAM_LOADER_COMMIT, ROOT, git, require, run, stage_reference, tool_output

SOURCE_FOLDERS = ("assets", "effects", "engine", "firmware", "tests", "tools", "web")
# Files this build replaces whole. The other differences are behind FROST_NATIVE_48K.
REPLACED = {
    "dsp/fcm_effect.c": "effects/fcm", "dsp/fcm_transfer.c": "effects/fcm", "dsp/ir_files.h": "firmware/dsp",
    "controller/fcm_client.h": "firmware/controller", "controller/ir_file_client.h": "firmware/controller",
    "controller/nam_audio.h": "firmware/controller", "dsp/nam_link.h": "firmware/dsp",
}
SWAPPED = {"process_frame": ("irl_work", "irl_find"), "a2r_run": ("a2r_run", "cabq_run*"),
           "mix_block": ("irl_spis_start", "irl_spis_done")}
HOT = tuple(name for old in HOT_CODE for name in SWAPPED.get(old, (old,)))
# The names that must end up there: the rest are the other native image's, or go into their callers.
HOT_PRESENT = ("gp5_link_irq", "irl_work", "frost_native_unpack20", "a2r_run", "cabq_run*", "usb_audio_link_block")
DEFINE = "#define FROST_NATIVE_48K 1\n"


def edit(path, *changes):
    text = path.read_text(encoding="utf-8")
    for old, new, *first in changes:
        text = text.replace(old, new, 1) if first and old in text else replace_once(text, old, new)
    path.write_text(text, encoding="utf-8", newline="\n")


def adapt_dsp_kernel(folder):
    """The DSP holds two layers of six taps: let nam_link.h size the kernel's tables for them, rewind its history more
    often (half the memory) and place the working memory."""
    edit(folder / "a2r.h",
         ("typedef struct {", "#ifndef A2R_MAX_K\n#define A2R_MAX_K 15\n#endif\ntypedef struct {", 1),
         ("uint32_t wpk[5 * 15];", "uint32_t wpk[5 * A2R_MAX_K];"))
    edit(folder / "a2r.c",
         ("static int hist_cap(", "#ifndef A2R_REWIND\n#define A2R_REWIND 4\n#endif\nstatic int hist_cap("),
         ("* d->D + 4 * B; }", "* d->D + A2R_REWIND * B; }"),
         ("if (m->nl > A2R_MAX_LAYERS ||", "if (l1 > A2R_MAX_LAYERS ||"),
         ("if (d->K > 15) return -3;", "if (d->K > A2R_MAX_K) return -3;"),
         ("q < 4; q++) if (load[q]", "q < A2R_REWIND; q++) if (load[q]"),
         ("static int32_t g_z[B * C];", "#ifndef A2R_RAM\n#define A2R_RAM\n#endif\nstatic int32_t g_z[B * C] A2R_RAM;"))


def copy_source(work, reference, capture, taps):
    """Frost's sources with this build's files in place, the switch on and the NAM kernel, model and cab added."""
    source = work / "source"
    for name in SOURCE_FOLDERS:
        shutil.copytree(ROOT / name, source / name, ignore=shutil.ignore_patterns("__pycache__"))
    shutil.copyfile(ROOT / "dependencies.lock.json", source / "dependencies.lock.json")
    for name, folder in REPLACED.items():
        shutil.copyfile(ROOT / "firmware/native_frost" / name, source / folder / Path(name).name)
    for folder in ("effects", "engine", "firmware"):
        for path in (source / folder).rglob("*.[ch]"):
            text = path.read_text(encoding="utf-8")
            if "FROST_NATIVE_48K" in text:
                path.write_text(DEFINE + text, encoding="utf-8", newline="\n")

    native = source / "firmware/native_link"
    controller = native / "ctl"
    kernel = work / "kernel"
    kernel.mkdir()
    shutil.copytree(reference / "kernel", kernel / "kernel")
    shutil.copyfile(reference / "split.h", kernel / "split.h")
    (native / "kernel").mkdir(parents=True)
    controller.mkdir()
    adapt_kernel(kernel)
    for name in ("a2r.c", "a2r.h"):
        shutil.copyfile(kernel / "kernel" / name, native / "kernel" / name)
    adapt_dsp_kernel(native / "kernel")
    for name in ("a2r.c", "a2r.h", "a2r_blob.c", "a2r_blob.h"):
        shutil.copyfile(kernel / "kernel" / name, controller / name)
    (controller / "cab").mkdir()
    shutil.copyfile(reference / "cab/cabq.h", controller / "cab/cabq.h")
    shutil.copyfile(ROOT / "firmware/native_nam/pack20.h", native / "pack20.h")
    # The other native image's stored files, reading only: its settings log and writing stay out.
    shutil.copyfile(ROOT / "firmware/native_nam/nds32/storage.h", controller / "nam_storage.h")
    text = (ROOT / "firmware/native_nam/nds32/storage.c").read_text(encoding="utf-8")
    text = text[:text.index("/* Choices: a log over two sectors")]
    text = replace_once(text, '#include "storage.h"\n#include "hal/flash.h"\n#include "kernel/a2r_blob.h"\n',
                        '#include "nam_storage.h"\n')
    (controller / "nam_storage.c").write_text(text, encoding="utf-8", newline="\n")
    write_array(controller / "native_model.h", "uint32_t", "frost_native_model",
                [f"0x{word:08x}u" for (word,) in struct.iter_unpack("<I", capture)])
    write_array(controller / "native_cab.h", "float", "frost_native_cab", [f"{tap.hex()}f" for tap in taps])
    return source


def adapt_controller(stage, platform):
    """48 kHz, 320 MHz, the audio code in RAM and no flash writes. platform: the NAM Loader's, unchanged."""
    controller = stage / "platform/nds32"
    layout = (platform / "platform/nds32/start/app.ld").read_text()
    low = layout[layout.index("    .lowram (NOLOAD)"):layout.index("    .noinit (NOLOAD)")]
    script = controller / "start/app.ld"
    if "LOW (rw)" not in script.read_text():
        edit(script, ("    RAM (rwx)", "    LOW (rw)  : ORIGIN = 0x20000000, LENGTH = 0x3000\n    RAM (rwx)"))
    edit(script, ("    /DISCARD/", low + "    /DISCARD/"))
    edit(controller / "build.sh", (
        "-DGP5_USB_PLAY_AT=166u -DGP5_USB_REC_AT=166u",
        "-DGP5_USB_PLAY_AT=200u -DGP5_USB_REC_AT=0u -DGP5_SAMPLE_RATE=48000u -DGP5_CTL_MHZ=320u"))
    adapt_hot_code(stage, HOT, "firmware.c")

    for name in ("hal/clock.c", "hal/clock.h", "hal/timer.h", "hal/tick.c", "led.c"):
        shutil.copyfile(platform / "platform/nds32" / name, controller / name)
    edit(controller / "gp5_firmware.h",
         ("#define GP5_SAMPLE_RATE 44100u", "#ifndef GP5_SAMPLE_RATE\n#define GP5_SAMPLE_RATE 48000u\n#endif"),
         ("#define GP5_CTL_MHZ 288u", "#ifndef GP5_CTL_MHZ\n#define GP5_CTL_MHZ 320u\n#endif"))
    edit(controller / "main.c", ("#define ITERS_PER_MS 100000u", "#define ITERS_PER_MS (100000u * GP5_CTL_MHZ / 288u)"))
    edit(controller / "usb_midi.c", ('"F144"', '"F148"'))      # Windows keeps the audio format by serial number
    flash = controller / "hal/flash.c"
    text = flash.read_text()
    start = text.index("static int in_store(")
    end = text.index("}\n", start) + 2
    flash.write_text(text[:start] + "/* This build writes nothing to the flash. */\n"
                     "static int in_store(uint32_t addr, unsigned len)\n{\n    (void)addr; (void)len;\n    return 0;\n}\n"
                     + text[end:], newline="\n")
    shorten_request_wait(controller, stage / "firmwares/frost/nds32/media_bluetooth.inc")

    dsp = stage / "platform/dsp"
    edit(dsp / "gp5_dsp.h", ("#define GP5_SAMPLE_RATE 44100u", "#define GP5_SAMPLE_RATE 48000u"))
    edit(dsp / "audio.h", ("REG(0x4000E01Cu) = 0x24F3200Fu;",
                           "REG(0x4000E01Cu) = 0x2029200Fu;    /* 48 kHz, stock's table entry 1 */"))


def second_files(work, capture, cabinet):
    """A capture and a cab unlike the built-in ones, for the host tests' stored files."""
    changed = bytearray(capture)
    struct.pack_into("<f", changed, 40, struct.unpack_from("<f", capture, 40)[0] * 0.5)
    struct.pack_into("<I", changed, 8, zlib.crc32(changed[12:]))
    taps = struct.unpack_from("<512f", cabinet, 16)
    paths = work / "test-capture.a2r", work / "test-cab.cab"
    paths[0].write_bytes(changed)
    paths[1].write_bytes(cabinet[:16] + struct.pack("<512f", *(0.0,) * 5, *(0.7 * tap for tap in taps[:-5])))
    return paths


def host_tests(work, source, stage, files):
    """Both processors' real link code joined by a simulated wire, then the screens with the DSP's admission."""
    tests = source / "tests/native_frost"
    cc = (os.environ.get("CC", "clang"), "-std=gnu11", "-O1", "-w", "-ffp-contract=off")
    checked = (*cc, "-g", "-fsanitize=address,undefined", "-fno-sanitize=alignment,shift,float-cast-overflow")
    include = ("-I", tests / "shim", "-I", tests, "-I", source, "-I", source / "firmware/controller",
               "-I", source / "firmware/native_link", "-I", source / "firmware/native_link/ctl",
               "-I", stage / "platform/nds32")
    env = dict(os.environ, ASAN_OPTIONS="detect_leaks=0")
    objects = []
    for name, prefix in (("dsp", "ds_"), ("controller", "ct_"), ("reference", "rf_"), ("main", None)):
        objects.append(work / f"link-{name}.o")
        run(*checked, *(include if name == "controller" else include[4:]), "-c", tests / f"link_{name}.c", "-o", objects[-1], cwd=work)
        if prefix:
            run("objcopy", "-w", "-G", prefix + "*", objects[-1], cwd=work)      # each side has its own a2r.c
    run(*checked, *objects, "-lm", "-o", work / "link-host", cwd=work)
    run(work / "link-host", *files, cwd=work, env=env)

    shim = work / "screens-shim"
    (shim / "tests").mkdir(parents=True)
    text = (source / "tests/slot_editor_host.c").read_text(encoding="utf-8")
    start = text.index("API unsigned ge_fcm_ws(")
    end = text.index("w->model.gain;}\n", start) + len("w->model.gain;}\n")
    (shim / "tests/slot_editor_host.c").write_text((text[:start] + text[end:]).replace('"../firmware', '"firmware'))
    text = (source / "tools/doc_screens_host.c").read_text(encoding="utf-8")
    (shim / "host.c").write_text(text.replace('#include "../', '#include "'))
    screens = work / "screens"
    screens.mkdir()
    run(*cc, "-I", shim, "-I", source / "tests/stubs", *include, tests / "screens.c", "-lm", "-o", work / "screens-host",
        cwd=work)
    run(work / "screens-host", *files, screens, cwd=work, env=env)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", required=True, type=Path, help="new directory outside Frost")
    parser.add_argument("--toolchains", required=True, type=Path)
    parser.add_argument("--platform", required=True, type=Path, help="regular Frost's OpenGP5 checkout")
    parser.add_argument("--media-platform", required=True, type=Path, help="regular Frost's OpenGP5Media checkout")
    parser.add_argument("--capture", required=True, type=Path, help="built-in model: NAM-Loader A2R1 file")
    parser.add_argument("--cab", required=True, type=Path, help="built-in cab: 512-tap 48 kHz CAB1 file")
    options = parser.parse_args()
    capture, cabinet, taps = read_assets(options)
    work, tools = options.work.resolve(), options.toolchains.resolve()
    reference, platform, _ = stage_reference(work, tools)
    source = copy_source(work, reference, capture, taps)
    stage = work / "stage"
    env = dict(os.environ, PYTHONDONTWRITEBYTECODE="1")
    run(sys.executable, "-B", source / "tools/prepare_gp5.py", "--platform", options.platform.resolve(),
        "--media-platform", options.media_platform.resolve(), "--stage", stage, "--channel", "release",
        "--beta-number", "1", "--audio-input", "adc", "--audio-output", "line-test", "--control-scheduler",
        "--large-code", "--xflash", "--overlays", "--reverb-int16", "--dsp-usage", "--ir-link", cwd=source, env=env)
    frost = stage / "firmwares/frost"
    shutil.copyfile(source / "firmware/dsp/nam_link.h", frost / "dsp/nam_link.h")
    shutil.copytree(source / "firmware/native_frost", frost / "dsp/firmware/native_frost")
    for processor in ("dsp", "nds32"):
        shutil.copytree(source / "firmware/native_link", frost / processor / "firmware/native_link")
    adapt_controller(stage, platform)
    host_tests(work, source, stage, second_files(work, capture, cabinet))

    run("bash", source / "tools/build_gp5.sh", stage, tools, cwd=stage, env=env)
    image = shutil.copyfile(stage / "build/GP5_Frost_line_test.bin", work / "GP-5_Frost_Merged_48k.bin")
    andes = tools / "andes/v3s/nds32le-elf-mculib-v3s/bin"
    elf = stage / "platform/nds32/out/app.elf"
    hot = check_hot_code(tool_output(andes / "nds32le-elf-nm", "--defined-only", elf),
                         tool_output(andes / "nds32le-elf-objdump", "-d", "-j", ".hot", elf), HOT_PRESENT)
    print(f"controller audio code: {hot} bytes, all in RAM")
    record = {"frost_revision": git(ROOT, "rev-parse", "HEAD"),
              "source_dirty": bool(git(ROOT, "status", "--porcelain")),
              "nam_loader_revision": NAM_LOADER_COMMIT,
              "capture_sha256": hashlib.sha256(capture).hexdigest(), "cab_sha256": hashlib.sha256(cabinet).hexdigest(),
              "image": image.name, "bytes": image.stat().st_size, "sha256": hashlib.sha256(image.read_bytes()).hexdigest()}
    (work / "build-input.json").write_text(json.dumps(record, indent=2) + "\n")
    print(f"Frost image: {image}\nSHA-256: {record['sha256']}")


if __name__ == "__main__":
    main()
