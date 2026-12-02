#!/usr/bin/env python3
import os
import platform
import subprocess
import sys
from pathlib import Path

# On macOS, the Windows tools are run through wine; otherwise run the exe directly
IS_MAC = platform.system() == "Darwin"
RUNNER = ["wine"] if IS_MAC else []

# Compiler and tools
CC = "./compiler/mwcceppc.exe"
LINKER = "./KamekLinker/Kamek.exe"

# Project directories
ENGINE = "./KamekInclude"
GAMESOURCE = "./GameSource"
PULSAR = "./PulsarEngine"
BUILD = Path("./build")

# Compiler flags (note: -I- disables standard includes)
CFLAGS = [
    "-I-",
    "-i", ENGINE,
    "-i", GAMESOURCE,
    "-i", PULSAR,
    "-opt", "all",
    "-inline", "auto",
    "-enum", "int",
    "-proc", "gekko",
    "-fp", "hard",
    "-sdata", "0",
    "-sdata2", "0",
    "-maxerrors", "1",
    "-func_align", "4",
]

# Silence wine's debug output (harmless when not using wine)
ENV = {**os.environ, "WINEDEBUG": "-all"}


def run(cmd):
    """Run a command, exiting the script if it fails (like `set -e`)."""
    try:
        subprocess.run(cmd, env=ENV, check=True)
    except FileNotFoundError as e:
        sys.exit(f"Error: could not run '{cmd[0]}': {e}")
    except subprocess.CalledProcessError as e:
        sys.exit(e.returncode)


def compile_file(src, obj):
    run(RUNNER + [CC, *CFLAGS, "-c", "-o", str(obj), str(src)])


def needs_build(src, obj):
    return not obj.exists() or src.stat().st_mtime > obj.stat().st_mtime


def main():
    # Create build directory if missing
    BUILD.mkdir(parents=True, exist_ok=True)

    # Compile kamek.cpp (always)
    compile_file(Path(ENGINE) / "kamek.cpp", BUILD / "kamek.o")

    objects = []

    # Compile all .cpp and .s files in PULSAR
    for pattern, label in (("*.cpp", "Compiling"), ("*.s", "Compiling assembly")):
        for src in sorted(Path(PULSAR).rglob(pattern)):
            obj = BUILD / f"{src.stem}.o"
            if needs_build(src, obj):
                print(f"{label} {src}")
                compile_file(src, obj)
            else:
                print(f"Skipping {src} (up to date)")
            objects.append(str(obj))

    # Link all object files
    print("Linking...")
    run(RUNNER + [
        LINKER,
        str(BUILD / "kamek.o"),
        *objects,
        "-dynamic",
        f"-externals={GAMESOURCE}/symbols.txt",
        f"-versions={GAMESOURCE}/versions.txt",
        f"-output-combined={BUILD / 'Code.pul'}",
    ])


if __name__ == "__main__":
    main()
