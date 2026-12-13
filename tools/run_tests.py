#!/usr/bin/env python3
"""Compile and run PC tests; Python standard library only. Exit nonzero on failure."""

import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default=os.environ.get("CC", "gcc"),
                        help="GCC-compatible compiler executable (default: CC or gcc)")
    parser.add_argument("--m0-only", action="store_true", help="only the historic 3-second core")
    args = parser.parse_args()
    compiler = shutil.which(args.cc)
    if compiler is None:
        print("Compiler not found: {}. Install GCC or pass --cc PATH.".format(args.cc),
              file=sys.stderr)
        return 2

    root = Path(__file__).resolve().parent.parent
    build = root / "build"
    build.mkdir(exist_ok=True)
    executable = build / ("body_control_tests.exe" if os.name == "nt" else "body_control_tests")
    command = [compiler, "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic", "-O2",
               "-Iinclude", "src/body_control.c", "tests/test_body_control.c",
               "-o", str(executable.relative_to(root))]
    log = ["Platform: {}".format(platform.platform()),
           "Python: {}".format(platform.python_version())]

    def run(command_line):
        log.append("$ " + subprocess.list2cmdline(command_line))
        result = subprocess.run(command_line, cwd=str(root), stdout=subprocess.PIPE,
                                stderr=subprocess.STDOUT, text=True,
                                encoding="utf-8", errors="replace", check=False)
        log.append(result.stdout.rstrip())
        log.append("Exit code: {}".format(result.returncode))
        return result.returncode

    status = 2
    try:
        status = run([compiler, "--version"])
        if status == 0:
            status = run(command)
        # Never execute a stale binary when compilation fails.
        if status == 0:
            status = run([str(executable)])
        if status == 0 and not args.m0_only:
            for script in ("tests/run_tests.py", "tests/run_f407_tests.py"):
                log.append("=== " + script + " ===")
                status = run([sys.executable, script, "--cc", compiler])
                if status != 0:
                    break
    except OSError as error:
        log.append("Execution error: {}".format(error))
        status = 2
    finally:
        output = "\n".join(log) + "\n"
        (build / "test-results.txt").write_text(output, encoding="utf-8")
        print(output, end="")
        print("Log: build/test-results.txt")
    return status


if __name__ == "__main__":
    sys.exit(main())
