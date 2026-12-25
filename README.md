# HX DOS Extender — fork with a few loader and GDI fixes

This is a fork of [HX DOS Extender](https://github.com/Baron-von-Riedesel/HX) by
Japheth (Baron-von-Riedesel). All the credit for HX goes to him; this fork only
carries a few fixes needed by [Bare86](https://github.com/nicolasbauw/bare86), a
program that runs DOS programs, and Windows programs through HX, on Linux.

Upstream is based on v2.24 (`198ec32`). Nothing else than what is listed in
[docs/FORK-CHANGES.md](docs/FORK-CHANGES.md) differs from it. These binaries
differ from the official HX package (`DPMILD32.EXE`, `DGDI32.DLL`, `DUSER32.DLL`, `VESA32.DLL`, `WINMM.DLL`, `OLE32.DLL`, `QUARTZ.DLL`, `COMCTL32.DLL`, `VERSION.DLL`, `DDDRAW.DLL`, `DKRNL32.DLL`, `MSACM32.DLL`, `COMDLG32.DLL`, `DSOUND.DLL`; `HDPMI32.EXE` and `HDPMI32i.EXE` are patched by Bare86, item 85 of that list) and two are added (`MSVFW32.DLL`, `SHLWAPI.DLL`).

## What HX is

HX is a DOS extender: it lets 32-bit programs run under DOS, without a Windows
installation. It contains:

| Part | What it does |
|------|--------------|
| **HDPMI** (`HDPMI16`, `HDPMI32`) | A DPMI host: it puts the processor in protected mode and gives programs extended memory, descriptors, interrupts. |
| **DPMILD32** | The PE loader: it reads a Win32 executable (`.exe` or `.dll`), maps its sections in extended memory, applies the relocations, resolves the imports, and starts it. |
| **DKRNL32, DUSER32, DGDI32, DDDRAW, …** | A partial emulation of the Win32 API (KERNEL32, USER32, GDI32, DirectDraw, OpenGL front end…), so that Win32 **console** programs and, with limits, Win32 **graphics** programs (GDI, DirectDraw, OpenGL) run in DOS. |
| **HXLdr32, PEStub** | Ways to start a Win32 program from the DOS prompt without typing `DPMILD32` first. |

It is not Windows and not a virtual machine: the Win32 functions are
re-implemented by small DOS-hosted DLLs, and many are missing or reduced to stubs.
Programs that stay within what is implemented work very well; the others stop
with a message such as `Unable to load function: USER32.dll:GetClipCursor`.

The upstream project documents itself in a text file (`Readme.txt`, and the `Doc`
directory of the binary package, `HXRT.TXT` in particular). The source repository
has no top-level description, which is the reason for this page.

## What this fork changes

The list of additions and fixes, with symptom, change and effect for each, is in
[docs/FORK-CHANGES.md](docs/FORK-CHANGES.md).

## Build

HX's own build needs Open Watcom's `wmake` or `nmake`, JWasm, JWlink and a DOS or
Windows environment. For the loader, a script builds everything on Linux with
nothing but `gcc`, `make` and `git`:

```sh
build-linux/build-dpmild32.sh [WORK_DIR]     # default WORK_DIR: /tmp/hx-build
# result: WORK_DIR/b/ldr/out/DPMILD32.EXE
build-linux/build-dgdi32.sh   [WORK_DIR]
# result: WORK_DIR/dgdi32/out/DGDI32.DLL
build-linux/build-duser32.sh  [WORK_DIR]     # needs wrc of Open Watcom (resources of DUSER32)
# result: WORK_DIR/duser32/out/DUSER32.DLL
build-linux/build-winmm.sh    [WORK_DIR]
# result: WORK_DIR/winmm/out/WINMM.DLL (imports from SB16.DLL declared to the linker)
build-linux/build-msvfw32.sh  [WORK_DIR]
# result: WORK_DIR/msvfw32/out/MSVFW32.DLL
build-linux/build-simple.sh ole32 "DKRNL32.lib,DADVAPI.lib,DUSER32.lib" [WORK_DIR]
# result: WORK_DIR/ole32/out/OLE32.DLL
build-linux/build-simple.sh comctl32 "DKRNL32.lib,DUSER32.lib" [WORK_DIR]
# result: WORK_DIR/comctl32/out/COMCTL32.DLL
build-linux/build-simple.sh version "DKRNL32.lib" [WORK_DIR]
# result: WORK_DIR/version/out/VERSION.DLL
build-linux/build-simple.sh dddraw "DKRNL32.lib,DGDI32.lib,VESA32.lib" [WORK_DIR]
# result: WORK_DIR/dddraw/out/DDDRAW.DLL (same size as the official one when built from the unmodified sources)
build-linux/build-dkrnl32.sh  [WORK_DIR]
# result: WORK_DIR/dkrnl32/out/DKRNL32.DLL
build-linux/build-vesa32.sh   [WORK_DIR]
# result: WORK_DIR/vesa32/out/VESA32.DLL (same size as the official one when built from the unmodified sources)
build-linux/build-sb16.sh     [WORK_DIR]
# result: WORK_DIR/sb16/out/SB16.DLL (same size as the official one when built from the unmodified sources)
```

The script fetches and builds JWasm and JWlink from their own repositories, copies
the sources with lower-case names (JWasm is case-sensitive on Linux), then runs the
same three assemblies and the same link as `Src/DPMILDR/DPMILD32.MAK`. Built from
the unmodified upstream sources, its result is byte-identical to the `DPMILD32.EXE`
of the official HX 2.23 package (the loader did not change between 2.23 and 2.24).

`build-dgdi32.sh` also downloads the import libraries of the official HXDEV package
(SHA-256 checked) and links with JWlink. Its DLL has the same size as the official
one but is not byte-identical (other linker, other order; two builds of the same
sources differ by one byte, a time stamp). It was checked by running programs, not
by comparison: HX's own `GDITEST.EXE` and 45 demos that already worked give the same
images with it as with the official DLL.

The other parts of HX (HDPMI, the other DLLs) are **not** rebuilt by this fork: use
the binaries of the [official packages](https://github.com/Baron-von-Riedesel/HX/releases)
and replace `BIN/DPMILD32.EXE`, `BIN/DGDI32.DLL`, `BIN/DUSER32.DLL`, `BIN/VESA32.DLL`, `BIN/WINMM.DLL`, `BIN/OLE32.DLL`, `BIN/COMCTL32.DLL`, `BIN/VERSION.DLL`, `BIN/DDDRAW.DLL`, `BIN/DKRNL32.DLL` and `BIN/SB16.DLL` with the ones of this fork's releases, and add `BIN/MSVFW32.DLL` (HX has none).

## Use with Bare86

[Bare86](https://github.com/nicolasbauw/bare86) downloads the official HX package on
first use and checks its SHA-256. The fork's `DPMILD32.EXE`, `DGDI32.DLL`, `DUSER32.DLL`, `VESA32.DLL`, `WINMM.DLL`, `OLE32.DLL`, `COMCTL32.DLL`, `VERSION.DLL`, `DDDRAW.DLL`, `DKRNL32.DLL` and `SB16.DLL` replace the official
ones in the same directory; both can be told apart by their SHA-256, given in each
release's notes.

## Relation to upstream

- This fork follows upstream: its changes are small and kept separate.
- Please report bugs of HX itself upstream. Report here only what concerns the
  changes of [this fork](docs/FORK-CHANGES.md).

## Licence

HX is distributed by its author as freeware: the runtime “is freeware and may be
used for any purpose… [and] can be freely distributed with any application”
(`HXRT.TXT`, *Copyright Japheth 1996–2024*). The source files carry their own
notices, kept as they are. This fork adds none of its own restriction: the
changes in this repository are given under the same terms as HX.

## Credits

HX DOS Extender, HDPMI, DPMILD32, DKRNL32 and the rest: **Japheth**
([Baron-von-Riedesel/HX](https://github.com/Baron-von-Riedesel/HX)).
JWasm and JWlink, used to build: Japheth and the Open Watcom contributors.
The change of this fork was written with Claude Code (Anthropic) for Bare86.
