# ADF Manager

Manage your Amiga disk images on your modern computer.  View, edit and copy files on Amiga floppy disk images (ADF), on PC (Windows), Mac and Linux, or on the Amiga itself.

ADF Manager by TjLaZer 2026 - Windows version 1.5.2, Mac version 1.3, Linux version 1.0, Amiga version 1.0.5

![Main window](docs/main.png)

On the Amiga:

![Main window on the Amiga](docs/amiga.png)

## Download

Ready-to-use packages are in [`release/`](release/):

| File | Contents |
|------|----------|
| `ADFManager_v1.5.2_Windows_TjLaZer_2026.zip` | `ADFManager.exe`, instructions and source. No install needed. |
| `ADFManager_v1.3_Mac_TjLaZer_2026.zip` | `ADF Manager.app`, for Intel and Apple Silicon, and instructions. No install needed. |
| `ADFManager_v1.0_Linux_TjLaZer_2026.zip` | An AppImage for 64-bit Intel and AMD, and instructions. No install needed. |
| `ADFManager_v1.0.5_Amiga_TjLaZer_2026.zip` | The `ADFManager` drawer, for Workbench 2.04 and later, and instructions. The same drawer is also inside as an LHA archive, for unpacking on the Amiga. |

The Mac app needs macOS 10.14 or later. It is not signed with a paid Apple certificate, so
macOS stops it the first time: right-click it and choose Open. On macOS 15 and later, open it
once, then press Open Anyway in System Settings > Privacy & Security.

The Linux AppImage runs on desktops from about 2020 on (Ubuntu 20.04 or newer, and others of
that age). Allow it to run as a program in its Properties, then double-click it. If it mentions
FUSE, see the instructions.

The Amiga version runs on any Amiga with Workbench 2.04 or later and 2 MB of memory, and uses
more colors and the newer system features of OS 3.9 when they are there. Copy the whole
`ADFManager` drawer to your hard disk, with the `Parts` drawer inside it.

## What it does

- Drag files and folders between disks and your desktop. Protection bits, comments and
  dates are kept when copying between disks.
- Edit text, hex and sectors, rename, move, delete, with undo. Nothing is written to the
  disk image until you save.
- Preview text, IFF pictures (with HAM and AGA), Atari ST pictures, 8SVX sounds and icons.
- **Icon Maker**: turn a picture into a Workbench icon and touch it up pixel by pixel, for
  OS 3.5/3.9, Workbench 2.0-3.1, Workbench 1.x and MagicWB. Brightness and contrast can be adjusted
  (Windows).
- Opens DMS, ADZ and LHA. Unpacks PowerPacker, Imploder, Crunch-Mania, RNC, XPK and others.
- Makes IFF pictures from PNG, JPEG, GIF, BMP and Atari ST pictures, from 2 colors to HAM8,
  with a preview.
- Crunches programs so that they take less room and unpack themselves when run.
- 68000 disassembler, boot block tools and disk check.
- **Real floppies** (Windows for now, Mac next then if I can find a tester, Linux): reads and writes Amiga disks with a Greaseweazle USB adapter,
  and checks every track it writes.
- **On the Amiga**: reads and writes real disks in DF0: and up, lists AmigaBASIC programs and makes
  them from pasted text, unpacks and crunches programs with the Imploder's method, and fills icons
  with checkers and gradients.
- Test button: starts a copy of the disk in WinUAE (Windows) or FS-UAE (Mac and Linux).

![Icon Maker](docs/iconmaker.png)

880 KB and 1.76 MB disks, OFS and FFS. IPF, extended ADF and hard disk images are not
supported, and disks with their own track loader have no files to show.

Full instructions: [Windows](docs/Windows.txt), [Mac](docs/Mac.txt), [Linux](docs/Linux.txt), [Amiga](docs/Amiga.txt).

## Building

**Windows**, with MinGW-w64 and zlib, on Linux or in MSYS2 (there, `P= sh build.sh`):

```
cd src
sh build.sh
```

**Mac**, on a Mac with Apple's Command Line Tools:

```
sh Build.command
```

or on Linux, for both processors at once (see the top of the script for what it needs):

```
bash mac/cross/build.sh
```

**Linux**, with g++, zlib and Qt 5 or 6 (the top of the script lists the packages):

```
bash linux/build.sh
```

**Amiga**, on Linux, with GCC for m68k (see [`amiga/sdk/toolchain.txt`](amiga/sdk/toolchain.txt)):

```
bash amiga/build.sh
```

`src/` holds the Windows program and the disk code that all versions share, `mac/` the Mac
program and some code the Linux version also uses, `linux/` the Linux program and `amiga/` the
Amiga program. The unpacker for crunched programs is in `src/amiga/`.

## Credits

Uses [ancient](https://github.com/temisu/ancient) by Teemu Suutari,
[lhasa](https://github.com/fragglet/lhasa) by Simon Howard and
[Capstone](https://www.capstone-engine.org/). The Greaseweazle support
follows Keir Fraser's public domain [host tools](https://github.com/keirf/greaseweazle). The Amiga version is
built with system headers from [AROS](https://www.aros.org/), and its Imploder unpacker follows
Franck Charlet's [imploder](https://github.com/hitchhikr/imploder). Licenses are in
[`LICENSES.txt`](LICENSES.txt). The Linux version also uses [Qt](https://www.qt.io/), under the
LGPL; its license is inside the AppImage.
