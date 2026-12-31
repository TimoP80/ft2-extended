"""Regenerate the screenshots for the HTML documentation.

Usage:
    python docs/capture.py

The program is started once with the hidden switch --docs-shots=<dir>.
It draws every screen, saves each one as a BMP, and exits.
This script then converts the BMP files to PNG in docs/shots/.
"""

import glob
import os
import shutil
import subprocess
import sys

try:
    from PIL import Image
except ImportError:
    sys.exit("Pillow is required. Install it with: pip install pillow")

DOCS_DIR = os.path.dirname(os.path.abspath(__file__))
ROOT_DIR = os.path.dirname(DOCS_DIR)

EXE_CANDIDATES = [
    os.path.join(ROOT_DIR, "release", "win32", "ft2-clone-win32.exe"),
    os.path.join(ROOT_DIR, "release", "win64", "ft2-clone-win64.exe"),
    os.path.join(ROOT_DIR, "release", "linux", "ft2-clone"),
    os.path.join(ROOT_DIR, "release", "macos", "ft2-clone.app", "Contents", "MacOS", "ft2-clone"),
]


def find_executable():
    for path in EXE_CANDIDATES:
        if os.path.isfile(path):
            return path
    sys.exit(
        "Could not find the built program. Build it first, or copy it to one of:\n  "
        + "\n  ".join(EXE_CANDIDATES)
    )


def main():
    exe = find_executable()
    tmp_dir = os.path.join(DOCS_DIR, ".shots")
    out_dir = os.path.join(DOCS_DIR, "shots")

    shutil.rmtree(tmp_dir, ignore_errors=True)
    os.makedirs(tmp_dir)
    os.makedirs(out_dir, exist_ok=True)

    print("Running", exe)
    subprocess.run([exe, "--docs-shots=" + tmp_dir], cwd=os.path.dirname(exe), check=True)

    bmps = sorted(glob.glob(os.path.join(tmp_dir, "*.bmp")))
    if not bmps:
        sys.exit("The program did not write any screenshots.")

    # Delete old PNGs so removed screens do not stay in the documentation.
    for old in glob.glob(os.path.join(out_dir, "*.png")):
        os.remove(old)

    for bmp in bmps:
        name = os.path.splitext(os.path.basename(bmp))[0] + ".png"
        Image.open(bmp).save(os.path.join(out_dir, name))

    shutil.rmtree(tmp_dir)
    print("Wrote %d screenshots to %s" % (len(bmps), out_dir))


if __name__ == "__main__":
    main()
