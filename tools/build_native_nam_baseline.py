"""Build the pinned GP-5 native NAM and cabinet reference. Run under Linux/WSL."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NAM_LOADER_URL = "https://github.com/OpenGP5/NAM-Loader.git"
NAM_LOADER_COMMIT = "8c69aa24124cf75a713da7e93ff8fbce025848d6"


def git(directory, *args):
    return subprocess.check_output(["git", "-C", directory, *args], text=True).strip()


def run(*args, cwd, env=None):
    subprocess.run(args, cwd=cwd, env=env, check=True)


def require(condition, message):
    if not condition:
        raise SystemExit(message)


def tool_output(tool, *args):
    return subprocess.check_output([tool, *args], text=True).strip()


def stage_reference(work, tools):
    require(sys.platform.startswith("linux"), "Run this build under Linux or WSL.")
    require(not work.is_relative_to(ROOT), "Use a work directory outside the Frost repository.")
    require(not work.exists(), f"Work directory already exists: {work}")
    arm = tools / "arm/bin"
    andes = tools / "andes/v3s/nds32le-elf-mculib-v3s/bin"
    for compiler in (arm / "arm-none-eabi-gcc", andes / "nds32le-elf-gcc"):
        require(os.access(compiler, os.X_OK), f"Missing compiler: {compiler}")

    work.mkdir(parents=True)
    reference = work / "nam-loader"
    run("git", "init", "--quiet", reference, cwd=work)
    run("git", "remote", "add", "origin", NAM_LOADER_URL, cwd=reference)
    run("git", "fetch", "--depth=1", "origin", NAM_LOADER_COMMIT, cwd=reference)
    run("git", "checkout", "--detach", NAM_LOADER_COMMIT, cwd=reference)
    run("git", "submodule", "update", "--init", "--depth=1", cwd=reference)
    require(git(reference, "rev-parse", "HEAD") == NAM_LOADER_COMMIT, "Unexpected NAM-Loader revision.")

    platform = reference / "opengp5"
    platform_commit = git(platform, "rev-parse", "HEAD")
    locked_platform = json.loads((ROOT / "dependencies.lock.json").read_text())["OpenGP5Media"]["commit"]
    require(platform_commit == locked_platform, "NAM-Loader platform differs from Frost's media platform pin.")
    (platform / "fw-build").symlink_to(tools, target_is_directory=True)
    return reference, platform, platform_commit


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument("--work", required=True, type=Path, help="new directory outside Frost")
    args.add_argument("--toolchains", required=True, type=Path, help="installed Frost Arm and Andes toolchains")
    options = args.parse_args()
    work = options.work.resolve()
    tools = options.toolchains.resolve()
    reference, platform, platform_commit = stage_reference(work, tools)
    arm = tools / "arm/bin"
    andes = tools / "andes/v3s/nds32le-elf-mculib-v3s/bin"

    profile = json.loads((reference / "firmware.json").read_text())
    audio = profile["audio"]
    require(audio["sample_rate"] == 48000 and audio["link_words"] == 264,
            "Unexpected sample rate or NAM link frame size.")
    require(profile["control"]["mhz"] == 320, "Unexpected NAM controller clock.")

    image = work / "GP-5_NAM-A2-Lite_cab_48k_reference.bin"
    dsp_elf = work / "dsp.elf"
    env = os.environ.copy()
    env["GP5_KEEP_ELF"] = str(dsp_elf)
    env["PYTHONDONTWRITEBYTECODE"] = "1"
    run("bash", "platform/build_firmware.sh", reference, image, cwd=platform, env=env)
    run(sys.executable, "-B", "tools/gp5tool.py", "check", image, cwd=platform)
    info = tool_output(sys.executable, "-B", platform / "tools/gp5tool.py", "info", image)
    (work / "image-inspection.txt").write_text(info + "\n")

    controller_output = platform / "platform/nds32/out"
    flags = (controller_output / "gen/manifest.flags").read_text().split()
    for flag in ("-DGP5_SAMPLE_RATE=48000u", "-DGP5_LINK_WORDS=264u", "-DGP5_CTL_MHZ=320u"):
        require(flag in flags, f"Missing controller build flag: {flag}")
    controller_elf = shutil.copyfile(controller_output / "app.elf", work / "controller.elf")
    for path, prefix, bin_dir, symbols in (
        (dsp_elf, "arm-none-eabi", arm, {"a2r_run", "a2r_capture_parse"}),
        (controller_elf, "nds32le-elf", andes, {"a2r_run", "a2r_capture_parse", "on_block", "nam_cycles", "cab"}),
    ):
        symbol_text = tool_output(bin_dir / f"{prefix}-nm", "--defined-only", path)
        names = {line.split()[-1] for line in symbol_text.splitlines() if line.strip()}
        require(symbols <= names, f"{path.name} missing linked symbols: {sorted(symbols - names)}")
        path.with_suffix(".symbols.txt").write_text(symbol_text + "\n")
        path.with_suffix(".sections.txt").write_text(tool_output(bin_dir / f"{prefix}-objdump", "-h", path) + "\n")
    shutil.copyfile(controller_output / "app.map", work / "controller.map")

    metadata = {
        "profile": "NAM-Loader reference for Frost native NAM",
        "frost_revision": git(ROOT, "rev-parse", "HEAD"),
        "nam_loader_revision": NAM_LOADER_COMMIT,
        "platform_revision": platform_commit,
        "sample_rate_hz": audio["sample_rate"],
        "link_words": audio["link_words"],
        "controller_mhz": profile["control"]["mhz"],
        "arm_compiler": tool_output(arm / "arm-none-eabi-gcc", "--version").splitlines()[0],
        "andes_compiler": tool_output(andes / "nds32le-elf-gcc", "--version").splitlines()[0],
        "image": image.name,
        "bytes": image.stat().st_size,
        "sha256": hashlib.sha256(image.read_bytes()).hexdigest(),
    }
    (work / "baseline.json").write_text(json.dumps(metadata, indent=2) + "\n")
    print(json.dumps(metadata, indent=2))


if __name__ == "__main__":
    main()
