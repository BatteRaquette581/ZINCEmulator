from argparse import ArgumentParser
from glob import glob
from os import name, system
from pathlib import Path
import sys

parser = ArgumentParser("python build.py")
parser.add_argument("--debug", action="store_true")
args = parser.parse_args()

SOURCE = (
    glob("src/**/*.cpp", recursive=True)
    + glob("lib/include/**/*.cpp", recursive=True)
)

if not SOURCE:
    raise ValueError("No source files found")

Path("build").mkdir(exist_ok=True)

if name == "nt":
    flags = [
        "-Wall",
        "-Wextra",
        "-pedantic",
        "--std=c++20",
        "-Ilib/include",
        "-Isrc",
    ]

    if args.debug:
        flags += ["-ggdb3"]
    else:
        flags += ["-O2", "-Wl,-subsystem,windows"]

    cmd = (
        "c++ "
        + " ".join(flags)
        + " "
        + " ".join(SOURCE)
        + " -lSDL3 "
        + "-o build/main.exe"
    )

    code = system(cmd)

elif name == "posix":
    flags = [
        "-Wall",
        "-Wextra",
        "-pedantic",
        "--std=c++20",
        "-Ilib/include",
        "-Isrc",
    ]

    if args.debug:
        flags += [
            "-O0",
            "-g",
            "-fsanitize=address,undefined",
            "-fno-omit-frame-pointer",
        ]
    else:
        flags += ["-O2"]

    cmd = (
        "c++ "
        + " ".join(flags)
        + " "
        + " ".join(SOURCE)
        + " -lSDL3 -pthread "
        + "-o build/main"
    )

    code = system(cmd)

else:
    raise ValueError(f"Build system for OS {name} is unimplemented")

if code == 0:
    print("\033[1m\033[0;32mSuccess!\033[0m")
else:
    print(f"\033[1m\033[0;31mBuild failed with exit code: {code}.\033[0m")
    sys.exit(code)
