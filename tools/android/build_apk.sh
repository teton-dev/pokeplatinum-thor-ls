#!/usr/bin/env bash
# Builds the Android APK (arm64-v8a).
#
# Requirements: Android NDK r26+ (ANDROID_NDK_HOME), Android SDK (ANDROID_HOME) and
# Gradle 8.9+ on PATH, plus the usual PC-port host tools (python3, gcc, ninja, nasm,
# flex, bison, cmake, libpng, gcc-arm-none-eabi for asset scripts). Run `make meson` once first.
#
# The APK contains code only. Game files are extracted from the player's own ROM on
# first launch, exactly like the PC releases.
#
# HEARTGOLD_LIB=<the HGSS fork's build_android/meson/main.so> builds SinjohDS (Platinum and HGSS in one app,
# docs/thor/dev/merge-apps.md) instead of Eterna: this game's library goes in as libplatinum.so and that one as
# libheartgold.so (the Gradle flavour "sinjohds"). Build the HGSS fork's APK first to have its main.so.
set -euo pipefail

# (pwd -W under MSYS2: S:/... paths, which the native Windows meson, cmake and NDK read; elsewhere plain pwd)
ROOT=$(cd "$(dirname "$0")/../.." && { pwd -W 2>/dev/null || pwd; })
BUILD=${BUILD_ANDROID:-$ROOT/build_android}
API=29
ABI=arm64-v8a
SDL_VERSION=${SDL_VERSION:-2.30.11}
ENET_VERSION=${ENET_VERSION:-v1.3.18}
NDK=${ANDROID_NDK_HOME:?Set ANDROID_NDK_HOME to your Android NDK}
# The NDK's host: darwin-x86_64 (universal), linux-x86_64, or windows-x86_64 under MSYS2 (docs/thor/dev/desktop-windows.md)
case "$(uname -s)" in
MSYS*|MINGW*|UCRT*|CLANG*) HOST_DEFAULT=windows-x86_64 ;;
*) HOST_DEFAULT=$(uname -s | tr A-Z a-z)-x86_64 ;;
esac
TOOLCHAIN=$NDK/toolchains/llvm/prebuilt/${NDK_HOST_TAG:-$HOST_DEFAULT}
# On Windows the NDK's per-API compiler names are .cmd wrappers: call clang itself with the target, and the tools by .exe
if [ -f "$TOOLCHAIN/bin/clang.exe" ]; then
    EXE=.exe
    CC_ENTRY="[toolchain / 'clang.exe', '--target=aarch64-linux-android$API']"
    CXX_ENTRY="[toolchain / 'clang++.exe', '--target=aarch64-linux-android$API']"
else
    EXE=
    CC_ENTRY="toolchain / 'aarch64-linux-android$API-clang'"
    CXX_ENTRY="toolchain / 'aarch64-linux-android$API-clang++'"
fi
DEPS=$BUILD/deps
PREFIX=$DEPS/prefix
MESON="python3 $ROOT/subprojects/meson-1.12.0/meson.py"

mkdir -p "$DEPS" "$PREFIX/lib" "$PREFIX/include"

cmake_android() {
    cmake -G Ninja \
        -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI=$ABI \
        -DANDROID_PLATFORM=android-$API \
        -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        -DCMAKE_BUILD_TYPE=Release \
        "$@"
}

# 1. SDL2 (shared library + matching Java sources)
if [ ! -f "$PREFIX/lib/libSDL2.so" ]; then
    rm -rf "$DEPS/SDL"
    git clone --depth 1 -b "release-$SDL_VERSION" https://github.com/libsdl-org/SDL "$DEPS/SDL"
    cmake_android -S "$DEPS/SDL" -B "$DEPS/SDL/build" \
        -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST=OFF \
        -DCMAKE_INSTALL_PREFIX="$PREFIX"
    cmake --build "$DEPS/SDL/build"
    cmake --install "$DEPS/SDL/build"
fi

# 2. enet (static, used by libntr's local multiplayer)
if [ ! -f "$PREFIX/lib/libenet.a" ]; then
    rm -rf "$DEPS/enet"
    git clone --depth 1 -b "$ENET_VERSION" https://github.com/lsalzman/enet "$DEPS/enet"
    cmake_android -S "$DEPS/enet" -B "$DEPS/enet/build" -DCMAKE_POSITION_INDEPENDENT_CODE=ON
    cmake --build "$DEPS/enet/build"
    cp "$DEPS/enet/build/libenet.a" "$PREFIX/lib/"
    cp -r "$DEPS/enet/include/enet" "$PREFIX/include/"
fi

# 3. Meson cross file for the NDK
cat > "$BUILD/android.ini" <<INI
[constants]
toolchain = '$TOOLCHAIN/bin'
prefix = '$PREFIX'

[binaries]
c = $CC_ENTRY
cpp = $CXX_ENTRY
ar = toolchain / 'llvm-ar$EXE'
strip = toolchain / 'llvm-strip$EXE'
nm = toolchain / 'llvm-nm$EXE'
objcopy = toolchain / 'llvm-objcopy$EXE'

[built-in options]
# The decompiled game code type-puns and relies on wrapping signed arithmetic (as the
# DS compiler allowed), so optimize without strict aliasing or signed-overflow UB
# libntr also writes across neighbouring hardware-register variables in places (like the
# DS register file), which FORTIFY would abort on.
# A plain char is unsigned on arm64 but was signed on the DS (mwcc's -char signed) and is on
# the x86 desktop builds, so make it signed here too.
c_args = ['-I' + prefix / 'include', '-fno-strict-aliasing', '-fwrapv', '-fsigned-char', '-U_FORTIFY_SOURCE']
cpp_args = ['-I' + prefix / 'include', '-fno-strict-aliasing', '-fwrapv', '-fsigned-char', '-U_FORTIFY_SOURCE']
c_link_args = ['-L' + prefix / 'lib']
cpp_link_args = ['-L' + prefix / 'lib']

[host_machine]
# Really android/aarch64; the NDK compiler targets that no matter what meson is told.
# - system: meson forces -fPIE on every target for 'android', which breaks linking the
#   static libraries into libmain.so. Everything is built with -fPIC instead.
# - cpu: meson refuses NASM for non-x86 hosts, and the project declares NASM (only DS
#   builds use it). Same workaround as the NX target.
system = 'linux'
cpu_family = 'x86_64'
cpu = 'x86_64'
endian = 'little'
INI

# 4. libmain.so
if [ ! -f "$BUILD/meson/build.ninja" ]; then
    # The PC builds compile without optimization; a handheld CPU can't absorb that
    $MESON setup -Dbuild_target=android -Doptimization=2 ${POKEBW2:+-Dpokebw2=$POKEBW2} \
        --native-file="$ROOT/meson/native.ini" \
        --cross-file="$BUILD/android.ini" \
        -- "$BUILD/meson"
fi
# -k 0: report every failing file in one go instead of stopping at the first
$MESON compile -C "$BUILD/meson" --ninja-args=-k,0 main

# 5. Assemble the Gradle project
APP=$ROOT/android/app/src/main
JNI=$APP/jniLibs/$ABI
if [ -n "${HEARTGOLD_LIB:-}" ]; then
    [ -f "$HEARTGOLD_LIB" ] || { echo "HEARTGOLD_LIB: no such file: $HEARTGOLD_LIB" >&2; exit 1; }
    FLAVOR=sinjohds
else
    FLAVOR=eterna
fi
# The game libraries go in the flavour's own jniLibs (SDL2, which both use, in main's)
FLAVOR_JNI=$ROOT/android/app/src/$FLAVOR/jniLibs/$ABI
rm -rf "$ROOT/android/app/src/eterna/jniLibs" "$ROOT/android/app/src/sinjohds/jniLibs" "$JNI/libmain.so"
mkdir -p "$JNI" "$FLAVOR_JNI" "$APP/assets" "$APP/java/org/libsdl"
if [ "$FLAVOR" = sinjohds ]; then
    "$TOOLCHAIN/bin/llvm-strip$EXE" --strip-unneeded -o "$FLAVOR_JNI/libplatinum.so" "$BUILD/meson/main.so"
    "$TOOLCHAIN/bin/llvm-strip$EXE" --strip-unneeded -o "$FLAVOR_JNI/libheartgold.so" "$HEARTGOLD_LIB"
else
    "$TOOLCHAIN/bin/llvm-strip$EXE" --strip-unneeded -o "$FLAVOR_JNI/libmain.so" "$BUILD/meson/main.so"
fi
cp "$PREFIX/lib/libSDL2.so" "$JNI/"
rm -rf "$APP/java/org/libsdl/app"
cp -r "$DEPS/SDL/android-project/app/src/main/java/org/libsdl/app" "$APP/java/org/libsdl/"
# Wi-Fi settings placeholder written by the port itself (not DS firmware)
cp "$ROOT/res/pc_port/dwc_nv.bin" "$APP/assets/firmware.bin"
# License notices of everything linked in (THIRD_PARTY_LICENSES.md)
"$ROOT/tools/scripts/copy_licenses.sh" "$APP/assets/licenses"

# 6. APK
TASK=assemble$(echo "${FLAVOR:0:1}" | tr a-z A-Z)${FLAVOR:1}Release
(cd "$ROOT/android" && gradle --no-daemon "$TASK")
echo "APK: $ROOT/android/app/build/outputs/apk/$FLAVOR/release/app-$FLAVOR-release.apk"
