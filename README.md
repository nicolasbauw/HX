# HX DOS Extender — fork with a few loader and GDI fixes

This is a fork of [HX DOS Extender](https://github.com/Baron-von-Riedesel/HX) by
Japheth (Baron-von-Riedesel). All the credit for HX goes to him; this fork only
carries a few fixes needed by [Bare86](https://github.com/nicolasbauw/bare86), a
program that runs DOS programs, and Windows programs through HX, on Linux.

Upstream is based on v2.24 (`198ec32`). Nothing else than what is listed under
[What this fork changes](#what-this-fork-changes) differs from it. Seven binaries
differ from the official HX package (`DPMILD32.EXE`, `DGDI32.DLL`, `DUSER32.DLL`, `VESA32.DLL`, `WINMM.DLL`, `OLE32.DLL`, `QUARTZ.DLL`, `COMCTL32.DLL`, `VERSION.DLL`, `DDDRAW.DLL`, `DKRNL32.DLL`, `MSACM32.DLL`, `COMDLG32.DLL`, `DSOUND.DLL`; `HDPMI32.EXE` and `HDPMI32i.EXE` are patched by Bare86, item 85) and two are added (`MSVFW32.DLL`, `SHLWAPI.DLL`).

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

### 1. DPMILD32 keeps the executable's own header (fixes Petite 2.3 programs)

**Symptom.** Programs compressed with **Petite 2.3** (a Win32 executable packer
of the late 1990s, common among demoscene productions) stop at start-up with the
message box *“This file has been tampered with and MAY BE INFECTED BY A VIRUS!”*.
Programs packed with Petite 2.2 are not affected.

**Cause.** Petite's decompressor checks the header of its own image in memory
before running. The header of such a file is not an ordinary linker header: it
holds the DOS stub, a Rich header, the string `Compressed by Petite, (c) 1998-99
Ian Luck.` and the PE header at its original offset (`e_lfanew`, here `0x11C`).
DPMILD32 did not map that header: it copied the first `0x40` bytes, cleared the
rest of the page, and put its own copy of the PE structures at offset `0x40`
(with, in front of them, its bookkeeping fields at `0x20`–`0x3B`). The checked
bytes were therefore different from the file's.

**Change.** The first `0x600` bytes of the file are now mapped as they are at the
image base. DPMILD32 keeps its own copy of the PE structures (headers, section
table, module name, small heap) at `base + NTOFS` (`NTOFS = 0x600`), instead of
`base + 0x40`; the 45 places that assumed the old offset use the constant. Only
`0x20`–`0x3B` of the header still belong to the loader (this passes the check on
the programs tried). When `e_lfanew` is outside `0x40`–`0x300`, the loader behaves as
before (non-faithful header, `e_lfanew` pointing to its own copy).

The change is in `Src/DPMILDR/PELOAD.ASM`; the diff against upstream v2.24 is
about 140 lines.

**Measured** (under Bare86, see below):

- 50 demos of a collection of 264 Win32 demos showed the message; after the change
  none does (45 of them were run for 14 seconds and photographed; the other 5 did
  not return within the test's time limit). They then reach their own next obstacle, usually a missing API
  function — which is progress, not yet a working demo;
- 45 demos that already worked produce the same images as before;
- HX's own `GDITEST.EXE` draws its window as before.

**Not tested** on real DOS, FreeDOS, or a PC-compatible. The change only uses
standard DOS file calls (`INT 21h`, functions 42h and 3Fh), but it has been run only
under Bare86's emulated PC. Reports from real machines are welcome.

### 2. `SetDIBits` copies the lines it is given (DGDI32)

**Symptom.** Some programs stop with `exception C0000005` in `gdi32.dll`, reading
past the end of a buffer (found with the 64k intro `3s-money`, among a collection of
Win32 demos; two others fault in `gdi32.dll` for other reasons, not fixed here).

**Cause.** `SetDIBits(hdc, hbm, uStartScan, cScanLines, lpvBits, lpbmi, usage)`
receives `cScanLines` lines in `lpvBits`, the first one being scan line
`uStartScan`. DGDI32 ignored `cScanLines` and copied the whole height of the
bitmap, starting at `uStartScan`: a program that sends one line at a time made it
read the memory behind that line.

**Change.** `SrcEmu/DGDI32/DIBITMAP.ASM`: only `cScanLines` lines are copied (clamped
to what is left in the bitmap), to the rows that correspond to `uStartScan`
(counted from the bottom for a bottom-up bitmap). For `uStartScan = 0` and a full
bitmap, the usual call, the copy is the same as before.

`3s-money` goes past this fault with the change. (It then stops later, at a missing
DirectX object: a different problem, not fixed here.)

### 3. `GetDeviceCaps(RASTERCAPS)` declares `StretchBlt` and `StretchDIBits` (DGDI32)

`StretchBlt` and `StretchDIBits` exist (`STRETCH.ASM`; they scale since item 5 below)
but were not declared by `GetDeviceCaps(RASTERCAPS)` (`RC_STRETCHBLT`, `RC_STRETCHDIB`). The launcher of
Half-Life checks them and stops with “Your graphics card does not support a
necessary raster operation”. `SrcEmu/DGDI32/DEVCAPS.ASM` now declares them.

### 4. `StretchDIBits` gives its temporary DC the size and orientation of the bitmap (DGDI32)

`StretchDIBits` built a compatible DC and overrode its bit count, pitch and bits,
but not its width and height, which stayed those of the screen: `BitBlt` then
believed the source to be 800×600 and read past the end of a smaller bitmap
(the 2001 fast intro `WURST!!` crashed in `gdi32.dll`). `SrcEmu/DGDI32/STRETCH.ASM`
now sets width and height from the bitmap header, rounds the pitch to a dword
(DIB lines are dword aligned) and marks a positive-height bitmap as bottom-up (it
was drawn upside down). `WURST!!` runs and shows its picture.

### 5. `StretchBlt` and `StretchDIBits` scale the picture (DGDI32)

Both only copied: a destination rectangle of another size than the source rectangle
showed the source unscaled (the code said “there is no stretch in size implemented
as of yet”). `SrcEmu/DGDI32/STRETCH.ASM` now scales with the nearest neighbour for
`SRCCOPY` and sources of 8, 16, 24 and 32 bits: the source rectangle is resampled
into a temporary bitmap of the size of the destination (cut to the size of the
destination DC), with the orientation of the source, which `BitBlt()` then copies,
so the color conversion stays where it was. Same sizes, other raster operations and
1 and 4 bit sources go to `BitBlt()` as before. `StretchDIBits` now takes the origin of
the source rectangle of a bottom-up DIB at its lower left corner, as Windows does.
No interpolation (`HALFTONE` and `STRETCH_*` modes are ignored). Tested with a 4×4
picture stretched to 160×160 and a 2×2 sub-rectangle (`c/tests/win32/stretch.c` of
[Bare86](https://github.com/nicolasbauw/bare86), test `hx_stretch`).

### 6. The palette read through the DAC ports has the right red (VESA32)

**Symptom.** In an 8 bit mode, `GetSystemPaletteEntries` returned entries whose
red component was the index of the entry (`10  10 252  84`, instead of `84 252 84`),
so that the system palette, which DGDI32 also writes back to the DAC at start-up,
was wrong from index 10 on.

**Cause.** `Src/VESA32/SETPAL.ASM`, `_GetSetVesaPaletteEntries`, the branches that read the
DAC through the ports (taken when the DAC is handled directly, option `bHandleDAC`, or when
the VESA call `4F09h` fails):
the red value read from the port is kept in `bh`, but the entry was completed with
`mov al,bl`, the loop counter (the index). **Change:** `mov al,bh` in both branches
(6 and 8 bit DAC).

### 7. `BitBlt` to an 8 bit screen matches colors in the system palette (DGDI32)

**Symptom.** A 24 or 32 bit bitmap drawn on the 8 bit screen (`BitBlt`,
`StretchBlt`, `StretchDIBits`, `SetDIBitsToDevice`) came out in wrong colors:
pure red black, white dark grey, grey light red, and so on.

**Cause (two things).** (a) The color table `BitBlt` used for the screen was the one of the
DC, which is the stock palette by default: 20 entries, the rest zero. The search for
the nearest color (`_col24to8`, 256 entries) therefore found black or one of
the 20 static colors. (b) That table is a `PALETTEENTRY` table (red, green, blue),
the pixels of a DIB are blue, green, red: red and blue were compared crosswise.

**Change.** `SrcEmu/DGDI32/BITBLT.ASM`: for a screen of 8 bits, the system palette
(`g_syspal`, 256 entries) is used; `BitBlt` tells `_col24to8` (`COLTRANS.ASM`,
variable `g_bPalPE`) that the table is a `PALETTEENTRY` table; DIB color tables of
memory DCs (`RGBQUAD`) are handled as before. Together with item 6, a 4×4 picture with
a red, a green, a blue and a white corner shows pure red, green, blue and white.

### 8. Modal dialog boxes run (DUSER32)

**Symptom.** A program that opens a dialog box (`DialogBoxParam`, `DialogBoxIndirectParam`:
the “run in full screen?” or options box of a demo, a launcher) stopped on a grey box saying
`DialogBoxParam(41) called`, the function being a stub.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: there is still no dialog manager (no control is created), but the
dialog is a real, hidden window of the class `HXDlg` (so that `SendMessage(hDlg, WM_SETICON, ...)`,
`GetWindowRect(hDlg)` and the like work: an opaque handle made programs jump to address 0x13), and the dialog
procedure gets what a user who presses Enter would produce: `WM_INITDIALOG` (with the initialization parameter),
then `WM_COMMAND` with the id of the **default push button** of the template (`BS_DEFPUSHBUTTON`: the “Start”
or “Run” button of a demo's setup box, whose id is rarely `IDOK`; `DLGTEMPLATE` and `DLGTEMPLATEEX` are read,
from the resource or the indirect template), then `IDOK`, `IDCANCEL` and `WM_CLOSE`, until it calls `EndDialog`;
the dialog function returns the value passed to `EndDialog` (1, `IDOK`, if the procedure never ends the dialog,
so that nothing stays blocked). `EndDialog` works, with nested dialogs. The check state set by `CheckDlgButton`,
`CheckRadioButton` or `BM_SETCHECK` is kept per dialog, so `IsDlgButtonChecked` and `BM_GETCHECK` read back the
defaults the procedure chose. **Modeless** dialogs (`CreateDialogParamA`, `CreateDialogIndirectParamA`, which
returned NULL) get the same hidden window and `WM_INITDIALOG`, and the `WM_COMMAND` of the default button is
posted to the window, so the program's message loop delivers it. `GetDlgItem` still returns 0, and procedures
that need real controls (list or combo box contents) will not do much. Found with the setup boxes of the demos
`houston` (FMOD, “Start”) and `mindstam` (BASS, modeless, “Run”). Tested with `c/tests/win32/dialog.c` of
[Bare86](https://github.com/nicolasbauw/bare86) (test `hx_dialog`): OK, cancel only, close only, never ends,
nested, message to the own window, default button, check states, modeless dialog.

### 9. `MSVFW32.DLL`, the DrawDib functions of Video for Windows (new DLL)

**Symptom.** Some demos load `MSVFW32.DLL` and call `DrawDibOpen`/`DrawDibDraw` through `GetProcAddress`.
HX has no such DLL: `LoadLibrary` fails, the function pointer stays NULL, and the call jumps to
address 0, where the interrupt vector table is executed as code until the first invalid
instruction (the exception is reported at address `0x13`).

**Change.** New `SrcEmu/MSVFW32/MSVFW32.ASM`: `DrawDibOpen`, `DrawDibClose`, `DrawDibBegin`, `DrawDibEnd`,
`DrawDibDraw`, `DrawDibGetPalette`, `DrawDibSetPalette`, `DrawDibRealize`, `DrawDibChangePalette`, `DrawDibStart`,
`DrawDibStop`, `DrawDibTime`, `DrawDibProfileDisplay`, `DrawDibGetBuffer`. `DrawDibDraw` draws through
`StretchDIBits` (which scales, item 5): sizes of -1 mean the size of the bitmap, `lpBits` may be NULL (the
bits follow the header and the color table), and the origin of the source rectangle is its upper left corner,
as documented (`StretchDIBits` counts from the lower left corner of a bottom-up bitmap: converted). The
other functions only keep a program that asks for a handle going. The compression functions (`IC...`), video
capture and AVI are **not** provided. Tested with `c/tests/win32/drawdib.c` of
[Bare86](https://github.com/nicolasbauw/bare86) (test `hx_drawdib`); the 64k intro `cashcow` runs with it.

### 10. `DefWindowProc` recovers a device context cut to 16 bits (DUSER32)

**Symptom.** Some demos crashed in `gdi32.dll` (`exception C0000005`, access to `F0000140`) as soon as their window
had to be erased (`haetten`, `yxskaft`, `obs_dp`).

**Cause.** The window procedure of these programs cuts `wParam` to 16 bits (`and eax,0FFFFh`) before passing it
to `DefWindowProc`: a habit of Win16 and Windows 9x code, where GDI handles fit in 16 bits. For `WM_ERASEBKGND`
`wParam` is the device context, and in HX a handle is the 32 bit address of an object: `DefWindowProc` got
`0x30` instead of `0x00AB0030` and `PatBlt` read the object at address `0x30`.

**Change.** `SrcEmu/DUSER32/DCStuff.ASM`: `GetDC` keeps the last eight device contexts it gave out;
`_RecoverDC` returns the whole handle for a value below `0x10000` that is the low word of one of them. Used by
`DefWindowProc` for `WM_ERASEBKGND`. Any other handle cut to 16 bits is still not recovered. Tested with
`c/tests/win32/erase16.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_erase16`).

### 11. Small missing functions (DUSER32, DGDI32, WINMM)

Programs that import these functions by name did not start (“Unable to load function”, “import not
found”) or stopped when they called a function pointer that was NULL. Found by comparing the imports of 264 Win32 demos with the
exports of the HX DLLs. Most of them have nothing to do in HX (there are no scroll bars, no caret, no MDI windows, no joystick):
they return what a program that does not care expects.

- **DUSER32** (`GetClipCursor` in `CURSOR.ASM`, the others in the new `Extras.asm`): `GetClipCursor` returns the rectangle
  set by `ClipCursor`, or the screen; `FrameRect` draws a one pixel frame in the color of a brush; `GetDCEx` is `GetDC`;
  `HideCaret`, `ShowCaret`, `ExcludeUpdateRgn`, `SetScrollInfo`, `GetScrollInfo`, `GetScrollPos`, `GetScrollRange`,
  `ShowScrollBar`, `EnableScrollBar`, `DrawEdge`, `DrawFrameControl` (nothing is drawn),
  `SetMessageQueue`, `InsertMenuItemA`, `TranslateMDISysAccel`, `ActivateKeyboardLayout` (US English),
  `BeginDeferWindowPos`/`DeferWindowPos`/`EndDeferWindowPos` (the windows are moved at once);
  `DefDlgProcA`, `DefMDIChildProcA`, `DefFrameProcA` call `DefWindowProcA` (`CheckRadioButton` and
  `CreateDialogIndirectParamA`: see item 8).
- **DGDI32** (new `Extras.asm`): `GetBrushOrgEx`/`SetBrushOrgEx` (the origin is always 0,0), `CreatePenIndirect`
  (through `CreatePen`), `GetBkMode`.
- **WINMM**: `joySetThreshold`, `joyGetThreshold` (no joystick: `MMSYSERR_NODRIVER`, like the other `joy` functions),
  `joyConfigChanged`, `waveOutSetPlaybackRate`, `waveOutGetPlaybackRate` (`MMSYSERR_NOTSUPPORTED`), `timeGetSystemTime`.

- **DGDI32**, imported by demos that failed to load without them: `GetStretchBltMode` (the mode set by `SetStretchBltMode`),
  `CreateHatchBrush` (a solid brush of the hatch color), `CreateDIBPatternBrushPt` (a solid grey brush) and `CreateRoundRectRgn`
  (a rectangular region): patterns and rounded corners are not implemented, the programs just keep running.
- **WINMM**: `PlaySoundA` (file names and memory images like `sndPlaySoundA`; system sound aliases and resources report success without
  playing anything).
- **OLE32** (rebuilt by `build-linux/build-simple.sh`): `IsEqualGUID`, `CoBuildVersion` (23.700).
- **COMCTL32** (rebuilt by `build-linux/build-simple.sh`): `InitCommonControlsEx` (ordinal 81, returns TRUE).

Tested with `c/tests/win32/smallfuncs.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_smallfuncs`), which imports
them by name (OLE32 and COMCTL32 by `GetProcAddress`). Not done: the image lists of COMCTL32 (`ImageList_*`, needed by the programs
that use MFC), `EnumFontsA`.

### 12. Padding after the last relocation block no longer hangs the loader (DPMILD32)

**Symptom.** Programs whose DLL is packed by UPX (`fmod.dll` of the demos `houston`, `backthen`, `avd`; some packed
executables loaded at another base) hung at start, in a loop of the loader.

**Cause.** The base relocation directory of these files is 2 bytes longer than its blocks (padding after the last
block). `DoFixups` read the padding and what follows as a block of size 0: the remaining size never decreased.

**Change.** `Src/DPMILDR/PELOAD.ASM`, `DoFixups`: a block smaller than its header, or a remainder too small for a
header, ends the table, as in Windows.

### 13. `VERSION.DLL` reads version resources

**Symptom.** Programs that ship Intel's JPEG library (`ijl11.dll`, `ijl10.dll`: about ten demos) stopped at once with
`ijl11.dll: dll init failed`.

**Cause.** The `DllMain` of the library reads its own version resource (`GetModuleFileName`, `GetFileVersionInfoSizeA`,
`GetFileVersionInfoA`, `VerQueryValueA("\")`, `VerQueryValueA("\StringFileInfo\040904B0\ProductVersion")`) and fails the
load if one of them fails: `VerQueryValueA` and `VerQueryValueW` were stubs returning 0, and the other two loaded the file
again with `LoadLibrary` while the DLL was being initialized.

**Change.** `SrcEmu/VERSION/STUBS.ASM`: `GetFileVersionInfoSizeA` and `GetFileVersionInfoA` use the module itself when it is
loaded (`GetModuleHandle`), else load it as before; as in Windows, the size returned leaves room for ANSI copies of the
strings, marked by the signature `FE2X` after the resource. `VerQueryValueA/W` walk the `VS_VERSIONINFO` tree (keys
compared without case): `\` gives the `VS_FIXEDFILEINFO`, `\VarFileInfo\Translation` the binary value, and string
values are returned as such by the W function and converted to ANSI by the A function (in the room after the resource,
or in place if the caller's buffer has none). Tested with `c/tests/win32/version.c` of
[Bare86](https://github.com/nicolasbauw/bare86) (test `hx_version`).

### 14. Window hooks and dialog controls (DUSER32)

**Symptom.** Programs built with MFC stopped at once: “abnormal program termination” (a `CMemoryException` thrown by
`AfxHookWindowCreate`) or, once past that, “An unsupported operation was attempted” (`DDX_` functions of a dialog that
finds no control). Other programs said “could not set window hook”.

**Change.** `SrcEmu/DUSER32/WINHOOK.ASM`: `SetWindowsHookExA` keeps the hooks in a table (16 entries) and returns a handle,
`UnhookWindowsHookEx` removes one, `CallNextHookEx` calls the next older hook of the same type. Only `WH_CBT` hooks are
called: `CreateWindowExA` (`WINDOWS.ASM`) calls the newest one with `HCBT_CREATEWND` (window, `CBT_CREATEWND` with the
`CREATESTRUCT`) before `WM_CREATE`, which is where MFC attaches its `CWnd` and subclasses the window; a non-zero result
destroys the window. The other hooks (keyboard, message filters...) are accepted and never called.
`SrcEmu/DUSER32/Dlgbox.asm`: each item of a dialog template becomes a hidden child window of the class `HXCtl` (style,
id, text), so `GetDlgItem` and `GetDlgCtrlID` work; the window keeps its text (`WM_SETTEXT`, `WM_GETTEXT`), its check state
(`BM_SETCHECK`, `BM_GETCHECK`, also used by `CheckDlgButton`...), the strings, item data and selection of a combo or list
box (`CB_`/`LB_` `ADDSTRING`, `INSERTSTRING` (appended), `GETCOUNT`, `SETCURSEL`, `GETCURSEL`, `GETLBTEXT`, `GETTEXT`,
`SETITEMDATA`, `GETITEMDATA`, `FINDSTRING(EXACT)` (whole strings), `SELECTSTRING`, `RESETCONTENT`) and the position of a
trackbar (`TBM_SETPOS`, `TBM_GETPOS`). Nothing is drawn. Tested with `c/tests/win32/dialog.c` of
[Bare86](https://github.com/nicolasbauw/bare86) (test `hx_dialog`); the MFC demos `moments` and `mosaik` start.

### 15. `TextOutA` stays inside the bitmap and draws bottom-up bitmaps the right way up (DGDI32)

**Symptom.** The demo `flush` crashed in `gdi32.dll` (`exception C0000005`, `TextOutA`), and text drawn into a bottom-up
bitmap (a DIB section of positive height, the usual case) came out upside down, at the bottom.

**Cause.** `TextOutA` computed the address of the text from the coordinates (with unsigned multiplications) and wrote every
pixel without any bound; rows were taken from the start of the bits downwards even for a bottom-up bitmap.

**Change.** `SrcEmu/DGDI32/TEXTOUT.ASM`: signed coordinates; for a bottom-up memory bitmap, row `y` is `height - 1 - y` rows
above the bits and the text goes up in memory; a pixel outside the surface (from its origin to `pitch × height`) is not
written. Pixels beyond the right edge of a row still wrap into the next row (no horizontal clipping yet). Tested with
`c/tests/win32/textout.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_textout`).

### 16. DirectDraw describes display modes as Windows does (DDDRAW)

**Symptom.** Programs built with OpenPTC (about ten demos) stopped with “unsupported bits per pixel” as soon as they set up
the display.

**Cause.** `EnumDisplayModes` and `GetDisplayMode` (`FillDDSD`) described the 8 bit modes as `DDPF_RGB` without
`DDPF_PALETTEINDEXED8`, and the 5-5-5 modes of the VESA card with `dwRGBBitCount = 15`, a value DirectDraw never reports
(Windows reports them as 16 bits with 5-5-5 masks). Surfaces also kept 15 bits, and the sizes computed from it were short.

**Change.** `SrcEmu/DDDRAW/DDOBJECT.ASM` (`FillDDSD`): 8 bit modes get `DDPF_PALETTEINDEXED8`, 15 bit modes are reported as
16 bits with their masks; `SrcEmu/DDDRAW/SURFACE.ASM` (`SetPixelFormat`): the same for surfaces. Tested with
`c/tests/win32/ddmodes.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_ddmodes`).

### 17. Palette entries, `GetBitmapBits` and `MulDiv` (DGDI32, DKRNL32)

**Symptoms.** Demos looped forever in HX's exception handling (`scwarzbild`, `plastorama2000`, `lunix-leitmotiv`), or
stopped on a division error.

**Causes and changes.**
- `GetSystemPaletteEntries` and `GetPaletteEntries` (`SrcEmu/DGDI32/PALETTE.ASM`) wrote entry `i` to `lppe[i]` instead of
  `lppe[i - iStart]`: asking for 7 entries from 249 wrote 1 KB past the caller's buffer, over its return address. Fixed.
- `GetBitmapBits` (`SrcEmu/DGDI32/BITMAP2.ASM`) divided the buffer size by the scan line size with `cdq`/`div`: a negative
  size raised a division error. A negative size now counts as its absolute value (as Wine does), the division is unsigned
  and a zero scan line size gives 0.
- `MulDiv` (`SrcEmu/DKRNL32/MULDIV.ASM`) used unsigned `mul`/`div`: wrong signs, no rounding, and a division error when the
  result did not fit. Now as in Windows: signed, rounded to the nearest (halves away from zero), -1 when the divisor is 0 or
  the result does not fit. Tested with `c/tests/win32/muldiv.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test
  `hx_muldiv`).

DKRNL32 is built by the new `build-linux/build-dkrnl32.sh` (the "SBEMU" variant of `HX\BIN`, `PE HX` format; all the modules
are linked, so it is 1 KB larger than the official one, which comes from a static library).

### 18. Standard control classes and display settings (DUSER32)

**Symptom.** Demos that build their setup window themselves (`CreateWindowEx("BUTTON", ...)`, combo boxes...) showed an
empty window and waited forever; others refused every mode (“800x600:32@60: This fullscreen mode is not supported”).

**Cause.** HX registers no standard control class, so `CreateWindowEx` failed for every control; `EnumDisplaySettings` gave
no refresh rate and reported the 5-5-5 modes as 15 bits.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm` (`_StdClass`, called by `CreateWindowExA`): `BUTTON`, `STATIC`, `EDIT`, `COMBOBOX`,
`LISTBOX`, `SCROLLBAR` and a few common controls (`msctls_trackbar32`...) are registered on first use with the window
procedure of the dialog controls (item 14: text, check state, combo and list box contents; nothing is drawn). A push button
created with `BS_DEFPUSHBUTTON` posts its own click (`WM_COMMAND`, `BN_CLICKED`) to its parent, as the default button of a
dialog is pressed (item 8): the setup window starts the demo with its defaults. `SrcEmu/DUSER32/dispres.asm`:
`EnumDisplaySettings` reports 60 Hz (`DM_DISPLAYFREQUENCY`) and 5-5-5 modes as 16 bits. Tested with
`c/tests/win32/stdctl.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_stdctl`); the demo `232` runs.
Dialogs (`Dlgbox.asm`) now have the window extra bytes of Windows dialogs (`DLGWINDOWEXTRA`: `DWL_MSGRESULT`, `DWL_DLGPROC`,
`DWL_USER`, which dialog procedures use; HX's state moved after them), and the hidden window of a modal dialog is no longer
freed when the dialog ends (it is detached from the dialog and left to `DefWindowProc`): programs that keep `hDlg` and use it
after `DialogBox` returns read freed memory otherwise.

### 19. Setup dialogs without a default button, activation, icons (DUSER32); PolyPolygon, RoundRect (DGDI32)

**Symptom.** Some demos quit within a second without a word: their setup dialog has no default button (“Begin Wire”,
“Nah”), so IDOK is ignored and the IDCANCEL sent next (item 8) quits; past the dialog, others stop on an MFC error box
(“CWnd->SetIcon::SetClassLong()”), wait forever for `WM_ACTIVATEAPP`, or find no `PolyPolygon`/`RoundRect` in GDI32.

**Cause.** `DialogBox` only knew the `BS_DEFPUSHBUTTON` of the template; the hidden window of an ended modal dialog
stayed visible and active, so the next window shown never got `WM_ACTIVATEAPP`; `LoadIcon` always failed
(`CreateIconFromResource` was a stub, there are no system icons) and `Get/SetClassLong` ignored `GCL_HICON`, so the
previous icon read back as 0; DGDI32 had no `PolyPolygon` nor `RoundRect` and `PolyPolyline` was a stub.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: when the template has no default button and IDOK does not end the dialog, the
first plain push button (other than IDOK, IDCANCEL and -1) is sent before IDCANCEL, as the user would click it; the
window of a modal dialog is hidden when it ends (as `EndDialog` does). `WINDOWS.ASM` (`SetActiveWindow`): a top-level
window activated after a hidden one gets `WM_ACTIVATEAPP(TRUE)`. `ICON.ASM`: an icon “handle” is the address of its
resource data (icons are never drawn: `DrawIcon` does nothing), a system icon (`IDI_xxx`) is its own id, `CopyIcon` and
`DestroyIcon` succeed, `SizeofResource` gets the right resource handle. `WNDCLASS.ASM`: `GCL_HICON` and `GCL_HICONSM`.
`SrcEmu/DGDI32/LINE.ASM`: `PolyPolygon` and `PolyPolyline` draw one `Polygon`/`Polyline` per figure (each polygon is
filled on its own, not their union with the fill mode), `RoundRect` draws a rectangle (no rounded corners). Tested with
`c/tests/win32/dialog.c` and `smallfuncs.c` of [Bare86](https://github.com/nicolasbauw/bare86) (tests `hx_dialog`,
`hx_smallfuncs`); the demos `wireworld` and `trx-elec` run.

### 20. CreateBitmapIndirect, bitmap height, fonts without font resources (DGDI32)

**Symptom.** A 64k intro (`addlib`) did not start (`CreateBitmapIndirect` missing), then stopped on “Out Of Memory !”.

**Cause.** DGDI32 had no `CreateBitmapIndirect`; `GetObject` gave a bitmap's height with the sign of HX's top-down
bitmaps (negative), so `bmWidthBytes * bmHeight` asked for a negative size; `CreateFontIndirect` failed whenever no font
resource is loaded (the usual case under DOS: only the OEM fixed font, built from INT 43h, exists).

**Change.** `SrcEmu/DGDI32/BITMAP2.ASM`: `CreateBitmapIndirect` (`CreateBitmap` with the fields of the `BITMAP`).
`OBJECT.ASM` (`GetObjectA`): `bmHeight` is positive, as on Windows. `FONT.ASM` (`CreateFontIndirectA`): when no font
resource matches, the font uses the OEM fixed font (Windows maps any request to the closest font). Tested with
`c/tests/win32/smallfuncs.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_smallfuncs`); `addlib` runs.

### 21. GetRandomRgn (DGDI32); simulated clicks carry the button's handle (DUSER32)

**Symptom.** The DirectDraw of [wine9x](https://github.com/JHRobotics/wine9x) (WineD3D for Windows 9x, which brings
Direct3D 1–9 over OpenGL) did not load under HX; past it, the setup dialog of a Direct3D 7 demo (`preampli`) never closed.

**Cause.** DGDI32 had no `GetRandomRgn`, which Wine's DirectDraw imports (clipper). The buttons of a dialog “clicked” by
DUSER32 (item 8, item 19) were sent as `WM_COMMAND` with `lParam` 0, while a real click (`BN_CLICKED`) carries the
handle of the button; some dialog procedures ignore `WM_COMMAND` without it.

**Change.** `SrcEmu/DGDI32/REGION.ASM`: `GetRandomRgn` gives the clipping rectangle of the DC in screen coordinates
(from the position of the DC's origin in the frame buffer). `SrcEmu/DUSER32/Dlgbox.asm`: `_DlgClick` sends
`WM_COMMAND` with `GetDlgItem(hDlg, id)` in `lParam`, for modal and modeless dialogs. Tested with `c/tests/win32/dialog.c`
and `smallfuncs.c` of [Bare86](https://github.com/nicolasbauw/bare86) (tests `hx_dialog`, `hx_smallfuncs`); with wine9x,
`preampli` and other Direct3D demos run.

### 22. _hread/_hwrite (DKRNL32); DrawTextW, TrackPopupMenuEx (DUSER32)

**Symptom.** Direct3D demos quit at once, their import loader reporting `_hread` (KERNEL32), `DrawTextW` or
`TrackPopupMenuEx` (USER32) as missing.

**Cause.** `build-linux/build-dkrnl32.sh` dropped the aliases of `DKRNL32.RSP` (`_hread=_lread`, `_hwrite=_lwrite`), which
HX's own DKRNL32 exports; DUSER32 had no `DrawTextW` nor `TrackPopupMenuEx`.

**Change.** The build script exports an alias with the symbol of its target. `SrcEmu/DUSER32/WINDOWSW.ASM`: `DrawTextW`
(`DrawTextA` on the converted string); `Menu.asm`: `TrackPopupMenuEx`, a stub like `TrackPopupMenu`. Tested with
`c/tests/win32/smallfuncs.c` of [Bare86](https://github.com/nicolasbauw/bare86) (test `hx_smallfuncs`).

### 23. DirectSound: play cursor at the end of the buffer, slack after the buffer (DSOUND)

**Symptom.** Demos using FMOD crash in `fmod.dll` (`C0000005`, a read just past a page), at a time that varies from run to
run (`only_kings_and_better`, `silents-wc_promo`).

**Cause.** `GetCurrentPosition` reduced the position modulo the buffer length with `>` instead of `>=`, so a cursor equal
to the length could be returned; and FMOD's mixer reads 80h bytes past the area it mixes, which Windows tolerates but
which faults on a buffer allocated to the exact size, page-aligned at its end.

**Change.** `SrcEmu/DSOUND/DSBUFFER.ASM`: cursors in `[0, length)`; one more committed page after each secondary buffer.
`build-linux/build-simple.sh` takes JWlink `import` directives from `build-linux/imports-NAME.txt` (HXDEV has no import
library for WINMM, which DSOUND imports): `build-linux/build-simple.sh dsound DKRNL32.lib`.

### 24. WM_PAINT again while the window stays invalid (DUSER32)

**Symptom.** A Direct3D demo (`neveragain`, Ukonx 2000) shows its first frame, then moves on by one frame per key press.

**Cause.** Its main loop calls `GetMessage`, `DispatchMessage`, then draws a frame; its window procedure answers
`WM_PAINT` without `BeginPaint` nor `DefWindowProc`. Windows generates `WM_PAINT` for as long as the update region is not
validated, so `GetMessage` never blocks; DUSER32 posted `WM_PAINT` once per invalidation, and `GetMessage` waited.

**Change.** `SrcEmu/DUSER32/Message.asm`: after a dispatched `WM_PAINT`, if the window is still invalid, `GetMessage`
returns `WM_PAINT` for it again when its queue is empty (lowest priority, as on Windows). `PeekMessage` does not:
reposting it for `PeekMessage` too starved the `PeekMessage` loops of other demos (`whiskey`, `taste`, `yxskaft`).
Tested under [Bare86](https://github.com/nicolasbauw/bare86) with these demos.

### 25. File mapping moves the program's file pointer (DKRNL32)

**Symptom.** A Direct3D demo (Orion's "Purple") stops with an unhandled exception at start, after looking for `bass.dll`
in the folders of its `.pak` file.

**Cause.** `MapViewOfFileEx` emulates the mapping by reading the file through the mapping object's handle, a DOS
duplicate of the program's own: the two share the file pointer, which ends at the end of the file. The program then
reads the header of the same file with `ReadFile` and gets 0 bytes; Windows leaves the pointer alone.

**Change.** `SrcEmu/DKRNL32/FILEMAPP.ASM`: the file pointer is saved and restored around the read of `MapViewOfFileEx`
and the write of a flush.

### 26. FindResource with an unreadable name (DKRNL32)

**Symptom.** The same demo then faults inside DKRNL32 (`ScanResDir`) with a pointer `FFFF8164h`.

**Cause.** A resource name above `FFFFh` is taken for a string and read; the program passes a value that is neither an
identifier nor a readable string. Windows returns "not found".

**Change.** `SrcEmu/DKRNL32/FINDRES.ASM`: an unreadable name is not found (`IsBadReadPtr`).

### 27. Video for Windows: compression manager, mixer, AVI files (MSVFW32, WINMM, AVIFIL32)

**Symptom.** Programs do not start, their import loader reporting `ICImageDecompress` (MSVFW32, imported by Microsoft's
`d3drm.dll`, Direct3D retained mode), `mixerGetID` (WINMM) or `AVIFIL32.dll` as missing (MADNESS by Orion, Takeover 99,
which records an AVI on request; "Purple", which calls `AVIFileExit`).

**Change.** `SrcEmu/MSVFW32/MSVFW32.ASM`: the `IC…` functions of a system without any compressor. `SrcEmu/WINMM/MIXER.ASM`:
`mixerGetID`, `mixerMessage` (no mixer device). `SrcEmu/AVIFIL32/` (new DLL, `build-linux/build-simple.sh avifil32
DKRNL32.lib`): the AVI file functions without AVI support (opening a file fails, the rest answers `AVIERR_UNSUPPORTED`).
With Microsoft's `d3drm.dll` and `d3dxof.dll` (DirectX 7a) over wine9x's DirectDraw, the retained mode demos
`radiance` and `spacemess` run.

### 28. BitBlt between 5-6-5 and 5-5-5 pixels (DGDI32)

**Symptom.** MADNESS (Orion, Takeover 99) shows its textures with wrong colours.

**Cause.** The demo draws each texture with GDI into the DC of a DirectDraw system-memory surface of format 5-5-5 (a
16-bit DIB section with a `7C00h` red mask), from a bitmap compatible with the 5-6-5 screen. `BitBlt` copied the 16-bit
pixels as they were; Windows converts them. A 16-bit DIB with `BI_RGB` is 5-5-5 as well.

**Change.** `SrcEmu/DGDI32/BITBLT.ASM`: `_is555` tells a 5-5-5 DC (15 bits, or a 16-bit DIB with `BI_RGB` or a `7C00h`
red mask) from a 5-6-5 one; `BitBlt` then converts 5-6-5 ↔ 5-5-5, and 8/24/32 bits to 5-5-5, 5-5-5 to 24/32 bits.

### 29. GetDeviceCaps: HORZSIZE, VERTSIZE and ASPECT* (DGDI32)

**Symptom.** iXalance (`IXALANCE.EXE`, the player of the `.IXA` demos) dies with a division error (`dkrnl32: exception 0`)
as soon as it starts.

**Cause.** It divides `GetDeviceCaps(hdc, HORZRES)` by `GetDeviceCaps(hdc, HORZSIZE)`; `GetDeviceCaps` answered 0 for the
physical size of the display.

**Change.** `SrcEmu/DGDI32/DEVCAPS.ASM`: `HORZSIZE` and `VERTSIZE` are the size in millimetres at the 120 dpi already
given for `LOGPIXELSX/Y`; `ASPECTX`, `ASPECTY` and `ASPECTXY` are 1 (square pixels).

### 30. waveOut: no more than the free space copied to the DMA buffer (SB16)

**Symptom.** FUSED (Raw Arts, Assembly '97; MIDAS 0.6 playing through `waveOut`) either stays on its "loading" screen
or jumps at once to its end scroller and quits after about 9 seconds; the sound is garbled or silent.

**Cause.** `SndFillDMABuffer`, called by each `waveOutWrite`, always copied a full DMA part (8 KB at 44.1 kHz, 16-bit
stereo) as soon as some space was free, even when less than a part was. The copy overwrote the sound still playing and
`g_dwDmaFree`, unsigned, went below 0: from then on every buffer was copied as soon as it was written and marked
`WHDR_DONE` at once. MIDAS, which mixes while a buffer is done, mixed without ever sleeping, as fast as the CPU allowed:
the music and the demo's syncs ran far ahead, and the mixing thread held MIDAS's critical section that the main thread
waited for.

**Change.** `Src/SB16/SNDBLAST.ASM`: `SndFillDMABuffer` copies at most `g_dwDmaFree` bytes. SB16.DLL is built by
`build-linux/build-sb16.sh` (same size as the official DLL when built from the unmodified sources).

### 31. UpdateWindow sends no WM_PAINT to an invisible window (DUSER32)

**Symptom.** NoExit (Takeover 99) crashed inside its `WM_PAINT` handler before showing its launcher window: the handler
used a DirectDraw object that the program creates only after the window is shown.

**Cause.** `UpdateWindow` sent `WM_PAINT` whenever the window's update flag was set, and that flag is set as soon as the
window is created. Windows has no update region for an invisible window and sends nothing.

**Change.** `SrcEmu/DUSER32/WINDOWS.ASM`: `UpdateWindow` sends `WM_PAINT` only to a window with `WS_VISIBLE`. Checked on 94
Win32 demos that had at least 5 scenes: 92 give as many images as before, the 2 others are identical with the old DLL.

### 32. DirectDraw surfaces without DDSD_CAPS, or in memory supplied by the program (DDDRAW)

**Symptom.** 3hurry (Abort 99) stopped with `CreateSurface (buffer) - DDERR_OUTOFMEMORY`; once past that, it showed a
black screen.

**Cause.** The program describes its off-screen buffer with `DDSD_PITCH`, `DDSD_LPSURFACE`, width, height and pixel format,
but not `DDSD_CAPS` in `dwFlags` (it fills `ddsCaps` anyway); `Create@DDSurface` rejected such a description, while
DirectDraw on Windows accepts it. And `DDSD_LPSURFACE` (DirectDraw 4: the memory is the program's own) was ignored: HX
allocated a buffer of its own, which the program never drew into.

**Change.** `SrcEmu/DDDRAW/SURFACE.ASM` (`Create@DDSurface`): `DDSD_CAPS` is no longer required; with `DDSD_LPSURFACE` and a
non-null `lpSurface` the surface uses that memory (not flagged as allocated, so it is never freed by HX). Checked on 31 of the
94 Win32 demos above (one in three): same images as before.

### 33. DirectX 8 entry points of DSOUND, and DINPUT8.DLL (DSOUND, DINPUT8)

**Symptom.** Programs written for DirectX 8 stopped at start-up with `import not found: 0000000B` / `Unable to load ordinal:
7 (DSOUND.dll)` (farbrausch's fr-008, Kassiopeia), or `DINPUT8.dll: cannot load PE file` (fr-020, adrenalin).

**Cause.** `DSOUND.DLL` exported only five of the DirectSound ordinals; DirectX 8 programs import `DirectSoundCreate8` (11),
`DirectSoundCaptureEnumerateA` (7)... by ordinal. There was no `DINPUT8.DLL` at all.

**Change.** `SrcEmu/DSOUND`: `DirectSoundEnumerateW` (3), `DirectSoundCaptureEnumerateA` (7), `DirectSoundCaptureEnumerateW` (8),
`DirectSoundCreate8` (11, same object as `DirectSoundCreate`), `DirectSoundCaptureCreate8` (12). New `SrcEmu/DINPUT8`:
`DirectInput8Create` hands out the DirectInput 7 object of `DINPUT.DLL` (the first methods of IDirectInput8 and of its devices
are those of version 7: keyboard and mouse work). Checked: fr-008 and Kassiopeia now run; adrenalin loads (black screen: OpenGL
extensions); fr-020 goes on to `OLEPRO32.DLL` (missing OLE32 imports).

### 34. `GetMessageA` returns exactly TRUE (DUSER32)

**Symptom.** Some programs quit at once without an image after setting the display mode (Trax 2K's tac2: `SetDisplayMode`,
then `DirectDraw::Release` and exit), or stayed on a black screen.

**Cause.** `GetMessageA` returned the message number minus `WM_QUIT`: non-zero for any message but `WM_QUIT`, as documented,
but negative for messages below 12h (`WM_PAINT` gives -3) and never 1. Windows returns exactly 1; tac2 loops while
`GetMessage(...) == 1`, and the common `while (GetMessage(...) > 0)` stops on the first `WM_PAINT` as well.

**Change.** `SrcEmu/DUSER32/Message.asm` (`GetMessageA`, hence `GetMessageW`): 1 for any message but `WM_QUIT`, 0 for `WM_QUIT`.
Checked: tac2 (both versions), cdx_zelig, 05-dmz_alphab and Kasparov (Elitegroup) now get further or run; same images as
before on 30 Win32 demos that already worked and on 22 that still fail.

### 35. Module headers stay writable (DKRNL32)

**Symptom.** A program using a packed `BASS.DLL` (MDR's New Light demo) died at start-up with `exception C0000005` at
`kernel32.dll+2BB2`, then a page fault in DPMILD32, both writing into the DLL's PE header.

**Cause.** The packer's stub makes the DLL's header page read-only with `VirtualProtect`. HX then writes into that header:
`DisableThreadLibraryCalls` keeps its flag in `DllCharacteristics`, and the loader updates the header too. Windows never
writes there, so the program works on Windows. `VirtualProtect` already kept the application's own header writable, but not
those of DLLs.

**Change.** `SrcEmu/DKRNL32/VPROTECT.ASM`: a read-only request that covers a page starting with a valid `MZ`/`PE` header
leaves that page alone (the rest of the range is protected as asked). Checked: the MDR demo runs; same images as before on
30 Win32 demos.

### 36. Dialogs: destroyed modal dialogs end, buttonless modeless dialogs stay (DUSER32)

**Symptom.** Mutant Pouletz 2 (LTP4) crashed in `GetDlgItem` right after its setup dialog; oror's Faded quit at once.

**Cause.** The dialog procedure of Mutant Pouletz 2 destroys its own window (instead of `EndDialog`) and starts the demo
from there; the dialog was not seen as ended (`WM_NCDESTROY`, the message checked, is never sent by HX) and DUSER32 went on
"clicking" the buttons of a freed window. Faded's MFC dialog is a splash screen holding only a bitmap: the click on its
default button posted by DUSER32 closed it, and the program with it.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: a modal dialog whose window gets `WM_DESTROY` has ended, as on Windows; no default
click is posted to a modeless dialog whose template has no push button. Checked: Mutant Pouletz 2 runs; Faded stays on its
splash screen (it waits for a mouse click); same images as before on 30 Win32 demos and on 80 that still fail.

### 37. DirectDraw tells Bare86 when it refuses an interface (DDDRAW)

**Purpose.** Bare86 serves wine9x's DirectDraw, which also gives Direct3D 1 to 7, to programs that ask for Direct3D; it
looked for the Direct3D interface IDs in the executable, and missed packed ones (UPX and others), which then ran with HX's
DirectDraw and showed nothing.

**Change.** `SrcEmu/DDDRAW/DDOBJECT.ASM`: when `QueryInterface` refuses an interface, it writes 1 to port `0E4h` with `ESI`
pointing to the requested IID. Bare86 (`--ddraw auto`, its default) restarts a program that asks for Direct3D this way with
wine9x's DirectDraw and remembers it; on another host the port write is ignored. Checked: genesis (Mekka 2000, packed)
restarts and shows its 3D scenes; no restart and the same results as before on 142 Win32 demos that work.

### 38. DirectInput: relative mouse axes give the motion since the last call (DINPUT)

**Symptom.** amuQ's Evolution (Assembly 99) stays on its DSYS2 setup screen: the cursor it draws itself runs off the
screen as soon as the mouse moves, and "Launch the demo" cannot be clicked.

**Cause.** With relative axes (`DIDF_RELAXIS`), `GetDeviceState` returned the last difference of the mouse position, again
and again until the next mouse event; on Windows it returns the motion since the previous call.

**Change.** `SrcEmu/DINPUT/DINPDEV.ASM`: the mouse event procedure adds each difference to a total, which `GetDeviceState`
returns and resets. Checked: Evolution follows the mouse and starts with a click on its button; same images as before on
12 Win32 demos that load DINPUT.

### 39. SendMessage to a handle that is not a window does nothing (DUSER32)

**Symptom.** Glon 2.43 (Takeover 2001) and r0x (Remedy 2000) end at once; Rapsody (Cocoon, LTP4) crashes while loading,
with an exception at an address in no module.

**Cause.** `SendMessageA` called the window procedure stored in whatever the handle pointed to. These programs send a
message to a handle that is not a window (a stale or uninitialised value); on Windows the call fails and nothing happens.

**Change.** `SrcEmu/DUSER32/Message.asm`: `SendMessageA` checks the window type, as `IsWindow` does, and returns 0 for a
handle that is not a window. Checked: Glon 2.43 and r0x run; Rapsody loads and plays (given its registry settings); same
images as before on 142 Win32 demos.

### 40. Context help ids, so that MFC42 6.0 loads (DUSER32)

**Symptom.** Programs built with Visual C++ 6.0 and MFC stop at once: `import not found: SetWindowContextHelpId`, MFC42.DLL
cannot be loaded.

**Change.** `SrcEmu/DUSER32/WINHELP.ASM`: `SetWindowContextHelpId` (does nothing, returns TRUE) and
`GetWindowContextHelpId` (returns 0); there is no context help under HX. Checked: MFC42.DLL 6.00.8665 loads (Nature Suxx,
Mekka 2000, reaches its own configuration check); same images as before on 142 Win32 demos.

### 41. SetTimer returns the timer id (DUSER32)

**Symptom.** Incyber (Digital Zooo, Party 2000) stops at once with "SetTimer for FPS FAILED".

**Cause.** `SetTimer` returned the address of its internal timer record. On Windows, a timer that belongs to a window
returns `nIDEvent`, and programs compare it; a timer without a window returns a new id, which `KillTimer(NULL, id)` and
the `WM_TIMER` messages use, but HX kept the id passed by the program, so such a timer could not be killed.

**Change.** `SrcEmu/DUSER32/timer.asm`: with a window, `SetTimer` returns `nIDEvent` (1 if it is 0); without a window,
the record's address is the timer id and is returned. Checked: Incyber runs; same images as before on 213 Win32 demos.

### 42. A combo box's text is its selected item (DUSER32)

**Symptom.** Run Away (Epidemic, Evoke 2002) says "could not open file" after its launcher dialog.

**Cause.** The launcher fills a combo box with the scene files it finds and selects the first one; MFC then reads the
choice with `GetWindowText`, which on Windows gives the selected item of a drop-down list. HX's dialog controls kept an
empty text.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: `CB_SETCURSEL` and `CB_SELECTSTRING` set the control's text to the selected
item (empty when there is none). Checked: Run Away runs; same images as before on 213 Win32 demos.

### 43. Control ids set with `SetWindowLong(GWL_ID)` (DUSER32)

**Symptom.** The Booze Mooses (TMB & Ahnion, Dreamhack 2000) shows an empty grey setup window and goes no further.

**Cause.** The program creates its setup controls with `CreateWindowExA` and gives them their ids afterwards with
`SetWindowLongA(GWL_ID)`. HX's `SetWindowLong` did not know `GWL_ID` (-12): the ids stayed 0, `GetDlgItem` found no
control, and the automatic click of the default button (item 18) sent `WM_COMMAND` with id 0.

**Change.** `SrcEmu/DUSER32/WINDOWS.ASM`: `GWL_ID` reads and writes the window's `hMenu` field, where HX keeps the
control id. `SrcEmu/DUSER32/Dlgbox.asm`: the default button posts itself a private message and reads its id when
that message arrives, so an id set after `CreateWindowEx` is the one sent.

### 44. Posted messages lost after a removed `WM_PAINT` (DUSER32)

**Symptom.** Same program: even with the right id, the click of its default button never reached its window.

**Cause.** `RemovePaintMsg` (called by `UpdateWindow`, `ValidateRect`...) compacts the message queue to take a
window's `WM_PAINT` out, but its `rep movsd` copied in the wrong direction: the `WM_PAINT` stayed and the message
after it was overwritten. Besides, the window filter of `PeekMessage`/`GetMessage` called `IsChild` with its two
arguments swapped, so a message for a child of the filter window was not returned.

**Change.** `SrcEmu/DUSER32/Message.asm`: the kept messages are copied towards the start of the queue, and the
filter calls `IsChild(filter window, message window)`. Checked: the setup window of The Booze Mooses now closes by
itself with its defaults (the demo then stays black under wine9x's Direct3D, another matter); on 213 Win32 demos,
10 show more scenes than with .39, none fewer.

### 45. A mouse click on a standard button (DUSER32)

**Symptom.** Al Castone (The Moose Brothers, Dreamhack 1999) stays on its setup window: a click on its "GO!!" button
does nothing.

**Cause.** The program creates owner-drawn `BUTTON` windows and subclasses them; its "GO!!" waits for the
`WM_COMMAND` (`BN_CLICKED`) that the button class of Windows sends to the parent when the button is pressed and
released with the mouse. The standard controls of HX (item 18) passed the mouse messages to `DefWindowProc`.

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: a `BUTTON` pressed (`WM_LBUTTONDOWN`) then released (`WM_LBUTTONUP`) checks
itself if it is an "auto" check box, 3-state box or radio button, then sends `BN_CLICKED` to its parent.

### 46. A display mode change resizes maximized windows (DUSER32)

**Symptom.** No Exit (Nomad, Takeover 1999) crashes in DirectDraw (`Blt`) just after its launcher.

**Cause.** Its main window is maximized while the desktop is 800x600, then the program switches to 320x240 and
blits with the size it got from `WM_SIZE`: 800x600, past the end of its 320x240 surfaces. On Windows, a mode change
resizes maximized windows to the new screen, and the program gets a new `WM_SIZE`.

**Change.** `SrcEmu/DUSER32/dispres.asm`: after a mode change, `ChangeDisplaySettingsA` gives each maximized top-level
window the size of the new screen (`SetWindowPos`, hence `WM_SIZE`). Checked: No Exit passes its launcher and the
mode change (it then stays on its logo, another matter). Al Castone runs after a scripted click on "GO!!". On 213
Win32 demos, no demo does worse than with .40 (differences checked by repeated runs: timing, and an intermittent
crash of 3s-money that .40 has too).

### 47. `EndDialog` of a modeless dialog; activation after a setup dialog (DUSER32)

**Symptom.** Mind Stamp (Razor 1911, Dreamhack 1999) leaves the screen grey after its setup dialog: the demo runs,
loads its data, plays its music, but never draws.

**Cause.** The demo draws only once its window got `WM_ACTIVATEAPP` (a flag set by its window procedure). Its setup
dialog is modeless (`CreateDialog`, own message loop, `EndDialog`, `PostQuitMessage`): HX's `EndDialog` only knew
modal dialogs, returned 0 and left the dialog shown. Besides, a dialog control had been made the active window, and
`SetActiveWindow` looked at the visibility of that control, not of its dialog, to decide whether the new window gets
`WM_ACTIVATEAPP` (item 19: a hidden previous window).

**Change.** `SrcEmu/DUSER32/Dlgbox.asm`: `EndDialog` of a modeless dialog marks it ended and hides its window, as
on Windows. `SrcEmu/DUSER32/WINDOWS.ASM`: `SetActiveWindow` takes the visibility of the top-level window of the
previously active one. Checked: Mind Stamp runs (in 512x384x24, its default); on 213 Win32 demos, none does worse
than with .41 (differences checked by repeated runs: timing, and intermittent crashes that .41 has too).

### 48. Thread switches stop for good after a caught C++ exception (DKRNL32)

**Symptom.** Esanssi (Ambiance 2000) shows the first piece of its puzzle and nothing more; its music (BASS) loops on
the same few milliseconds.

**Cause.** While it dispatches an exception, `EXCEPT.ASM` marks the process `PF_LOCKED` (no thread switch), and clears
the mark when the handler returns. A handler that takes the exception over (a C++ `catch`, `__except`) calls
`RtlUnwind` and resumes elsewhere: it never returns, and the mark stayed for the rest of the run. Here OpenPTC throws
and catches one C++ exception at start; from then on the WINMM timer thread, which drives BASS, never ran again.

**Change.** `SrcEmu/DKRNL32/EXCEPT.ASM` marks that lock as its own (new process flag `PF_EXCLOCK`,
`DKRNL32.INC`); `SrcEmu/DKRNL32/RTLUNWIN.ASM`: `RtlUnwind` with a target frame releases that lock, as the dispatch is
then over. Checked: Esanssi plays and builds its puzzle; Furious, Superstar (Dreamhack 1999), Back Then (Ukonx 2000)
and Your Daily Horoscope (Lobotomia 2002) were frozen the same way and now run; on 20 Win32 demos, no difference.
Cleanup (Kvasigen, Xenox 2001) throws and catches a C++ exception at start: its error box (“…not enough memory”), which
stayed frozen behind the lock, now shows and the demo quits.

### 49. Programs that declare a tiny stack (DPMILD32)

**Symptom.** The Demoscene Karaoke (Throb, MindSource 2001) stops in the loader with a page fault (exception 0E) just
below the bottom of its stack.

**Cause.** Its header (packed with UPX 0.84) reserves 512 bytes of stack. Windows rounds the reserve up to its
allocation granularity, 64 kB; DPMILD32 took it as it is.

**Change.** `Src/DPMILDR/PELOAD.ASM`: the stack reserved for a program is at least 64 kB. Checked: the Karaoke loads
and shows its loading screen (it then stops on an x87 exception, not explained).

### 50. `SendMessage` to a handle that cannot be read (DUSER32)

**Symptom.** Trial & Error (Remedy 2002) shows a box “Error.” at start.

**Cause.** The demo sends a message to a handle that is not a window (4024DEE9h, outside memory); the check of item
39 (is it a window?) reads the handle's type and faults itself. Windows just fails the call.

**Change.** `SrcEmu/DUSER32/Message.asm` and `WINDOWS.ASM`: `SendMessageA` and `IsWindow` first check that the handle
can be read (`IsBadReadPtr`). Checked: Trial & Error runs.

### 51. A buffer overrun of one dword in the heap (DKRNL32)

**Symptom.** Timeloss (Next Empire, The Party 2000) stops after its first screen with exception C0000005 in
`kernel32.dll`, or a triple fault.

**Cause.** The intro writes one dword past the end of a heap block. HeapAlloc rounded the size to 4 bytes and put the
next item's header right after it: the overrun broke the list of free items, and HeapFree followed a pointer made of
pixel data. Windows' heap has a coarser granularity and the same overrun stays harmless.

**Change.** `SrcEmu/DKRNL32/HALLOC.ASM`: HeapAlloc and HeapReAlloc add 4 spare bytes to the request and round it to 8.
Checked: Timeloss runs to its end; A/B on 21 demos without a loss.

### 52. `GetVersion` looked like Win32s (DKRNL32)

**Symptom.** Lasse Rebong (Cubic Team & $een, 1996) stops at once with “Windows failed on making my Code-Segment
writable. I can't run in this environment.”

**Cause.** In its Windows 9x mode, `GetVersion` returned 80000004h: bit 31 set, bit 30 clear. Programs read that as
Win32s (`(v and C0000000h) == 80000000h`); this one then looks for `W32SKRNL.DLL` to unprotect its code. Windows 95
returns C3B60004h and Windows 98 C0000A04h: both bits set.

**Change.** `SrcEmu/DKRNL32/GETVERS.ASM`: `GetVersion` returns C0000004h. Checked: the intro passes the check and
shows its first screen; A/B on 20 demos without a change.

### 53. The primary DirectSound buffer played uninitialised memory (DSOUND)

**Symptom.** 3 Stockarna Snuse's Helium (Icing 1999) howls with bursts of noise during its silent intro, before its music
starts.

**Cause.** MIDAS 1.1 uses DirectSound in primary mode: it starts the primary buffer (`Play`) when it initialises, and writes
to it only once its module plays. HX's primary buffer is the DMA buffer of SB16.DLL, which nothing ever clears, so the card
looped over whatever the memory held. Windows plays silence until the program writes.

**Change.** `SrcEmu/DSOUND/DSBUFFER.ASM`: the primary buffer is filled with zeros when it is created, and with 80h (unsigned
8-bit silence) when `SetFormat` gives it an 8-bit format. Checked: Helium's intro is silent, its music clean; A/B on 20
demos without a change of state.

### 54. Exception handlers ran without the dispatcher's own frame (DKRNL32)

**Symptom.** Programs packed with Petite 2.x (Blocc's 64k intro, Dreamhack 1999; the `BASS.DLL` of mushca by TB2,
Demobit 2000) wrote over the real-mode interrupt table and ran into it at 0000:0000 just after loading.

**Cause.** Petite ends its decompression with a deliberate access violation; its handler takes `[fs:[0]].prev` as its
own registration and restores its stack from it. Windows (ntdll's `ExecuteHandler2`, and Windows 9x) calls each handler
under a registration of the dispatcher's own, pushed on top of the chain; HX called the handler with the chain as it was,
so Petite took the frame below its own. Petite then never returns to the dispatcher (no `RtlUnwind` either), which kept
the process lock taken for the handler: no thread switch any more.

**Change.** `SrcEmu/DKRNL32/EXCEPT.ASM`: the dispatcher links a registration of its own (handler: continue the search)
around each call of a handler. `SrcEmu/DKRNL32/THREAD.ASM`: the lock taken by the dispatcher is released once that
registration is no longer in the thread's chain. Checked: both programs run (the intro with its music); A/B on 24 demos without a loss.

### 55. Reading an empty pipe whose write end was closed waited forever (DKRNL32)

**Symptom.** No Exit (Nomad, Takeover 1999) stays on its first logo after its launcher, one CPU core busy, calling
`int 21h` AX=4201h (file position) without end.

**Cause.** HX maps an anonymous pipe on a temporary file (`C:\~PPxxxx.TMP`). `ReadFile` on the read end waits, calling
`Sleep(0)`, until the write end's file position moves past what has been read, and never looks whether the write end is
still open. No Exit writes a block into a pipe, closes the write end and reads until `ReadFile` fails; Windows then returns
FALSE with `ERROR_BROKEN_PIPE` (109) once the pipe is empty.

**Change.** `SrcEmu/DKRNL32/PIPES.ASM`: both ends of a pipe know each other, and closing one clears the link in the
other. `SrcEmu/DKRNL32/READFILE.ASM`: an empty pipe whose write end is closed fails with `ERROR_BROKEN_PIPE` instead of
waiting. `CreateProcessA` runs its child to the end before it returns, so a child that writes to the pipe is done when the
parent closes its write end. Checked: No Exit runs its demo with its music, its CPU use falls from 0.8 to 0.35 core
over 60 s; A/B on 20 demos without a change of state.

### 56. A started primary buffer held back the secondary buffer behind it (DSOUND, SB16)

**Symptom.** Vpitrod (Paranoid Productions, Bizarre 2000) and Houston (Birdie 2000), both FMOD 3 playing an MP3, have
no music: Houston is silent, Vpitrod gives about 2 s of silence and then a constant crackle that repeats every 92.88 ms
(the 16 KB DMA buffer at 44.1 kHz, 16-bit stereo), with a line at 11025 Hz.

**Cause.** FMOD sets `DSSCL_PRIORITY`, starts the primary buffer (`Play` with `DSBPLAY_LOOPING`, which keeps the mixer
running on Windows) and then plays its own secondary buffer. HX has no mixer: each buffer is a `waveOut` block, and the
primary buffer's block (the DMA buffer itself, looping for ever) was queued first, so the secondary buffer behind it never
played; WINMM copied the DMA buffer onto itself instead (silence once item 53 clears it). Vpitrod opens DirectSound a
second time: `SndGetDMABuffer` then returned the address that `waveOutClose` had left in SB16.DLL after freeing the DMA
buffer, `F0000h` (the ROM BIOS), and the looping primary block copied the ROM into the DMA buffer. A dump of the guest's
memory showed the DMA buffer equal, byte for byte, to the 16 KB at `F0000h`.

**Change.** `SrcEmu/DSOUND/DSBUFFER.ASM`: below `DSSCL_WRITEPRIMARY`, `Play` and `Stop` of the primary buffer only change
the status `GetStatus` reports, and nothing is queued (the `DSOBJ` structure moves to `DDSOUND.INC`); with
`DSSCL_WRITEPRIMARY` (MIDAS 1.1) nothing changes. `Src/SB16/SNDBLAST.ASM`: `SndGetDMABuffer` allocates the DMA buffer
again when it was freed. Checked: both demos play their music (Houston: silent → RMS ≈ 1 800; Vpitrod: crackle → music
from 7 s on); A/B over 40 s on 22 other demos with sound (FMOD, BASS, MIDAS through DSOUND or `waveOut`, Helium among
them): 9 FMOD or BASS demos that were silent have their music (3s-h3o, not_freeze, mushca, backthen, steam, sprite,
entropy, moments, ignore), the others do not change (MIDAS, which writes to the primary buffer, sounds the same).

### 57. FMOD's looping buffer was played from stale data (WINMM, SB16)

**Symptom.** Vpitrod (Bizarre 2000, FMOD 3): the music plays but crackles,
with exact repeats in the stream sent to the sound card: 24 % of it was a copy of what had been played 3,536 frames
(80 ms) earlier, and 30 % of the DMA block boundaries had a step in the waveform.

**Cause.** Two defects. (1) `woEventProc` (`SrcEmu/WINMM/WAVEOUT.ASM`) restarted a looping block only at the start of a
fill. A looping block that ended in the middle of a fill left the rest of the DMA half neither written nor cleared (the
block's successor does not exist): the sound card played the half again one lap later (6.9 % of the frames, runs of about
560 frames, always 4,096 frames after the first play; confirmed by writing a sentinel over every byte the DMA read). (2) The
DMA buffer held 93 ms of sound (16 KB at 44.1 kHz, 16-bit stereo), more than the 80 ms ring buffer FMOD loops: WINMM copied
the ring ahead of FMOD's own writes, and the old lap was played again.

**Change.** `SrcEmu/WINMM/WAVEOUT.ASM`: a looping block that ends in the middle of a fill starts over at once.
`Src/SB16/SNDBLAST.ASM`: `?DMABUFSIZE` 4000h → 2000h (8 KB, 46 ms). Checked on Vpitrod over 50 s: repeated windows
503,571 → 0, steps at the block boundaries 30 % → 1 %; A/B over 30 s on 21 demos (the 20 of the usual list and Vpitrod):
same status and scene coverage, no demo loses its sound.

### 58. OleLoadPicture, CreateStreamOnHGlobal and HeapFree on a garbage pointer (OLEAUT32, OLE32, DKRNL32)

**Symptom.** The demos that load their JPEG, GIF or BMP pictures with `OleLoadPicture` (sf2k_invitation, kapital, fr-minus-04) did
not start: OLEAUT32 had no ordinal 418 (« cannot load PE file »). Behind it, `CreateStreamOnHGlobal` of OLE32 was a stub that
returned `E_FAIL`, and the demos do not check it. Testament, Population Zero and Tuti crashed in `HeapFree`
(`mov ecx,[ebx-4]` on a pointer that is not mapped, called from the demo's own `free()`).

**Change.** `SrcEmu/OLEAUT32/OLEPIC.C` (new): `OleLoadPicture` reads the stream (`lSize` bytes, or up to the end), decodes JPEG,
GIF, BMP and PNG with `stb_image` (v2.34, public domain, `STB_IMAGE.H`) and returns an `IPicture` (`get_Width`, `get_Height`,
`get_Handle` = a DIB section, `Render` that scales and flips on its own and copies with `StretchDIBits`). The source rectangle of
`Render` is in HIMETRIC with its origin at the lower left corner, as on Windows. `SrcEmu/OLE32/OLESTRM.C` (new):
`CreateStreamOnHGlobal` (an `IStream` over the global block: read, write, seek, set size, copy, stat, clone) and
`GetHGlobalFromStream`. `SrcEmu/DKRNL32/HALLOC.ASM`: `HeapFree` returns FALSE for a pointer that is not a multiple of 4 or whose
header cannot be read, instead of faulting. `build-linux/build-simple.sh` compiles the `*.c` files of a module with `clang`
(freestanding, `--target=i686-pc-windows-msvc`; the `stdlib.h`, `string.h` and `stdio.h` of `SrcEmu/OLEAUT32` are stand-ins for
`stb_image`). Checked: a 256x256 JPEG loaded and rendered into a 24-bit and a 32-bit DIB section is identical to the original;
sf2k_invitation goes from 0 to 11 distinct scenes, Tuti from a crash to 6 scenes, kapital loads its 14 pictures.

### 59. Display modes at several refresh rates; list boxes of more than 64 items (DUSER32)

**Symptom.** Two 64K intros of Mekka 2001 (Alcastone, Sex Machine) ended with the box « d3d error » before any picture.
Direct3D 8 was asked for a device of 0x0 pixels in no format: the setup window of the intro lists the display modes
in a list box and selects « 800x600 at 75 Hz » by default; the program then reads the selection and gives that mode to
`CreateDevice`. With every mode at 60 Hz nothing matched, `LB_GETCURSEL` returned -1 and the mode index -1 gave an empty
mode. A second defect hid the first one once 75 Hz modes were listed: a list box held 64 items at most, `LB_SETCURSEL` of
an item beyond the 64th (the last 800x600 at 75 Hz of the list) reset the selection to -1.

**Change.** `SrcEmu/DUSER32/dispres.asm`: `EnumDisplaySettings` lists each VESA mode at 60, 75, 85 and 100 Hz (mode
number n is mode n/4 at the rate n mod 4), as a graphics card does; the usable modes are read from the BIOS once and kept (Direct3D's wrapper calls
`EnumDisplaySettings` for every mode again: the four-fold list made the start of Steam ten seconds longer, the cache brings a full
enumeration of 204 modes from 147 ms to 3 ms). `SrcEmu/DUSER32/Dlgbox.asm`: `?MAXITEMS` 64 → 256. Checked: Alcastone and
Sex Machine show their 3D scenes (6 and 7 distinct scenes in 40 s).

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


### 60. DirectShow filter graph for music (new QUARTZ.DLL)

Four of the Direct3D 8 demos of the corpus (testament, population_zero, mtl, deep2) play their music through
`CoCreateInstance(CLSID_FilterGraph)` and do not check the result: with HX's OLE32 returning `E_FAIL` they called a stray pointer.
`SrcEmu/QUARTZ` (freestanding C, built by `build-linux/build-simple.sh QUARTZ "DKRNL32.lib" DIR`, with `build-linux/imports-quartz.txt` for
the `WINMM` imports) is a filter graph that plays one audio file: `IGraphBuilder::RenderFile`/`AddSourceFilter` and
`IMediaControl::RenderFile` open an MP3 (decoded with minimp3, public domain, included) or a 16-bit PCM WAV; `IMediaControl` Run/Pause/Stop,
`IMediaEvent(Ex)` (`WaitForCompletion`, `GetEvent` with `EC_COMPLETE`), `IMediaPosition`, `IMediaSeeking` (100 ns units) and
`IBasicAudio` (volume) work; the sound goes through waveOut from a thread of the process. No video. `CoCreateInstance` (OLE32,
`COCREATE.ASM`) tries `QUARTZ.DLL` when the registry has no server for the CLSID. `build-simple.sh` also no longer stops silently when a
module has C files only.


### 61. AVIFIL32: reading AVI files, Cinepak and uncompressed video

`AVIFIL32.DLL` was a stub (`AVIFileOpenA` failed). `SrcEmu/AVIFIL32/avifile.c` (freestanding C, built by `build-linux/build-simple.sh AVIFIL32 "DKRNL32.lib" DIR`) now opens AVI files (RIFF, `hdrl`/`strl`, `movi` walked chunk by chunk, `idx1` for the key-frame flags) and implements `AVIFileOpen*/Info*/GetStream`, `AVIStreamInfo*`, `ReadFormat`, `Read` (raw samples: video chunks, audio by sample), `Start/Length/FindSample/SampleToTime/TimeToSample`, `OpenFromFile*` and `AVIStreamGetFrameOpen/GetFrame/GetFrameClose` (a DIB of 16, 24 or 32 bits, kept between calls). Frames of BI_RGB streams are returned as they are; Cinepak (`cinepak.c`, written from the format description) is decoded, with random access (decoding restarts at the last key frame): its output is byte for byte the one of FFmpeg on the 63 frames of a test file. Any other codec (Indeo, DivX, MS-MPEG4…) is decoded by the host: the DLL sends the file to Bare86 (`out 0E5h`, `src/vcodec.rs` there), which runs the system's `ffmpeg` and returns BGR pictures; without the host decoder (or without `ffmpeg`) `AVIStreamGetFrameOpen` answers NULL, as Windows does without the codec. kvp_sm1 (Indeo 5) uses it. deep2 (Dilemma) and tpb-03 use it.


### 62. Heap: the first page of a new non-contiguous region is left unused

A program that reads a few bytes before the start of its block (deep2 by Dilemma, an interpolation loop reading the key before the first one: 12 bytes before an array) finds the header of the block in a Windows heap. In HX's heap the first block of a new region started on a page boundary, and the page before was not mapped (access violation at 13620004 - 0Ch). `_growseg` (GROWSEG.ASM) now starts the first item of a non-contiguous new region one page later; the page joins the internal item that bridges the gap. deep2 then runs past 120 s.


### 63. AllocConsole: the new console reads whole lines

A Windows console reads lines by default (`ENABLE_LINE_INPUT`): `ReadConsoleA` returns when Enter is pressed. For a GUI program, HXGUIHLP sets the console input to mouse input only, so a GUI program that opens a console with `AllocConsole` and asks questions there had each `ReadConsoleA` return after a single key. kukka (Fuzzion, Euskal 2000) asks « multi-computer mode? » then « (M)ain or (C)omplementary? »: answering `n` Enter, `m` Enter gave the Enter to the second question, and the `m` then went to the demo's window, which quits on a key. `AllocConsole` (ALLCCONS.ASM) now turns line input on (echo and processed input stay off) and returns TRUE.

### 64. GetDesktopWindow returns a window

`GetDesktopWindow` returned 0 ("unsupported"). Programs that assert `GetDesktopWindow() != 0` (`syswin.dll` of ana_dside by Another Bunch of Idiots: "Assert: deskw") stopped. DUSER32 now has a static window object (maximized, so GetWindowRect/GetClientRect give the screen; a window class of zeroes, so GetDC selects no background brush). A first try without a window class crashed in DGDI32: `GetDC` read the class's `hbrBackground` through a null pointer, i.e. the word at 0000:0000+offset (F000FEA5, an interrupt vector), and passed it to `SelectObject`. ana_dside runs past 120 s (scribble effects, "Paranoid Sound" credits).



### 65. Missing exports that made packed programs exit silently

An executable packed with UPX imports one function per DLL; the real imports are resolved later with `GetProcAddress`, and when one is missing the stub calls `ExitProcess` without a word (the exit code is a leftover register value, 23 for several). The exports the demos asked for were added: WINMM `waveOutBreakLoop` (it really stops the loop), `waveOutGetPitch/SetPitch`, `waveOutMessage`, `waveInGetPosition/GetID/GetErrorTextA/Message`; DGDI32 `RemoveFontResourceA/ExA`, `AddFontResourceExA`; COMCTL32 `ImageList_Replace` and 13 more dummies; OLE32 `CoRegisterMessageFilter` (MFC `AfxOleInit` calls it without checking), `CoFreeUnusedLibraries`, `CoFreeAllLibraries`; DUSER32 `ChangeDisplaySettingsExA`, `EnumDisplaySettingsExA`.

### 66. QUARTZ: AMGetErrorTextA/W

The two functions were missing, so programs that import them stopped at load time ("import not found"). They answer "Error 0xHHHHHHHH".

### 67. DDRAW: EnumDisplayModes with a filter, GetDeviceIdentifier

`EnumDisplayModes` with a surface description answered `E_FAIL`; the description now selects the modes by width, height, bits per pixel and refresh rate (the fields its flags name). `GetDeviceIdentifier` answered `DDERR_UNSUPPORTED`; it now returns a driver named "ddraw.dll" / "HX DirectDraw (VESA)" with zero identifiers. Direct3D 7 frameworks skipped a driver without identifiers, found no device and exited.

### 68. DSOUND: GetCaps clears only the DSCAPS fields

`IDirectSound::GetCaps` rejected a `dwSize` below 0x60 and otherwise zeroed `dwSize / 4 - 1` dwords. FMOD 3 (Viping, Assembly 99) never sets `dwSize` in its local `DSCAPS`, so the stack garbage it passed made `rep stosd` wipe the stack, the DLLs above it and the kernel heap, until a page fault; the exception handlers then nested until the stack overflowed and the demo spun on a black screen. It now clears exactly `sizeof DSCAPS - 4` bytes (the small-size rejection is kept; Wine does the same).

### 69. DKRNL32: HeapAlloc returns zeroed blocks of 64 KB and more

On Windows NT the heap decommits the pages of large free blocks, so a large `HeapAlloc`/`malloc` reads as zeros. Viping allocates 1000 scene objects and initializes only those its 3DS file holds, then walks all 1000 expecting a face count of 0 in the others; with a block reused from freed memory it crashed on garbage. `HeapAlloc` now adds `HEAP_ZERO_MEMORY` when the request is 64 KB or more.

## Use with Bare86

[Bare86](https://github.com/nicolasbauw/bare86) downloads the official HX package on
first use and checks its SHA-256. The fork's `DPMILD32.EXE`, `DGDI32.DLL`, `DUSER32.DLL`, `VESA32.DLL`, `WINMM.DLL`, `OLE32.DLL`, `COMCTL32.DLL`, `VERSION.DLL`, `DDDRAW.DLL`, `DKRNL32.DLL` and `SB16.DLL` replace the official
ones in the same directory; both can be told apart by their SHA-256, given in each
release's notes.

## Relation to upstream

- This fork follows upstream: its changes are small and kept separate.
- Please report bugs of HX itself upstream. Report here only what concerns the
  changes listed above.

### 70. DKRNL32: the thread time slice is 10 ms (was 20 ms)

With a 20 ms slice, a thread that has just woken waits for the others' slices in the round-robin (the dispatcher ignores thread priorities, and FMOD asks for THREAD_PRIORITY_TIME_CRITICAL for its mixer thread) before it runs. FMOD 3 mixes 30 ms ahead into its DirectSound buffer and polls it every 30 ms: with the 20 ms slice about 45% of its polls came 50 to 80 ms apart, so the play cursor overtook what it had written and the buffer was played again (Wonder by Sunflower: a 165 ms block repeating, heard as crackle; the same bytes came back every 29106 bytes, the size of FMOD's buffer). With 10 ms fewer than 3% of the polls are more than 50 ms apart and the repeats are gone. A 5 ms slice also fixed it but broke Steam by Dejavu (it moves the thresholds below which `Sleep` and timers wait on a waitable timer instead of polling the tick count); 10 ms keeps it working. `?TIMESLICE` is the only change, in `DKRNL32.INC`.

### 71. DGDI32: EnumFontsA and EnumFontsW

The programs written in Delphi (Kolor's china, herbst77, space-relations) import `EnumFontsA` and left at once when it was missing. It calls the callback once per face, or once per size of the face named; the fonts are those added with `AddFontResource`, and when none matches, the OEM fixed font is reported under the name "Terminal" (the font `CreateFont` maps every request to). The callback gets the LOGFONT, the TEXTMETRIC and `RASTER_FONTTYPE`; the return value is that of the last call (1 when there was none). `EnumFontsW` converts to and from Unicode around it.

### 72. WINMM: the mmio functions

The 21 `mmio*` functions (`mmioOpenA/W`, `Close`, `Read`, `Write`, `Seek`, `GetInfo`, `SetInfo`, `Advance`, `Descend`, `Ascend`, `CreateChunk`, `Flush`, `SetBuffer`, `SendMessage`, `Rename`, `StringToFOURCC`, `InstallIOProc`) are new, in `MMIO.ASM`: DOS files and memory files, buffered or direct access, installable I/O procedures, and the RIFF chunk functions with the size fix-up and the pad byte. Memory files cannot grow, `MMIO_GETTEMP` is not supported and the Unicode I/O procedures are treated as ANSI. toypush and toypushe (fxsys.exe) need them and now run.

### 73. OLEAUT32: RegisterTypeLib and LoadRegTypeLib; VERSION: VerInstallFileA

HX keeps no registry of type libraries: `RegisterTypeLib` (ordinal 163) succeeds when given a library and a path, and `LoadRegTypeLib` (162) sets `*pptlib` to NULL and returns `TYPE_E_LIBNOTREGISTERED`. `VerInstallFileA` copies the file as it is, with no version comparison and no LZ expansion, and returns 0, `VIF_CANNOTREADSRC` or `VIF_CANNOTCREATE`. Both were imported by the Visual Basic setup stub of randomruk, which still cannot finish the installation.

### 74. DPMILD32: the stack reserve rises to a larger commit (up to 16 MB)

On Windows NT a PE header whose stack commit is larger than its reserve gets a reserve as large as the commit. Solids of Revolution declares a 64 KB reserve and a 512 MB commit and has functions with 2.6 MB of locals, so the `_chkstk` probe went below the bottom of the stack. The loader now raises the reserve to the commit rounded to 64 KB, at most 16 MB (the whole reserve is memory here), lowers the commit to the reserve, and copies both sizes into the faithful header at `e_lfanew`, which the program and DKRNL32 read (DKRNL32 puts the TIB at stack top minus the header's reserve minus 2000h). It also repairs three UPX programs with a 0x200 reserve whose TIB the stack overwrote: detroit318promo and dkaraoke now run. `CreateThread` with an explicit size larger than the reserve keeps the same latent defect.

### 75. DGDI32: RectVisible and PtVisible test the clipping rectangle

Both returned FALSE always. FastLib's `TFastDIB.Draw` (Delphi demos such as Space Relations) tests `RectVisible` before each blit to the window, which therefore stayed grey. `RectVisible` is now TRUE when the non-empty rectangle meets the clipping rectangle of the DC (same coordinates as `IntersectClipRect`; an all-zero clipping rectangle means no clipping), and `PtVisible` goes through it.

### 76. DKRNL32: EnumResourceNames gives whole string names; SHELL32: ExtractIconA

`EnumResourceNames` ended its loop with `loopz` on the flags of a preceding `and edx, edx` (ZF=0), so every string resource name was cut to one character ("M" for "MAINICON"). `ExtractIconA` was a stub returning 0: index n is now the n-th `RT_GROUP_ICON`, a negative index is an id and -1 counts the icons; the module stays loaded because the icon handle points into its resources. SHELL32.DLL becomes a file of the fork.

### 77. DUSER32: icon sizes of GetSystemMetrics

`SM_CXICON` and `SM_CYICON` are 32 and `SM_CXSMICON` and `SM_CYSMICON` are 16; they were 0, which made the Delphi VCL draw its icons in a bitmap of 0 by 0.

### 78. DGDI32: memory corruption in the drawing paths of the Delphi VCL

Four defects wrote outside the objects they were drawing into, which made the Delphi demos (Kolor's china and Herbst 77) fail with an access violation at a varying address:

- `CreateCompatibleDC` copied the `SaveDC` stack of the source DC, so the `DeleteDC` of the temporary DC freed the states saved by the window DC; the loop of `DeleteDC` also followed the return value of `HeapFree` instead of the chain. Now the new DC has no saved states, and `DeleteDC` frees only the chain; `RestoreDC(hdc, 0)` fails.
- The fill of `Polygon` was not clipped at all: each line is now cut to the clipping rectangle and to the size of the surface, and nothing is drawn in 1 and 4 bits per pixel.
- A memory DC kept the clipping rectangle of the DC it was made from (the screen): the rectangle is reset to the size of the bitmap when it is selected; `SetPixel` no longer includes the right and bottom edges.
- `IntersectRect` with an empty result called `setrectempty` with a coordinate instead of a DC, and wrote zeros into the real mode interrupt vectors 1Ch to 1Fh (a jump to 0000:0000 at the next clock tick). The caller, `IntersectClipRect`, now empties the rectangle.

### 79. DPMILD32: the stack reserve is rounded up to 64 KB

p (sind & amb, Assembly 1999) stopped with a page fault (exception 0E) at its start, in DKRNL32's initialisation. Its header reserves 1,000,000 bytes of stack (F4240h), not a multiple of a page. DPMILD32 allocates the stack as reserve + 10000h, which DPMI rounds to pages, and leaves the page at offset F000h of that block uncommitted (guard page); DKRNL32 takes the stack top rounded up to a page and puts the TIB at top − reserve − 2000h, so the TIB began DC0h bytes below the guard page and the clearing of the TIB ran into it. Windows rounds the reserve up to its allocation granularity: the loader now does the same (64 KB minimum as before), and the rounded size goes to the faithful header that DKRNL32 reads. The demo then starts (its next stop, an error from its Direct3D code under wine9x, is not HX).

### 80. DKRNL32, DUSER32, DGDI32: Delphi VCL demos (Kolor's china and Herbst 77, Plastorama 2000)

- DKRNL32: the thread switch no longer runs when the client's ESP is not a stack. A plugin that uses ESP as a general register (a z-buffer fill loop) made the dispatcher push onto ESP = 0 or 1Bh and fault at FFFFFFFC. The check (TIB < ESP <= top of the stack) runs on a small stack of DKRNL32's own, before anything is pushed, and the client's flags are kept; the request is accepted again at the next slice.
- DUSER32: `DestroyWindow` sends WM_NCDESTROY, so the VCL no longer calls `DestroyWindow` again on a freed child; `DestroyCursor` frees a cursor only when `HeapValidate` knows the block (the cursors of `LoadCursor` live in the read-only resources of the exe); `CreateIcon` returns a non-null handle (the icons are never drawn).
- DGDI32: `GetBitmapBits` and `SetBitmapBits` use a buffer for the header and the colour table (the 1 bpp colour table overwrote the saved EBP and the return address); `GetDIBits` with a null bits pointer takes its return value from the header of the bitmap.

### 81. DKRNL32: ReadFile and WriteFile on a buffer with an inaccessible page (Plastorama 2000)

Plastorama 2000 (Plastic, Dreamhack 1999, Delphi) caches a mesh in `Sphere.Mzp` and reads its last section (8700h bytes) into the address of a 12-byte dynamic array of pointers instead of the array it points to. Delphi's memory manager had just decommitted the 16 KB page that follows that block (end of its current allocation area), so the buffer of `ReadFile` crossed an uncommitted page. DOS function 3Fh copies the data in the DPMI host; the page fault there (at 226E:2A2) cannot reach the caller's exception handlers and DKRNL32 ended the process ("fatal exit"). Windows fails the call with ERROR_NOACCESS instead, and the demo goes on. `ReadFile` (files) and `WriteFile` (files and pipes in raw mode), before calling DOS, now probe every page of the buffer under an exception frame (`_IsBadBuffer`, for write with `lock or byte ptr [x],0`, for read with `cmp`) and return FALSE with ERROR_NOACCESS (998) without transferring anything when a page faults. The demo then runs to its sphere scenes.

### 83. DSOUND: a stopped secondary buffer is no longer reported as playing (Solids of Revolution)

Solids of Revolution (AMC, Dreamhack 1999, BASS 1.x) went black and silent at about 72 s, at the end of its first music, and stayed so. After the fade-out of the first part it waits in `while (BASS_ChannelIsActive(music))` before `BASS_Free` and the second part (2.xm); with a DirectSound device, `BASS_ChannelIsActive` returns the `DSBSTATUS_PLAYING` bit of `IDirectSoundBuffer::GetStatus` on the music's buffer, and BASS calls `Stop` when the music has played out. HX's `Stop` on a secondary buffer only pauses waveOut and leaves the header queued, so `GetStatus` still said playing (and looping): the call returned 1 more than 30,000 times while the music was over (Bare86 hardware breakpoint after the call), at low CPU. `GetStatus` now reports neither playing nor looping while waveOut is paused by `Stop` (`Play` resumes it). The demo then plays its second part and its end scroller, which loops until a key is pressed. A/B over 40 s on the 20 Win32 demos of Bare86's non-regression list: no difference (one sound-repeat flag on entry038 not reproduced on a second pass).

### 84. SHLWAPI, DKRNL32, MSACM32, COMDLG32: imports missing for CD 61 demos

Eleven Win32 demos of the Scene.org CD 61 left DPMILD32 in under a second with "import not found". The causes, all at load time:

- `SHLWAPI.DLL`: the official package only ships a 2 KB dummy with four exports. `SrcEmu/SHLWAPI` is a new source for it: `PathIsDirectoryA`, `PathAddExtensionA`, `PathRemoveExtensionA`, `PathFindFileNameA/W`, `PathCombineA`, `PathAppendW`; `UrlIsW` stays a stub that answers FALSE.
- `DKRNL32.DLL`: `IsBadHugeReadPtr` and `IsBadHugeWritePtr` (forward to `IsBadReadPtr` and `IsBadWritePtr`); `GetPrivateProfileStructA` and `WritePrivateProfileStructA` are stubs (read: not found, write: success without saving).
- `MSACM32.DLL`: `acmMetrics` (counts are 0). `COMDLG32.DLL`: `ChooseColorA` (as if cancelled).

**Change.** `SrcEmu/SHLWAPI/*`, `SrcEmu/DKRNL32/ISBADPTR.ASM`, `PRIVPROF.ASM`, `DKRNL32.DEF/RSP/TXT`, `SrcEmu/MSACM32/DUMMIES.ASM`, `SrcEmu/COMDLG32/DUMMIES.ASM` and the export lists.

**Effect.** Volume (Assembly 2000), Real (Bizarre 2000), This Is (Takeover), Sinkronized and kx54f run their scenes.

### 85. Six failures of CD 61 demos: HDPMI, SetTimer, DSOUND 3D, SetActiveWindow, PlgBlt, DPMILD32

- **HDPMI (who_need).** The ring 3 handlers of interrupts and exceptions received the flags of the interrupted program with NT set; their `IRETD` was then a task return (exception 0Ah). `and ah, not (1+2)` becomes `and ah, not (1+2+_NT)` in four places of `Src/HDPMI/HDPMI.ASM`. HDPMI does not build on Linux; Bare86 applies the same change to the official `HDPMI32.EXE` and `HDPMI32i.EXE` (`80 E4 FC` → `80 E4 BC`, four places each) when it installs HX, as it does for `DGDI32.DLL`.
- **SetTimer / SetWaitableTimer (bootti_b).** `SetTimer(hwnd, 1, 0, NULL)` gave a due time of 0, an absolute date in the past, and a divide overflow. The minimum is 10 ms, as in Windows; a due time in the past is due now.
- **DSOUND (bootti_b).** `DSBCAPS_CTRL3D` is accepted; `IDirectSound3DListener` and `IDirectSound3DBuffer` exist as stubs (no positioning); as in Windows, a `CTRL3D` secondary buffer must be mono (a stereo format is refused, so a program that tries 3D first goes without it: Orion's Purple would otherwise crash).
- **DUSER32 (land300k, konputer).** `SetActiveWindow` sets the active window before it sends `WM_ACTIVATEAPP` (a `ShowWindow` in the handler recursed until the stack was exhausted). `DestroyWindow` no longer reads a missing window list, and the walk to the top-level window stops at a child without parent.
- **DGDI32 (fg_2000).** `PlgBlt` (`StretchBlt` for a parallelogram aligned on the axes, a pixel loop otherwise).
- **DPMILD32 (chillzon).** A DLL found in the current directory became `C:\` when that directory is the root (the length of the current directory counted its final 0).

**Effect.** who_need, land300k and chillzon run; bootti_b runs with its music (its image freezes after about 30 s); konputer and fg_2000 no longer fail at start (they stay silent: BASS).

### 86. CD 71 and CD 61 demos: GetTickCount, WaitMessage, BeginPaint, SetDIBits RLE8, GetAsyncKeyState, dialogs

- **DKRNL32 `GetTickCount` (fg_2000).** The BIOS tick count and the PIT counter are read separately: a counter that has restarted before IRQ 0 is served gave a value up to 55 ms behind the previous one, and the demo ends as soon as `timeGetTime` goes back. The value never goes back by less than a second (a larger step back is midnight).
- **DUSER32 `WaitMessage` (konputer).** Returns once after a top-level `DestroyWindow`, as the thread is woken on Windows.
- **DUSER32 `BeginPaint` (fg_2000).** Drops the `WM_PAINT` that `InvalidateRect` just posted for that window (it validates the whole region on Windows); left in the queue it came back forever.
- **DGDI32 `SetDIBits` / `CreateDIBitmap`.** `BI_RLE8` is expanded.
- **DUSER32 `GetAsyncKeyState` (ascii4everagain).** Adds the physical key state of the keyboard driver.
- **DUSER32 `ShowWindow` / `SetWindowPos` (confine-act).** An invalid handle fails.
- **DUSER32 dialogs (ld-reverie, kprince).** `BM_GETSTATE`; the dialog procedure gets `WM_DESTROY` after `EndDialog`, its controls still alive.
- **DGDI32 `BitBlt` (nijlpaard).** Catches a read past the source bits and fails.

### 87. DGDI32 CombineRgn: intersection and union of rectangles (jagged)

`IntersectRgn` and `UnionRgn` (`SrcEmu/DGDI32/REGION.ASM`) compared `right` and `bottom` the same way as `left` and `top` (maximum for an intersection, minimum for a union): the intersection of the 800x600 window region with a 640x480 rectangle was 800x600. Wine's DirectDraw clipper (wine9x) builds its clip list with `CombineRgn(RGN_AND)`; the windowed `Blt` of the 640x480 back buffer to the primary surface then got a source rectangle of 800x600, which wined3d refuses, and nothing was ever shown. They now take the minimum (intersection) and the maximum (union) of `right` and `bottom`; `CombineRgn` also returns `NULLREGION` for an empty result (it always returned `SIMPLEREGION`).

**Effect.** jagged (Bypass Domage, Mekka & Symposium 2001, Direct3D 7 in a window) shows its images instead of a black screen.

### 88. DDDRAW: surfaces attached to the primary surface make a flipping chain (OpenPTC)

- **DDDRAW `AddAttachedSurface` (gmoll, 3ss_remake).** OpenPTC 1.x creates its own 640x480 pages and attaches them to the primary surface, then asks for the back buffer with `GetAttachedSurface(DDSCAPS_BACKBUFFER)`; DirectDraw forms a flipping chain. HX only listed the surface, so the call failed (`DDERR_NOTFOUND`), OpenPTC gave up, released the primary and then called `IsLost()` on the null pointer (C0000005 in `ptc.dll`, `[0]` being the real-mode interrupt vector 0, hence the table address F000FF53). A plain surface of the size of the primary, attached to it, now goes to video memory (`Flip` changes the VESA display start) and joins the chain: the first one is the back buffer. A size mismatch or no video memory fails with `DDERR_CANNOTATTACHSURFACE`.

### 89. DUSER32: a window procedure that leaves its arguments on the stack (orbitalism)

`SendMessage(HWND_BROADCAST)` (`SrcEmu/DUSER32/Message.asm`) kept the next window of its list on the stack across the call of each window procedure. The procedure of orbitalism (hjb, Evoke 2002) ends with a plain `ret` (cdecl): its four arguments stayed on the stack, the loop took the handle of the same window for the next one and called it again, until the stack was exhausted (C00000FD in `DefWindowProcA`, on the `WM_DISPLAYCHANGE` of `ChangeDisplaySettings`). Windows restores `esp` after a window procedure; the broadcast loop now keeps the next window in a register and reloads `esp` from its frame after each call, and `DispatchMessage`, which restored `ebx` and `esi` from the stack, does the same.

**Effect.** orbitalism runs (Direct3D 8, 640x480).

### 90. DGDI32: GetObject of a font (D3DXCreateFont, NovaMark)

`GetObjectA` had no case for a font and returned 0. The static D3DX 8 of NovaMark 4.0 (Zalem) reads the `LOGFONT` of its font with it; `D3DXCreateFont` then failed and the program called `DrawText` on the null font pointer (C0000005 at address F000FF6B: `[0]` is the real-mode interrupt vector 0). `CreateFontIndirect` now keeps the `LOGFONT` it is given and `GetObject` returns it (at most `cbBuffer` bytes); for a stock font, which has none, it is made from the font resource (height, average width, weight, character set, pitch).

**Effect.** NovaMark 4.0 shows its benchmark menu (with the TEMP variable that Bare86 now sets: both Zalem demos wrote their data to `getenv("TEMP")\~tmp`, a null pointer without it).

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
