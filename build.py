from argparse import ArgumentParser
from glob import glob
from os import name, system
from pathlib import Path


parser = ArgumentParser("python build.py")
parser.add_argument("--debug", action="store_true")
args = parser.parse_args()

SOURCE = glob("src/**/*.cpp", recursive=True) + glob("lib/include/**/*.cpp", recursive=True)
Path("build/").mkdir(exist_ok=True)

if name == "nt":
    code = system(f"c++ -Wall -Wextra --std=c++20 -pedantic -Ilib/include -Isrc {'-ggdb3' if args.debug else '-Wl,-subsystem,windows -O2'} lib/bin/SDL3.dll {' '.join(SOURCE)} -o build/main.exe")
    if code == 0:
        print("\033[1m\033[0;32mSuccess!\033[0m")
    else:
        print(f"\033[1m\033[0;31mBuild failed with exit code: {code}.\033[0m")
else:
    raise ValueError(f"Build system for OS {name} is unimplemented")
