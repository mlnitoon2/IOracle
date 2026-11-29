"""Run clang-format on tracked C and C++ source files."""
import argparse
import shutil
import subprocess
from pathlib import Path

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--check", action="store_true")
    parser.add_argument("--clang-format")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    tool = args.clang_format or shutil.which("clang-format-18") or shutil.which("clang-format")
    if not tool:
        parser.error("Install clang-format 18 or pass --clang-format PATH")
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=root).decode("utf-8").split("\0")
    files = [name for name in tracked if Path(name).suffix.lower() in (".cpp", ".cc", ".cxx", ".h", ".hpp", ".hh", ".c")]
    mode = ["--dry-run", "--Werror"] if args.check else ["-i"]
    for name in files:
        subprocess.run([tool, "--style=file", *mode, name], cwd=root, check=True)
    print(f"{'Checked' if args.check else 'Formatted'} {len(files)} tracked C/C++ files")

if __name__ == "__main__":
    main()
