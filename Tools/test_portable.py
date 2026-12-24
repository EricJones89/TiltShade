"""Run the same deterministic game checks without installing Unreal."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
TESTS = ("Maze", "AddonDrag", "SupplyProgress", "LandscapeLayout",
         "CampaignProgress", "Robustness", "Needle", "Mechanics", "RunRewards",
         "ExpansionProgress", "ChallengeModes", "LevelCreator", "CommunityBoard")

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", default=os.environ.get("CXX"),
                        help="C++17 compiler executable (g++, clang++, or cl)")
    parser.add_argument("--sanitize", action="store_true",
                        help="Enable address and undefined-behavior sanitizers with GCC/Clang")
    args = parser.parse_args()
    compiler = args.compiler or next((c for c in ("g++", "clang++", "cl")
                                      if shutil.which(c)), None)
    if not compiler:
        parser.error("Install a C++17 compiler or run in a Visual Studio Developer Command Prompt.")
    msvc = Path(compiler).stem.lower() == "cl"
    if msvc and args.sanitize:
        parser.error("--sanitize requires GCC or Clang")
    with tempfile.TemporaryDirectory(prefix="tiltshade-tests-") as tmp:
        for name in TESTS:
            source = ROOT / "Tests" / (name + ".cpp")
            executable = Path(tmp) / (name + (".exe" if os.name == "nt" else ""))
            if msvc:
                command = [compiler, "/nologo", "/std:c++17", "/EHsc", "/W4",
                           "/O2", str(source), "/Fe:" + str(executable)]
            else:
                command = [compiler, "-std=c++17", "-Wall", "-Wextra", "-Wshadow",
                           "-Werror=shadow", "-O2", str(source), "-o", str(executable)]
                if args.sanitize:
                    command += ["-g", "-fsanitize=address,undefined",
                                "-fno-omit-frame-pointer"]
            print(f"\n=== {name} ===", flush=True)
            subprocess.run(command, cwd=tmp, check=True)
            subprocess.run([str(executable)], cwd=tmp, check=True)
    print(f"\nAll {len(TESTS)} portable TiltShade test suites passed.")

if __name__ == "__main__":
    main()
