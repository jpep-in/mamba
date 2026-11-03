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
hfsutils loses each file's icon position, and the folders that hmkdir creates
have no view, which the Finder shows by small icon: the catalog is then edited
to set out FOLDER's items in rows, as MakeInstaller sets out the root's.

Usage: python3 -I installer/add-nsi-folder.py FLOPPY.img DISK FOLDER [--rename NEW]
DISK is a raw HFS volume or a partitioned image with one HFS partition.
hfsutils (hmount, hls, hcopy, hmkdir) must be on the PATH.
"""
import os
import struct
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


# The icon grid of MakeInstaller (retro68_makeinstaller, MakeInstaller/main.cpp):
# icon positions in a window, three per row, and the window sized to them.
FIRST_H, FIRST_V, COLUMN, ROW, PER_ROW = 50, 14, 130, 72, 3


def finish_layout(disk, folder):
    """Edits the catalog of DISK in place, as MakeInstaller does for its own
    folders: every folder without a view opens "by icon" ($0100), and the
    items at the first level of FOLDER are set out in rows of three, the
    Installer, the script and the Read Me first and the folders last, in a
    window sized to them. hfsutils can set neither, and copies each file
    without its icon position. Inside Macintosh: Files, 2-61 to 2-75: the
    master directory block, the catalog's three first extents, leaf nodes
    chained from the header node; in a record, FInfo at byte 4 of a file,
    DInfo at byte 22 of a folder."""
    with open(disk, "r+b") as f:
        image = bytearray(f.read())
        start = 0
        if image[:2] == b"ER":  # partitioned: the first Apple_HFS partition
            for block in range(1, 64):
                entry = image[block * 512:(block + 1) * 512]
                if entry[48:57] == b"Apple_HFS":
                    start = struct.unpack_from(">L", entry, 8)[0] * 512
                    break
        mdb = start + 1024
        block_size = struct.unpack_from(">L", image, mdb + 0x14)[0]
        first = start + struct.unpack_from(">H", image, mdb + 0x1C)[0] * 512
        size = struct.unpack_from(">L", image, mdb + 0x92)[0]
        blocks = []  # offset of each catalog block in the image
        for k in range(3):
            stab, count = struct.unpack_from(">HH", image, mdb + 0x96 + 4 * k)
            blocks += [first + (stab + i) * block_size for i in range(count)]
        if len(blocks) * block_size < size:
            sys.exit(f"{disk}: the catalog goes beyond its first three extents")

        def at(offset):  # catalog offset -> image offset
            return blocks[offset // block_size] + offset % block_size
        node_size = struct.unpack_from(">H", image, at(32))[0]
        records = []  # (parent ID, name, record offset in the catalog)
        leaf = struct.unpack_from(">L", image, at(24))[0]
        while leaf:
            node = leaf * node_size
            for k in range(struct.unpack_from(">H", image, at(node + 10))[0]):
                key = node + struct.unpack_from(">H", image, at(node + node_size - 2 - 2 * k))[0]
                length = image[at(key)]
                parent = struct.unpack_from(">L", image, at(key + 2))[0]
                name = bytes(image[at(key + 7) + i] for i in range(image[at(key + 6)])).decode("mac_roman")
                records.append((parent, name, key + 1 + length + (1 + length) % 2))
            leaf = struct.unpack_from(">L", image, at(node))[0]

        for _, _, record in records:
            if image[at(record)] == 1 and struct.unpack_from(">H", image, at(record + 36))[0] == 0:
                struct.pack_into(">H", image, at(record + 36), 0x0100)

        # FOLDER at the root (ID 2), and its items.
        (own,) = [r for p, n, r in records if p == 2 and n == folder and image[at(r)] == 1]
        folder_id = struct.unpack_from(">L", image, at(own + 6))[0]
        items = [(n, r) for p, n, r in records if p == folder_id and image[at(r)] in (1, 2)]
        def rank(item):
            name, record = item
            is_folder = image[at(record)] == 1
            is_installer = name == "Installer"
            is_script = not is_folder and bytes(image[at(record + 4) + i] for i in range(4)) in (b"bbkr", b"kajr")
            return (is_folder, not is_installer, not is_script, name != "Read Me", name.lower())
        items.sort(key=rank)
        for k, (_, record) in enumerate(items):
            v, h = FIRST_V + k // PER_ROW * ROW, FIRST_H + k % PER_ROW * COLUMN
            flags_at, location_at = (30, 32) if image[at(record)] == 1 else (12, 14)
            flags = struct.unpack_from(">H", image, at(record + flags_at))[0] | 0x0100  # hasBeenInited
            struct.pack_into(">Hhh", image, at(record + flags_at), flags, v, h)
        rows, columns = (len(items) + PER_ROW - 1) // PER_ROW, min(len(items), PER_ROW)
        top, left = struct.unpack_from(">hh", image, at(own + 22))
        width = 2 * FIRST_H + (columns - 1) * COLUMN + 32 + 15
        height = FIRST_V + (rows - 1) * ROW + 32 + 28 + 20 + 15
        # Within the 342 lines of a Macintosh Plus screen, below the menu bar
        # and the title bar.
        top = max(40, min(top, 338 - height))
        struct.pack_into(">hhhh", image, at(own + 22), top, left, top + height, left + width)
        f.seek(0)
        f.write(image)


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
        # FOLDER may already exist, laid out by MakeInstaller.
        made = {f":{name}" for name, is_folder in entries(env, ":") if is_folder}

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
    finish_layout(disk, folder)


main()
