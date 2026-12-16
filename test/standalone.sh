#!/bin/sh
# platform: macOS-only -- offline source build with Apple command-line tools
#   usage: AVXEMU_RECAULK_PREFIX=/absolute/prefix sh test/standalone.sh
set -eu
cd "$(dirname "$0")/.."
prefix=${AVXEMU_RECAULK_PREFIX:?set AVXEMU_RECAULK_PREFIX to a local Recaulk installation}
t=$(mktemp -d "${TMPDIR:-/tmp}/avxemu-source.XXXXXX")
trap 'rm -rf "$t"' EXIT
unset CMAKE_GENERATOR CMAKE_PREFIX_PATH MavericksShipyard_DIR SHIPYARD_SCRIPTS CMAKE_TOOLCHAIN_FILE \
    CPATH C_INCLUDE_PATH LIBRARY_PATH CFLAGS CPPFLAGS LDFLAGS CC ASM
mkdir "$t/bin"
for tool in curl wget git shipyard-cmake shipyard-ctest; do
    printf '#!/bin/sh\necho "$0" >> "$FORBIDDEN"\nexit 1\n' > "$t/bin/$tool"
    chmod +x "$t/bin/$tool"
done
export FORBIDDEN="$t/forbidden" PATH="$t/bin:$PATH"
configure() {
    cmake -G "Unix Makefiles" -S . -B "$t/build" -DAVXEMU_STANDALONE=ON \
        -DCMAKE_C_COMPILER=/usr/bin/clang -DCMAKE_ASM_COMPILER=/usr/bin/clang \
        -DCMAKE_DISABLE_FIND_PACKAGE_MavericksShipyard=TRUE \
        -DAVXEMU_RECAULK_PREFIX="$prefix" "$@"
}
reject() {
    pattern=$1
    shift
    if configure --fresh "$@" > "$t/log" 2>&1; then
        echo "expected configure to reject $*" >&2
        exit 1
    fi
    grep -F "$pattern" "$t/log" || { cat "$t/log"; exit 1; }
}
reject AVXEMU_RECAULK_PREFIX -DAVXEMU_RECAULK_PREFIX=
reject AVXEMU_BUILD_UPDATER -DAVXEMU_BUILD_UPDATER=ON
reject x86-64 -DCMAKE_OSX_ARCHITECTURES=arm64
mkdir -p "$t/incomplete/include/recaulk"
reject math.h -DAVXEMU_RECAULK_PREFIX="$t/incomplete"
mkdir "$t/incomplete/include/recaulk/recaulk"
touch "$t/incomplete/include/recaulk/math.h" "$t/incomplete/include/recaulk/recaulk/_names_math.h"
reject librecaulk.a -DAVXEMU_RECAULK_PREFIX="$t/incomplete"
mkdir "$t/incomplete/lib"
ln -s "$prefix/lib/librecaulk.a" "$t/incomplete/lib/librecaulk.a"
printf '#include_next <math.h>\n' > "$t/incomplete/include/recaulk/math.h"
reject ___recaulk_fma_software -DAVXEMU_RECAULK_PREFIX="$t/incomplete"
configure --fresh
b="$t/build"
cmake --build "$b" --parallel "${JOBS:-2}"
for obj in "$b/CMakeFiles/avxemu_asm.dir/src/selftest.c.o" \
           "$b/CMakeFiles/avxemu_core.dir/src/softfma.c.o" "$b/test/CMakeFiles/t_exec.dir/__/src/softfma.c.o"; do
    nm -u "$obj" > "$t/refs"
    grep -x ___recaulk_fma_software "$t/refs"
    if grep -Ex '_fma|___recaulk_fma' "$t/refs"; then exit 1; fi
done
"$b/test/fma-cancel"
sh test/corpus-disassembly-test.sh "$b/test"
ctest --test-dir "$b" --output-on-failure --no-tests=error -L 'hermetic|replay' --output-junit "$t/required.xml"
if grep '<skipped' "$t/required.xml"; then echo "Required test skipped" >&2; exit 1; fi
ctest --test-dir "$b" --output-on-failure -LE 'hermetic|replay'
cmake --install "$b" --prefix "$t/stage"
mv "$t/stage" "$t/moved"
lib="$t/moved/lib/libavxemu.dylib"
lipo -info "$lib" | grep "is architecture: x86_64$"
otool -l "$lib" | awk '
    $1 == "cmd" { version = ($2 == "LC_VERSION_MIN_MACOSX" || $2 == "LC_BUILD_VERSION") }
    version && ($1 == "version" || $1 == "minos") && $2 == "10.9" { ok=1 }
    END { exit !ok }'
nm "$lib" > "$t/symbols"
grep ' [Tt] ___recaulk_fma_software$' "$t/symbols"
if grep -E ' (_fma|___recaulk_fma|___recaulk_fma_hardware)$' "$t/symbols"; then exit 1; fi
sh test/own-text.sh "$lib" "$b/objects/asm.txt"
otool -L "$lib" > "$t/loads"
grep -F '@rpath/libavxemu.dylib' "$t/loads"
if tail -n +2 "$t/loads" | grep -Ev '^[[:space:]]*(@rpath/libavxemu\.dylib |/usr/lib/|/System/Library/)'; then exit 1; fi
mv "$b/libavxemu.dylib" "$t/original.dylib"
DYLD_LIBRARY_PATH="$t/moved/lib" "$b/test/image-live-linked" shared
if [ -s "$FORBIDDEN" ]; then cat "$FORBIDDEN"; exit 1; fi

# spec: DEVELOPING.md -- exercise the contributor commands without disturbing an existing local build.
work="$t/contributor build"
mkdir "$work"
cp -R CMakeLists.txt Makefile UPSTREAM_VERSION cmake src test build "$work/"
cd "$work"
CMAKE_BUILD_PARALLEL_LEVEL="${JOBS:-2}" /usr/bin/make test
test -f out/lib/libavxemu.dylib
obj/test/fma-cancel
/usr/bin/make clean
test ! -e obj
test ! -e out
if [ -s "$FORBIDDEN" ]; then cat "$FORBIDDEN"; exit 1; fi
