# ADF Manager

Manage your Amiga disk images on your modern computer.  View, edit and copy files on Amiga floppy disk images (ADF), on PC (Windows) and the Mac.

ADF Manager by TjLaZer 2026 - Windows version 1.4.6, Mac version 1.2

![Main window](docs/main.png)

## Download

Ready-to-use packages are in [`release/`](release/):

| File | Contents |
|------|----------|
| `ADFManager_v1.4.6_Windows_TjLaZer_2026.zip` | `ADFManager.exe`, instructions and source. No install needed. |
| `ADFManager_v1.2_Mac_TjLaZer_2026.zip` | `ADF Manager.app`, for Intel and Apple Silicon, and instructions. No install needed. |

The Mac app needs macOS 10.14 or later. It is not signed with a paid Apple certificate, so
macOS stops it the first time: right-click it and choose Open. On macOS 15 and later, open it
once, then press Open Anyway in System Settings > Privacy & Security.

## What it does

- Drag files and folders between disks and your desktop. Protection bits, comments and
  dates are kept when copying between disks.
- Edit text, hex and sectors, rename, move, delete, with undo. Nothing is written to the
  disk image until you save.
- Preview text, IFF pictures (with HAM and AGA), Atari ST pictures, 8SVX sounds and icons.
- **Icon Maker**: turn a picture into a Workbench icon and touch it up pixel by pixel, for
  OS 3.5/3.9, Workbench 2.0-3.1, Workbench 1.x and MagicWB.
- Opens DMS, ADZ and LHA. Unpacks PowerPacker, Imploder, Crunch-Mania, RNC, XPK and others.
- Makes IFF pictures from PNG, JPEG, GIF, BMP and Atari ST pictures, from 2 colors to HAM8,
  with a preview.
- Crunches programs so that they take less room and unpack themselves when run.
- 68000 disassembler, boot block tools and disk check.
- Windows only for now: Test in WinUAE.

![Icon Maker](docs/iconmaker.png)

880 KB and 1.76 MB disks, OFS and FFS. IPF, extended ADF and hard disk images are not
supported, and disks with their own track loader have no files to show.

Full instructions: [Windows](docs/Windows.txt), [Mac](docs/Mac.txt).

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

`src/` holds the Windows program and the disk code that both versions share, and `mac/`
the Mac program. The unpacker for crunched programs is in `src/amiga/`.

## Credits

Uses [ancient](https://github.com/temisu/ancient) by Teemu Suutari,
[lhasa](https://github.com/fragglet/lhasa) by Simon Howard and
[Capstone](https://www.capstone-engine.org/). Their licenses are in
[`LICENSES.txt`](LICENSES.txt).
