"""Check F407 clock fallbacks, GPIO polarity, UART and the existing CAN behavior."""
import argparse
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--cc", default="gcc", help="GCC executable name or path")
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
build = root / "tests" / "build"
build.mkdir(exist_ok=True)
suites = (
    ("f407_board_tests", ["-DBOARD_TEST", "kproject2/BSP/board.c", "tests/test_board_f407.c"]),
    ("f407_uart_tests", ["-DUART_TEST", "kproject2/BSP/uart.c", "tests/test_uart_f407.c"]),
    ("f407_can_tests", ["-DCAN_BUS_TEST", "-DBOARD_STM32F407", "kproject2/BSP/can_bus.c", "tests/test_can_bus.c"]),
    ("f407_display_tests", ["kproject2/App/display.c", "kproject/App/door_light.c", "tests/test_display_f407.c"]),
)
transcript = []
try:
    for name, sources in suites:
        executable = build / (name + (".exe" if sys.platform == "win32" else ""))
        for command in (
            [args.cc, "-std=c99", "-Wall", "-Wextra", "-Werror", "-pedantic", "-O2",
             "-Ikproject2/BSP", "-Ikproject2/App", "-Ikproject/App", *sources, "-o", str(executable)],
            [str(executable)],
        ):
            result = subprocess.run(command, cwd=root, capture_output=True, text=True,
                                    encoding="utf-8", errors="replace", check=False)
            text = "$ " + " ".join(command) + "\n" + result.stdout + result.stderr
            print(text, end="", flush=True)
            transcript.append(text)
            if result.returncode != 0:
                sys.exit(result.returncode)
finally:
    (build / "test-results-f407.txt").write_text("".join(transcript), encoding="utf-8")
