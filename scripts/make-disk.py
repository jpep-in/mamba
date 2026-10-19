# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds the Mamba distribution disk: an 800 KB HFS floppy image with the
extension, the Chooser entry and the "Lisez-moi" document (TEXT, creator
ttxt: TeachText or SimpleText opens it), in MacRoman with CR line endings.

Usage: python3 -I scripts/make-disk.py HFSUTILS_BIN Mamba.bin MambaChooser.bin
       Lisez-moi.txt Mamba.dsk
"""
import os
import pathlib
import subprocess
import sys
import tempfile

hfs_bin, extension, chooser, readme, output = sys.argv[1:6]
repo = pathlib.Path(__file__).resolve().parent.parent
version = subprocess.run(["git", "-C", str(repo), "describe", "--always"],
                         capture_output=True, text=True).stdout.strip() or "unknown"
# "-dirty" only for changes to what goes on the disk, not to the documentation.
if subprocess.run(["git", "-C", str(repo), "diff", "--quiet", "HEAD", "--", "src", "external",
                   "patches", "CMakeLists.txt", "scripts/make-disk.py"]).returncode != 0:
    version += "-dirty"

text = pathlib.Path(readme).read_text(encoding="utf-8").replace("@VERSION@", version)
data = text.replace("\r\n", "\n").replace("\n", "\r").encode("mac_roman")
if len(data) > 32000:
    sys.exit("Lisez-moi: more than TeachText's 32 KB")

with tempfile.TemporaryDirectory() as work:
    # hfsutils keeps its current volume in $HOME/.hcwd: not in the home folder.
    env = dict(os.environ, HOME=work)

    def hfs(*args):
        subprocess.run([os.path.join(hfs_bin, args[0]), *args[1:]], env=env, check=True,
                       stdout=subprocess.DEVNULL)

    readme_raw = os.path.join(work, "Lisez-moi")
    with open(readme_raw, "wb") as f:
        f.write(data)
    image = output + ".tmp"
    with open(image, "wb") as f:
        f.truncate(800 * 1024)
    hfs("hformat", "-l", "Mamba", image)
    hfs("hmount", image)
    try:
        hfs("hcopy", "-m", extension, ":Mamba")
        hfs("hcopy", "-m", chooser, ":MambaChooser")
        hfs("hcopy", "-r", readme_raw, ":Lisez-moi")
        hfs("hattrib", "-t", "TEXT", "-c", "ttxt", ":Lisez-moi")
    finally:
        hfs("humount")
    os.replace(image, output)
print(f"{output}: Mamba {version}")
