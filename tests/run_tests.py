"""Build and run the pure C tests with Python's standard library and GCC."""

import argparse
from pathlib import Path
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cc", default="gcc", help="GCC executable name or path")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build = root / "tests" / "build"
    build.mkdir(parents=True, exist_ok=True)
    transcript = []

    def run(command):
        label = "$ " + " ".join(str(part) for part in command)
        print(label, flush=True)
        transcript.append(label + "\n")
        result = subprocess.run(
            [str(part) for part in command],
            cwd=root,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            check=False,
        )
        print(result.stdout, end="", flush=True)
        transcript.append(result.stdout)
        return result.returncode

    suites = (
        ("button_debounce_tests", [
            "kproject/App/button_debounce.c", "tests/test_button_debounce.c",
        ]),
        ("door_light_tests", [
            "kproject/App/button_debounce.c", "kproject/App/door_light.c",
            "tests/test_door_light.c",
        ]),
        ("door_light_modes_tests", [
            "kproject/App/button_debounce.c", "kproject/App/door_light.c",
            "tests/test_door_light_modes.c",
        ]),
        ("door_light_commands_tests", [
            "kproject/App/door_light.c", "tests/test_door_light_commands.c",
        ]),
        ("serial_console_tests", [
            "kproject/App/door_light.c", "kproject/App/serial_console.c",
            "tests/test_serial_console.c",
        ]),
        ("can_loopback_tests", [
            "-DCAN_LOOPBACK_TEST", "kproject/BSP/can_loopback.c",
            "tests/test_can_loopback.c",
        ]),
        ("can_bus_tests", [
            "-DCAN_BUS_TEST", "kproject/BSP/can_bus.c", "tests/test_can_bus.c",
        ]),
        ("board_clock_tests", [
            "-DBOARD_TEST", "kproject/BSP/board.c", "tests/test_board_clock.c",
        ]),
        ("can_commands_tests", [
            "kproject/App/door_light.c", "kproject/App/serial_console.c",
            "kproject/App/can_commands.c", "tests/test_can_commands.c",
        ]),
    )
    try:
        for name, sources in suites:
            executable = build / (name + (".exe" if sys.platform == "win32" else ""))
            code = run([
                args.cc, "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic",
                "-O2", "-Ikproject/App", "-Ikproject/BSP", *sources, "-o", executable,
            ])
            if code != 0:
                return code  # Never execute a stale binary after a failed compile.
            code = run([executable])
            if code != 0:
                return code
        return 0
    except OSError as error:
        message = "Build/run failed: " + str(error) + "\n"
        print(message, end="", file=sys.stderr)
        transcript.append(message)
        return 2
    finally:
        (build / "test-results.txt").write_text("".join(transcript), encoding="utf-8")


if __name__ == "__main__":
    sys.exit(main())
