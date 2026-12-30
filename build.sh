#!/bin/bash
# Builds DDAccess: xinput1_3.dll (clang/lld, freestanding, i686), DDAccessSpeech.exe (Go, windows/386)
# and DDAccessSpeech64.exe (Go, windows/amd64, speaks through prism.dll).
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
OUT="${OUT:-$ROOT/out}"
mkdir -p "$OUT/obj" "$OUT/lib"
cd "$ROOT/src/dll"
for d in imports/*.def; do
  n=$(basename "$d" .def)
  llvm-dlltool -m i386 -k -d "$d" -l "$OUT/lib/$n.lib"
done
CFLAGS="--target=i686-pc-windows-msvc -O2 -ffreestanding -fno-builtin -fno-stack-protector -msse2 -mfpmath=sse -fms-extensions -Wall -Wno-unused-function -Wno-missing-braces -Wno-microsoft-cast -Wno-pointer-sign -Wno-unused-variable $EXTRA_CFLAGS"
clang --target=i686-pc-windows-msvc -c chkstk.s -o "$OUT/obj/chkstk.obj"
clang --target=i686-pc-windows-msvc -c guard.s -o "$OUT/obj/guard_s.obj"
OBJS="$OUT/obj/chkstk.obj $OUT/obj/guard_s.obj"
for c in *.c; do
  clang $CFLAGS -c "$c" -o "$OUT/obj/${c%.c}.obj"
  OBJS="$OBJS $OUT/obj/${c%.c}.obj"
done
lld-link /dll /nodefaultlib /entry:DllMain@12 /machine:x86 /def:xinput1_3.def /out:"$OUT/xinput1_3.dll" \
  /safeseh:no /subsystem:windows $OBJS "$OUT/lib/kernel32.lib" "$OUT/lib/user32.lib" "$OUT/lib/shell32.lib" "$OUT/lib/ole32.lib"
rm -f "$OUT/xinput1_3.lib" "$OUT/xinput1_3.exp"
cd "$ROOT/src/speech"
GOOS=windows GOARCH=386 CGO_ENABLED=0 go build -trimpath -ldflags "-H windowsgui -s -w" -o "$OUT/DDAccessSpeech.exe" .
cd "$ROOT/src/speech64"
GOOS=windows GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-H windowsgui -s -w" -o "$OUT/DDAccessSpeech64.exe" .
echo "Build ok: $OUT"
