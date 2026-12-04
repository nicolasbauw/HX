#!/bin/bash
# Builds SB16.DLL (HX's Sound Blaster driver, used by WINMM.DLL) on Linux, from this source tree.
# Tools: JWasm and JWlink (as for build-dpmild32.sh) and DKRNL32.lib from the official HXDEV package.
# Usage: build-linux/build-sb16.sh [WORK_DIR]   (default: /tmp/hx-build)
# The result is WORK_DIR/sb16/out/SB16.DLL.
# JWlink does not resolve the short names of SB16.RSP on these objects ("FUZZYEXPORT"): the exports are
# written with their decorated names (_Name@N) found in the object files.
set -e
HX=$(cd "$(dirname "$0")/.." && pwd)
W=${1:-/tmp/hx-build}
HXDEV_URL=https://github.com/Baron-von-Riedesel/HX/releases/download/v2.24/HXDEV224.zip
HXDEV_SHA256=40f7aebe01afd2ab252a43fb3130326b4a7be8d081873bb099be7767852678f1
mkdir -p "$W" && cd "$W"
[ -d jwasm ] || git clone -q --depth 1 https://github.com/Baron-von-Riedesel/JWasm.git jwasm
[ -d jwlink ] || git clone -q --depth 1 https://github.com/Baron-von-Riedesel/jwlink.git jwlink
[ -x jwasm/build/GccUnixR/jwasm ] || (cd jwasm && make -f GccUnix.mak -j8 >/dev/null)
[ -x jwlink/build/jwlinkLR/jwlink ] || (cd jwlink && make -f GccUnix.mak -j8 >/dev/null)
JW=$W/jwasm/build/GccUnixR/jwasm
LK=$W/jwlink/build/jwlinkLR/jwlink
if [ ! -d hxdev ]; then
    mkdir hxdev && curl -fsSL -o hxdev/hxdev.zip "$HXDEV_URL"
    echo "$HXDEV_SHA256  hxdev/hxdev.zip" | sha256sum -c - >/dev/null || { echo "HXDEV224.zip: unexpected SHA-256" >&2; rm -rf hxdev; exit 1; }
    (cd hxdev && unzip -q hxdev.zip)
fi
B=$W/sb16; rm -rf "$B"; mkdir -p "$B/src" "$B/out" "$B/inc"
for f in "$HX"/Src/SB16/*; do [ -f "$f" ] && cp "$f" "$B/src/$(basename "$f" | tr A-Z a-z)"; done
for d in "$HX/Include" "$W/hxdev/INCLUDE"; do for f in "$d"/*; do [ -f "$f" ] && cp -n "$f" "$B/inc/$(basename "$f" | tr A-Z a-z)"; done; done
cd "$B/src"
MODS=$(tr -d '\r' < modules.inc | sed 's/\\//g; s#\./##g; s#^\.##; s/\.asm//I' | tr A-Z a-z | tr -s ' \n' ' ')
for m in $MODS sb16; do
    $JW -c -coff -nologo -Sg -D_SB16_ -D?FLAT=1 -I../inc -I. -Fl=../out/$m -Fo=../out/$m.obj $m.asm >../out/$m.log 2>&1 || { echo "FAILED: $m" >&2; tail -3 ../out/$m.log >&2; exit 1; }
done
cd ../out
OBJS=$(for m in $MODS sb16; do echo -n "$m.obj,"; done); OBJS=${OBJS%,}
python3 - <<'PY'
import re,subprocess,glob
syms={}
for f in glob.glob('*.obj'):
    t=subprocess.run(['objdump','-t',f],capture_output=True,text=True).stdout
    for m in re.finditer(r'\s(_(\w+)@(\d+))$',t,re.M): syms[m.group(2)]=m.group(1)
names=[l.strip() for l in open('../src/sb16.rsp') if re.fullmatch(r'\s*\w+\s*',l) and l.strip() not in ('EXPORT','OPTION','OP')]
open('sb16.exp','w').write('OPTION MODNAME=SB16\nEXPORT {\n'+''.join(f" {n}='{syms[n]}'\n" if n in syms else f" {n}\n" for n in names)+'}\n')
PY
$LK format win pe dll file $OBJS name SB16.DLL libpath "$W/hxdev/LIB" lib DKRNL32.lib op q, map=SB16, implib=SB16 @sb16.exp
ls -l SB16.DLL
