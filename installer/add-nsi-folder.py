# SPDX-License-Identifier: GPL-3.0-or-later
"""Copies an Apple installer floppy, such as Network Software Installer, into
a folder of a disk image, so that its Installer runs from that folder.

The floppy's scripts name their sources with the floppy's volume name, as in
"Network Software Installer:AppleTalk Files:AppleTalk". Away from the floppy,
the Installer finds them in a folder with that name beside the Installer. The
floppy's top-level files (Installer, script, Read Me) therefore go into FOLDER,
and its top-level folders into FOLDER:<volume name>. The Finder's Desktop files
are left out. A top-level file whose name is the volume name, the script of
Network Software Installer 1.5.1, is renamed with --rename.

Every file goes through MacBinary with hfsutils (hcopy -m), which keeps both
forks, the Finder information and the creation date that the scripts check.

Usage: python3 -I installer/add-nsi-folder.py FLOPPY.img DISK FOLDER [--rename NEW]
DISK is a raw HFS volume or a partitioned image with one HFS partition.
hfsutils (hmount, hls, hcopy, hmkdir) must be on the PATH.
"""
import os
import subprocess
import sys
import tempfile

DESKTOP_FILES = {"Desktop", "Desktop DB", "Desktop DF"}


def run(env, *command):
    # hfsutils reads and prints Mac Roman names; os.fsdecode keeps their bytes
    # as they are, and subprocess gives the same bytes back to hcopy.
    result = subprocess.run(command, env=env, capture_output=True)
    if result.returncode:
        sys.exit(f"{command[0]}: {result.stderr.decode('mac_roman').strip()}")
    return os.fsdecode(result.stdout)


def mount(env, image):
    """Mounts image and returns its volume name."""
    for line in run(env, "hmount", image).splitlines():
        if line.startswith('Volume name is "'):
            return line[len('Volume name is "'):-1]
    sys.exit(f"{image}: no volume name")


def entries(env, folder):
    """Lists (name, is_folder) in an HFS folder path ending with ':'."""
    for line in run(env, "hls", "-1aF", folder).splitlines():
        if line.endswith(":"):
            yield line[:-1], True
        elif line:
            yield line.rstrip("*"), False


def extract(env, folder, host, files):
    """Copies the HFS folder tree into host as MacBinary files, and records
    each file's path relative to the volume in files."""
    for name, is_folder in entries(env, folder):
        path = folder + name
        if is_folder:
            extract(env, path + ":", host, files)
        else:
            target = os.path.join(host, f"{len(files)}.bin")
            run(env, "hcopy", "-m", path, target)
            files.append((path, target))


def main():
    args = sys.argv[1:]
    rename = None
    if "--rename" in args:
        at = args.index("--rename")
        rename = args[at + 1]
        del args[at:at + 2]
    if len(args) != 3:
        sys.exit(__doc__)
    floppy, disk, folder = args
    with tempfile.TemporaryDirectory() as work:
        # hfsutils keeps its current volume in $HOME/.hcwd.
        env = dict(os.environ, HOME=work)
        volume = mount(env, floppy)
        files = []
        extract(env, ":", work, files)
        run(env, "humount")

        mount(env, disk)
        made = set()

        def make_folders(path):
            parts = path.strip(":").split(":")
            for depth in range(1, len(parts) + 1):
                sub = ":" + ":".join(parts[:depth])
                if sub not in made:
                    run(env, "hmkdir", sub)
                    made.add(sub)

        for path, source in files:
            parts = path.strip(":").split(":")
            if len(parts) == 1:
                if parts[0] in DESKTOP_FILES:
                    continue
                name = parts[0]
                if name == volume:
                    if not rename:
                        sys.exit(f"{floppy}: file {name!r} has the volume's name; give --rename")
                    name = rename
                destination = f":{folder}"
            else:
                destination = f":{folder}:{volume}:" + ":".join(parts[:-1])
                name = parts[-1]
            make_folders(destination)
            run(env, "hcopy", "-m", source, f"{destination}:{name}")
        run(env, "humount")


main()
