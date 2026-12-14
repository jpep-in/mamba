# Mamba assets

[Français](README.fr.md)

## Volume icon

The adopted volume icon shows a snake supporting the file tray, with a compact rattle on the left and a forked tongue pointing right. It keeps the silhouette of the historical Macintosh reference supplied during the design. The icon contains no lettering and no right cable extension.

The snake is horizontally centered in the 32 × 32 frame, with two-pixel margins on each side. The file tray keeps its position.

![Mamba volume icon](icon/mamba.svg)

## Extension icon

The adopted extension icon shows two Macintosh computers inside a puzzle-piece frame. The small Macintosh on the left rests directly on the compact rattle, with no intermediate cable. The snake keeps its eye, closed bend and forked tongue.

![Mamba extension icon](icon/mamba-extension.svg)

## Pixel sources and exports

The pixel matrices for the [volume](icon/mamba-32.txt) and [extension](icon/mamba-extension-32.txt) are the only editable sources: 32 rows of 32 characters, with `#` for black and `.` for white. The [builder](icon/build.py) regenerates all ten exports with the Python standard library.

| Volume | Extension | Format |
| --- | --- | --- |
| [mamba.svg](icon/mamba.svg) | [mamba-extension.svg](icon/mamba-extension.svg) | SVG on the native 32 × 32 grid, displayed at 128 × 128 with crisp edges |
| [mamba-32.png](icon/mamba-32.png) | [mamba-extension-32.png](icon/mamba-extension-32.png) | Native 32 × 32, 1-bit grayscale PNG |
| [mamba-32.bmp](icon/mamba-32.bmp) | [mamba-extension-32.bmp](icon/mamba-extension-32.bmp) | Native 32 × 32, 1-bit BMP, black/white palette |
| [mamba-32.bits](icon/mamba-32.bits) | [mamba-extension-32.bits](icon/mamba-extension-32.bits) | 128 bytes, four bytes per row, top row first, most significant bit first, 1 = black |
| [mamba-zoom.png](icon/mamba-zoom.png) | [mamba-extension-zoom.png](icon/mamba-extension-zoom.png) | 512 × 512, 1-bit PNG; each native pixel becomes a 16 × 16 block |

Both SVGs use a fine 50% black/white desktop pattern to reproduce the gray of the Macintosh references. Their enclosed areas retain opaque white interiors and the original black outlines. The raster exports keep their white background.

The raw bitmaps contain the image only. They are not `ICN#` resources with masks.

## Rebuilding and checking

Run from the repository root; Python 3 is sufficient, with no packages to install:

```bash
rtk proxy python3 -I assets/icon/build.py
rtk proxy python3 -I assets/icon/build.py --check
```

The first command writes missing or changed exports for both icons. The second leaves files untouched and exits with status 1 if an export is missing or differs from its source. Paths are resolved from the script, so the commands also work from another directory when given an absolute script path.

## Integration and verification

Only the volume icon is connected to resources. At each build, [scripts/make-icons.py](../scripts/make-icons.py) reads its matrix and derives two resources from it, with their mask. The first is the icon that the `.Mamba` driver returns to the Finder through `Control` 21 and 22. The second is the `ICN#` 128 of the "Mamba" file's bundle, shown by the Chooser and the Finder. The mask is the icon's silhouette: every pixel that the white pixels connected to the border cannot reach, so that enclosed white areas stay opaque over the desktop.

**Colour version.** [mamba-colour-32.txt](icon/mamba-colour-32.txt) is the source of the colour version, 32 rows of 32 characters: `#` black, `.` white, and one letter per colour, whose table is in `make-icons.py`. Each white pixel of `mamba-32.txt` stays white there or takes a colour, each black pixel stays black or takes a colour; `make-icons.py` checks it. It derives from it the bundle's `icl8` 128 and `icl4` 128, which the Finder of System 7 shows instead of the `ICN#`, with the latter's mask. The colours are those of the default 8-bit table; in 16 colours, each takes the entry of the same hue in the default 4-bit table, chosen by hand. System 6 and the icon returned by the driver stay in black and white; under System 7, the SMB volume shows the colour version through the resource fork of its "Icon\r" file, which `make-icons.py` generates from the same data with ID −16455. The adopted version is the "six colours" proposal of [color-proposals](icon/color-proposals/comparison.png): lavender folder, white documents, green snake with a white belly, brown rattle and a six-colour tray.

The Chooser has no icon of its own for an `RDEV` file: it shows the bundle's. An `ICN#` -4096 added to the file beside the bundle changes nothing (test of 21 October 2026, Chooser 3.6 under System 6.0.8). The extension icon is therefore connected to no resource; it stays in the repository.

Status: executed in emulation on 21 October 2026 (Snow, Macintosh Plus, System 6.0.8, real Finder, production profile). Both resources of `Mamba.bin` match the matrix pixel for pixel. The icon appears in the Chooser's list and on the desktop for the mounted "temoin" share, observed selected. Not tried on the SE/30, under 7.0.1 or on hardware.

These assets and their builder are covered by the repository's [license](../LICENSE).
