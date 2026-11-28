#!/usr/bin/env python3
"""Stage both plug-in formats and documentation in a release archive."""
import argparse
import os
import re
import shutil
import stat
import subprocess
from pathlib import Path


def version_tuple(value):
    match = re.fullmatch(r"v?(\d+)\.(\d+)(?:\.(\d+))?", value)
    if not match:
        raise ValueError(f"Invalid release version: {value}")
    return tuple(int(part or 0) for part in match.groups())


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--build", default="build")
    parser.add_argument("--config", default="Release")
    parser.add_argument("--platform", required=True)
    parser.add_argument("--version", required=True)
    parser.add_argument("--output", default="out")
    args = parser.parse_args()

    root = Path(__file__).resolve().parents[1]
    cmake = (root / "CMakeLists.txt").read_text(encoding="utf-8")
    version = re.search(r"project\(APflex VERSION ([0-9.]+)", cmake)[1]
    if version_tuple(args.version) != version_tuple(version):
        parser.error(f"{args.version} does not match the CMake project version {version}")

    output = Path(args.output).resolve()
    output.mkdir(parents=True, exist_ok=True)
    products = Path(args.build).resolve() / "APflex_artefacts" / args.config
    name = f"APflex-{args.version}-{args.platform}"
    stage = output / name
    stage.mkdir(exist_ok=False)

    for source in (products / "VST3" / "APflex.vst3", products / "CLAP" / "APflex.clap"):
        destination = stage / source.name
        if source.is_dir():
            shutil.copytree(source, destination, symlinks=True)
        else:
            shutil.copy2(source, destination)

    for filename in ("README.md", "LICENSE", "CHANGELOG.md"):
        shutil.copy2(root / filename, stage / filename)
    for dirname in ("docs", "licenses"):
        shutil.copytree(root / dirname, stage / dirname)
    if os.name != "nt":
        stage.chmod(0o755)
        for path in stage.rglob("*"):
            if not path.is_symlink():
                executable = path.is_dir() or bool(path.stat().st_mode & stat.S_IXUSR)
                path.chmod(0o755 if executable else 0o644)

    subprocess.run(
        ["cmake", "-E", "tar", "cf", str(output / f"{name}.zip"), "--format=zip", name],
        cwd=output,
        check=True,
    )
    print(output / f"{name}.zip")


if __name__ == "__main__":
    main()
