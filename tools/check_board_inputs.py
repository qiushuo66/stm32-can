"""Check local Keil project inputs only. No build, downloads or hardware access."""

import argparse
from hashlib import sha256
from pathlib import Path, PureWindowsPath
import xml.etree.ElementTree as ET


PROJECTS = {"f103": "kproject", "f407": "kproject2"}
# SHA-256 of local reference copies with CRLF normalized to LF.
FINGERPRINTS = {
    "kproject/Startup/startup_stm32f10x_md.s":
        "52f59d6bcf03ea4a6c80ecb0b3dc7592ab7f486443e4fbccea6486a4abb22e59",
    "kproject2/Startup/startup_stm32f407xx.s":
        "b7c9a60a8399d64e5915829f3374843043b20c6da4bd0a17fd68f47564c1a41c",
    "kproject2/BSP/font_ascii.h":
        "fe0721a8a6662b2977485ece0663a6b5e64275edf21266f473c2835f684a1c73",
    "kproject2/BSP/lcd_init_data.h":
        "2eb3a195dc3d10ec064e32bcf07657140904cf10b6e89eec59ea924a3772fa84",
}


def check_project(root, folder, strict):
    project = Path(folder) / "code.uvprojx"
    try:
        xml = ET.parse(root / project)
        files = xml.findall(".//Groups/Group/Files/File")
        if not files:
            raise ValueError("no project files")
        paths = set()
        for item in files:
            ref = PureWindowsPath(item.findtext("FilePath", "").strip())
            if ref.anchor or not ref.parts:
                raise ValueError("expected relative file references")
            path = (root / folder / ref.as_posix()).resolve()
            paths.add(path.relative_to(root).as_posix())
    except (OSError, ValueError, RuntimeError, ET.ParseError) as exc:
        print(f"ERROR {project}: cannot read project or invalid path ({type(exc).__name__})")
        return False

    print(f"{project}: {len(paths)} distinct file references")
    ok = True
    for name in FINGERPRINTS:
        if name.startswith(folder + "/") and name not in paths:
            print(f"ERROR missing project reference: {name}")
            ok = False
    for name in sorted(paths):
        path = root / name
        if not path.is_file():
            print(f"MISSING {name}")
            ok = False
        elif name in FINGERPRINTS:
            try:
                data = path.read_bytes().replace(b"\r\n", b"\n")
            except OSError:
                print(f"ERROR cannot read {name}")
                ok = False
                continue
            if sha256(data).hexdigest() != FINGERPRINTS[name]:
                print(f"{'ERROR' if strict else 'WARNING'} different fingerprint: {name}")
                if strict:
                    ok = False
    return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", nargs="?", choices=["all", *PROJECTS], default="all")
    parser.add_argument("--strict", action="store_true", help="fail on different fingerprints")
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    targets = PROJECTS if args.target == "all" else [args.target]
    results = [check_project(root, PROJECTS[target], args.strict) for target in targets]
    if not all(results):
        print("See docs/board-setup.md for local board files. PC tests do not require them.")
        return 1
    print("Board input check completed. No build or hardware tests were run.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
