"""Build the experimental Frost 48 kHz native NAM + cab + effects image. Linux/WSL only."""
import argparse
import hashlib
import json
import math
import os
import re
import shutil
import struct
import sys
import zlib
from pathlib import Path

from build_native_nam_baseline import (
    NAM_LOADER_COMMIT, ROOT, git, require, run, stage_reference, tool_output,
)
from native_nam_files import header as file_header
from version import build_version

# Stock effect headers the native effects build on.
EFFECT_HEADERS = ("effects/common/frost_dsp.h", "effects/reverb/reverb.h", "effects/reverb/voicing.h")
APP_BASE = 0x10000


def storage_range():
    """The only controller flash this image may write (firmware/native_nam/nds32/storage.h)."""
    text = (ROOT / "firmware/native_nam/nds32/storage.h").read_text()
    base, end = (int(re.search(rf"#define FROST_STORE_{name} (0x[0-9A-F]+)u", text)[1], 16) for name in ("BASE", "END"))
    require(0x40000 <= base < end <= 0x13F000 and not (base | end) & 0xFFF, "Storage would reach firmware or presets.")
    return base, end


def replace_once(text, old, new):
    require(text.count(old) == 1, f"Unexpected pinned platform source: {old}")
    return text.replace(old, new)


def adapt_panel_and_storage(platform):
    controller = platform / "platform/nds32"
    main = controller / "main.c"
    source = main.read_text()
    source = replace_once(source, "0x36, 1, 0xA0,", "0x36, 1, 0xA8,")
    source = replace_once(source, "/* 0x36 = 0xA0: rotation; colour order bit clear (0xA8 swapped red and blue) */",
                          "/* Frost RGB565 panel configuration */")
    source = replace_once(source, "((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3)",
                          "((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)")
    # The upstream storage claim can erase a previous owner's area, and its settings store lies between Frost's files
    # and Valeton's presets. This profile keeps its own files elsewhere and never touches either.
    source = replace_once(source,
        "    gp5_storage_claim();                             /* gp5_files.c: storage belongs to this firmware (0.5) */\n",
        "")
    tidy = source.index("        gp5_store_tidy();")
    diagnose = source.index("        {   static uint32_t wait_logged;", tidy)
    source = replace_once(source, source[tidy:diagnose], "")
    main.write_text(source)

    base, end = storage_range()
    flash = controller / "hal/flash.c"
    source = replace_once(flash.read_text(),
        "#define WRITABLE      GP5_FLASH_AREA                  /* files A, store, files B: 0x13F000 .. 0x16FFFF */\n"
        "#define WRITABLE_SIZE GP5_FLASH_AREA_SIZE\n",
        f"#define WRITABLE      0x{base:06X}u\n#define WRITABLE_SIZE 0x{end - base:X}u\n")
    # An erase or program holds the audio link's interrupt for up to 142 us when it starts just before one. The handler
    # uses 88% of a block, so it then missed frames for up to 30 ms. Started right after the handler, the first slice
    # fits before the next interrupt, and the driver itself gives way from there on.
    source = replace_once(source, "int gp5_flash_erase_begin(uint32_t addr, uint32_t budget_us)\n",
        "extern volatile uint32_t gp5_link_blocks;\n"
        "static void after_link(void)                             /* until the link's handler has just run; at most 3 ms */\n"
        "{\n"
        "    uint32_t block = gp5_link_blocks, t = now(), n = 0;\n"
        "    while (gp5_link_blocks == block && now() - t < US(3000) && ++n < US(3000)) {}\n"
        "}\n"
        "int gp5_flash_erase_begin(uint32_t addr, uint32_t budget_us)\n")
    source = replace_once(source, "    if (flash_op_ptr(OP_ERASE,", "    after_link();\n    if (flash_op_ptr(OP_ERASE,")
    source = replace_once(source, "        flash_op_ptr(OP_PROGRAM,", "        after_link();\n        flash_op_ptr(OP_PROGRAM,")
    flash.write_text(source)

    font = controller / "text.c"
    source = replace_once(font.read_text(), "((b >> 3) << 11) | ((g >> 2) << 5) | (r >> 3)",
                          "((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)")
    source = replace_once(source, "*b = (p >> 11) & 31u; *g = (p >> 5) & 63u; *r = p & 31u;",
                          "*r = (p >> 11) & 31u; *g = (p >> 5) & 63u; *b = p & 31u;")
    source = replace_once(source, "The panel takes blue-green-red 5-6-5", "The Frost panel uses red-green-blue 5-6-5")
    font.write_text(source)


def adapt_kernel(profile):
    # Two NAM layers on the DSP and 21 on the controller: both peaked below 90% on the pedal with all stages on.
    split = profile / "split.h"
    split.write_text(replace_once(split.read_text(), "#define A2_SPLIT   5  ", "#define A2_SPLIT   2  "))
    # Four bits at a time: the DSP checks a new capture inside one audio block.
    blob = profile / "kernel/a2r_blob.c"
    source = replace_once(blob.read_text(),
        "        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));\n",
        "        c = (c >> 4) ^ table[c & 15u];\n        c = (c >> 4) ^ table[c & 15u];\n")
    table = []
    for value in range(16):
        for _ in range(4):
            value = value >> 1 ^ (0xEDB88320 if value & 1 else 0)
        table.append(f"0x{value:08x}u")
    source = replace_once(source, "    uint32_t c = 0xFFFFFFFFu;\n",
        "    static const uint32_t table[16] = {\n        " + ", ".join(table[:8]) + ",\n        " +
        ", ".join(table[8:]) + ",\n    };\n    uint32_t c = 0xFFFFFFFFu;\n")
    blob.write_text(source)


def write_array(path, ctype, name, values):
    lines = [", ".join(values[start:start + 8]) + "," for start in range(0, len(values), 8)]
    path.write_text(f"static const {ctype} {name}[] = {{\n    " + "\n    ".join(lines) + "\n};\n")


def read_assets(options):
    capture = options.capture.read_bytes()
    require(68 <= len(capture) <= 4608 and len(capture) % 4 == 0,
            "Expected a word-aligned NAM-Loader A2R capture of at most 4608 bytes.")
    magic, length, crc = struct.unpack_from("<4sII", capture)
    require(magic == b"A2R1" and length == len(capture) and capture[12] == 23
            and crc == zlib.crc32(capture[12:]), "Bad A2R1 header or checksum.")
    require(all(math.isfinite(x) for x in struct.unpack_from("<ff", capture, 36)),
            "Non-finite native capture output parameters.")
    cabinet = options.cab.read_bytes()
    require(len(cabinet) == 16 + 512 * 4 and struct.unpack_from("<4sIII", cabinet) == (b"CAB1", 512, 48000, 0),
            "Expected a 512-tap CAB1 file at 48 kHz.")
    taps = struct.unpack_from("<512f", cabinet, 16)
    require(all(math.isfinite(x) for x in taps) and 0 < sum(map(abs, taps)) <= 32,
            "Cabinet coefficients are silent, non-finite or outside profile headroom.")
    return capture, cabinet, taps


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--work", required=True, type=Path, help="new directory outside Frost")
    parser.add_argument("--toolchains", required=True, type=Path)
    parser.add_argument("--capture", required=True, type=Path, help="NAM-Loader A2R1 file")
    parser.add_argument("--cab", required=True, type=Path, help="512-tap 48 kHz CAB1 file")
    options = parser.parse_args()
    capture, cabinet, taps = read_assets(options)
    work = options.work.resolve()
    tools = options.toolchains.resolve()
    reference, platform, platform_commit = stage_reference(work, tools)
    adapt_panel_and_storage(platform)

    profile = work / "frost-native"
    shutil.copytree(ROOT / "firmware/native_nam", profile)
    for name in ("kernel", "cab"):
        shutil.copytree(reference / name, profile / name)
    shutil.copyfile(reference / "split.h", profile / "split.h")
    adapt_kernel(profile)
    for name in ("display_color.h", "boot_logo.h"):
        shutil.copyfile(ROOT / "firmware/controller" / name, profile / "nds32" / name)
    for name in EFFECT_HEADERS:
        (profile / name).parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, profile / name)
    shutil.copyfile(reference / "LICENSE", work / "NAM-Loader-LICENSE")
    write_array(profile / "native_model.h", "uint32_t", "frost_native_model",
                [f"0x{word:08x}u" for (word,) in struct.iter_unpack("<I", capture)])
    write_array(profile / "native_cab.h", "float", "frost_native_cab", [f"{tap.hex()}f" for tap in taps])

    manifest = {
        "id": "frost-native",
        "name": "Frost Native NAM 48 kHz",
        "version": build_version(),
        "description": "Experimental GP-5 analog route with native A2-Lite, a 512-tap cabinet and six effects at 48 kHz.",
        "platform": "1.2",
        "audio": {"sample_rate": 48000, "link_words": 208, "link_early": True, "commands_in_ram": True},
        "usb_audio": False,
        "control": {"mhz": 320},
    }
    (profile / "firmware.json").write_text(json.dumps(manifest, indent=2) + "\n")

    env = os.environ.copy()
    env["GP5_KEEP_ELF"] = str(work / "dsp.elf")
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    platform_nds = platform / "platform/nds32"
    host = work / "native-profile-host"
    host_source = ROOT / "tests/native_nam_profile_host.c"
    dsp_host = work / "native-dsp-host.o"
    cc = (os.environ.get("CC", "cc"), "-std=gnu11", "-O2", "-ffp-contract=off",
        "-DGP5_SAMPLE_RATE=48000u", "-DGP5_LINK_WORDS=208u", "-I", profile, "-I", platform_nds,
    )
    run(*cc, "-DFROST_TEST_DSP", "-c", host_source, "-o", dsp_host, cwd=work)
    run(*cc, host_source, dsp_host, profile / "nds32/native_audio.c", "-DFROST_FLASH_AT=frost_test_flash_at",
        "-include", ROOT / "tests/native_nam_flash_host.h", profile / "nds32/storage.c", "-lm", "-o", host, cwd=work)
    # The storage test runs the address check of the flash driver that is really built in.
    driver = (platform_nds / "hal/flash.c").read_text()
    start = driver.index("#define WRITABLE ")
    (profile / "flash_range.h").write_text(driver[start:driver.index("static void forget_cached", start)])
    storage_host = work / "native-storage-host"
    run(*cc, "-DFROST_FLASH_AT=frost_test_flash_at", "-include", ROOT / "tests/native_nam_flash_host.h",
        ROOT / "tests/native_nam_storage_host.c", profile / "nds32/storage.c", profile / "kernel/a2r_blob.c",
        "-o", storage_host, cwd=work)
    effects_host = work / "native-post-effects-host"
    run(*cc[:4], "-I", ROOT, ROOT / "tests/native_nam_post_effects_host.c", "-lm", "-o", effects_host, cwd=work)
    inserts_host = work / "native-insert-effects-host"
    run(*cc[:4], "-I", ROOT, ROOT / "tests/native_nam_insert_effects_host.c", "-lm", "-o", inserts_host, cwd=work)
    settings_host = work / "native-settings-host"
    run(*cc[:4], "-I", ROOT, ROOT / "tests/native_nam_settings_host.c", "-lm", "-o", settings_host, cwd=work)
    controls_host = work / "native-controls-host"
    run(*cc, "-DFROST_FLASH_AT=frost_test_flash_at", "-include", ROOT / "tests/native_nam_flash_host.h",
        ROOT / "tests/native_nam_controls_host.c", profile / "nds32/firmware.c", profile / "nds32/settings.c",
        profile / "nds32/storage.c",
        profile / "kernel/a2r_blob.c", platform_nds / "text.c", "-o", controls_host, cwd=work)
    dump = work / "file-storage.bin"
    flash_image = bytearray(b"\xff" * 0x200000)
    for address, kind, slot, name, data in ((0x0D6000, "nam", 30, "Last capture", capture),
                                            (0x0FF000, "cab", 20, "Last cab", cabinet)):
        content = file_header(kind, slot, 7, name, data) + data
        flash_image[address:address + len(content)] = content
    dump.write_bytes(flash_image)
    renders = work / "renders"
    renders.mkdir()
    host_result = "\n\n".join((tool_output(host, renders), tool_output(effects_host),
                               tool_output(inserts_host), tool_output(settings_host),
                               tool_output(storage_host, dump), tool_output(controls_host, renders)))
    print(host_result, flush=True)
    (work / "host-verification.txt").write_text(host_result + "\n")

    image = work / "GP-5_Frost_Native_NAM_48k.bin"
    run("bash", "platform/build_firmware.sh", profile, image, cwd=platform, env=env)
    run(sys.executable, "-B", "tools/gp5tool.py", "check", image, cwd=platform)
    info = tool_output(sys.executable, "-B", platform / "tools/gp5tool.py", "info", image)
    require("Frost Native NAM 48 kHz" in info and "48000 Hz" in info, "Wrong embedded firmware identity.")
    (work / "image-inspection.txt").write_text(info + "\n")

    controller = shutil.copyfile(platform_nds / "out/app.elf", work / "controller.elf")
    shutil.copyfile(platform_nds / "out/app.map", work / "controller.map")
    for elf, prefix, bin_dir, expected in (
        (work / "dsp.elf", "arm-none-eabi", tools / "arm/bin",
         {"a2r_run", "capture", "first", "frost_effects_front", "frost_effects_back", "frost_gate_block",
          "frost_drive_block", "frost_eq_block", "frost_chorus_block", "frost_post_delay_block",
          "frost_post_reverb_block"}),
        (controller, "nds32le-elf", tools / "andes/v3s/nds32le-elf-mculib-v3s/bin",
         {"a2r_run", "frost_native_start", "process_frame", "fw_draw", "cab", "frost_store_scan", "gp5_flash_program"}),
    ):
        symbols = tool_output(bin_dir / f"{prefix}-nm", "--defined-only", elf)
        names = {line.split()[-1] for line in symbols.splitlines() if line.strip()}
        require(expected <= names, f"{elf.name} missing native symbols: {sorted(expected - names)}")
        require(not names & {"gp5_storage_claim", "gp5_store_tidy", "gp5_store_save"},
                f"{elf.name} can write outside its own storage.")
        elf.with_suffix(".symbols.txt").write_text(symbols + "\n")
        sections = tool_output(bin_dir / f"{prefix}-objdump", "-h", elf)
        elf.with_suffix(".sections.txt").write_text(sections + "\n")

    app = (platform_nds / "out/app.bin").stat().st_size
    require(APP_BASE + app <= storage_range()[0], f"The controller image ({app} bytes) reaches the file storage.")

    tracked_inputs = sorted(path for path in (ROOT / "firmware/native_nam").rglob("*") if path.is_file())
    tracked_inputs.extend(ROOT / path for path in (
        "firmware/controller/boot_logo.h", "firmware/controller/display_color.h",
        "firmware/version.h", "tests/native_nam_profile_host.c", "tests/native_nam_post_effects_host.c",
        "tests/native_nam_insert_effects_host.c", "tests/native_nam_storage_host.c",
        "tests/native_nam_settings_host.c", "tests/native_nam_controls_host.c", "tests/native_nam_flash_host.h", "tools/build_native_nam.py",
        "tools/native_nam_files.py", "tools/build_native_nam_baseline.py",
        *EFFECT_HEADERS,
    ))
    metadata = {
        "frost_revision": git(ROOT, "rev-parse", "HEAD"),
        "nam_loader_revision": NAM_LOADER_COMMIT,
        "platform_revision": platform_commit,
        "manifest": manifest,
        "inputs": {str(path.relative_to(ROOT)): hashlib.sha256(path.read_bytes()).hexdigest()
                   for path in tracked_inputs},
        "capture_sha256": hashlib.sha256(capture).hexdigest(),
        "cab_sha256": hashlib.sha256(cabinet).hexdigest(),
        "image": image.name,
        "bytes": image.stat().st_size,
        "sha256": hashlib.sha256(image.read_bytes()).hexdigest(),
    }
    (work / "build-input.json").write_text(json.dumps(metadata, indent=2) + "\n")
    print(f"Frost image: {image}\nSHA-256: {metadata['sha256']}")


if __name__ == "__main__":
    main()
