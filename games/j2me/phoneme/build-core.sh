#!/bin/sh
set -eu
export MEHOME=${MEHOME:-/source/runtime} JVMBuildSpace=/tmp/cldc
export JVMWorkSpace="$MEHOME/cldc" TOOLS_DIR="$MEHOME/tools"
# The x86 host generator uses Debian's 32-bit multilib headers.
if [ ! -e /usr/include/asm ]; then ln -s x86_64-linux-gnu/asm /usr/include/asm; fi
export PATH="$JDK_DIR/bin:$PATH"
export PCSL_OUTPUT_DIR=/tmp/pcsl MIDP_OUTPUT_DIR=/tmp/midp
export PCSL_PLATFORM=linux_arm_gcc
export CLDC_DIST_DIR="$JVMBuildSpace/linux_arm_926/dist"
arm=/tmp/arm-tools
flags="-mcpu=arm926ej-s -marm -mfloat-abi=soft -fno-pie -ffunction-sections -fdata-sections"
mkdir -p "$arm/bin" /out
for tool in gcc g++ as ar ld objcopy objdump nm strip ranlib; do
    ln -sf "/usr/bin/arm-linux-gnueabi-$tool" "$arm/bin/$tool"
done
# One job: its modules copy shared headers again while others compile.
make -C "$MEHOME/pcsl" -j1 PCSL_PLATFORM=linux_i386_gcc NETWORK_MODULE=bsd/generic CFLAGS="-c -m32 -O2 -I/usr/include/x86_64-linux-gnu" LD_FLAGS=-m32
make -C "$MEHOME/pcsl" -j1 NETWORK_MODULE=bsd/generic GNU_TOOLS_DIR="$arm" PCSL_EXTRA_CFLAGS="$flags"
make -C "$JVMWorkSpace/build/linux_arm_926" product GNU_TOOLS_DIR="$arm" GCC_VERSION= \
    USE_LIBFLOAT=false ALWAYS_LSW_FIRST_FOR_DOUBLE=true ENABLE_TIMER_THREAD=false ENABLE_NPCE=false \
    ENABLE_PCSL=true ENABLE_ISOLATES=false ENABLE_WTK_PROFILER=false ENABLE_JAVA_DEBUGGER=false \
    BAREBONE_LINUX_TARGET=true ENABLE_COMPILATION_WARNINGS=true host_arch=i386 \
    PREVERIFY_ORIGINAL=/port/preverify.py USER_CFLAGS="-w -std=gnu++98 -fpermissive -Wno-narrowing -fno-strict-aliasing" PARALLEL_ARGS=-j8
build_midp() {
    make -C "$MEHOME/midp/build/linux_fb_gcc" -j1 midp "$MIDP_OUTPUT_DIR/obj/arm/runMidlet.o" \
        TARGET_CPU=arm GNU_TOOLS_DIR="$arm" USE_MULTIPLE_ISOLATES=false USE_LIBFLOAT=false \
        USE_JPEG=true JPEG_DIR="$MEHOME/jpeg" USE_JSR_120=false USE_JSR_184=false USE_LINKS=false USE_SDL_ABB="$1" \
        CMDLINE_CFLAGS="-DPHONEME_EAPP -I/port/platform -I$MEHOME/midp/src/events/mastermode_port/linux_fb/native $flags -std=gnu89 -fcommon"
    arm-linux-gnueabi-ar rcs "/out/$2" "$MIDP_OUTPUT_DIR"/obj/arm/*.o
}
build_midp true midp.a
cp "$CLDC_DIST_DIR/lib/libcldc_vm.a" /out/jvm.a
cp "$PCSL_OUTPUT_DIR"/linux_arm/lib/libpcsl*.a /out/
cp -R "$PCSL_OUTPUT_DIR/linux_arm/inc" "$MIDP_OUTPUT_DIR/lib" "$MIDP_OUTPUT_DIR/appdb" /out/
bank="$MEHOME/midp/src/media-sdl/reference/resource/soundbank"
python3 /port/compact_bank.py "$bank/TimGM6mb.sf2" /out/lib/soundbank.sf2
cp "$bank/LICENSE.TimGM6mb" /out/lib/
mkdir -p /out/network
cp "$MEHOME"/pcsl/network/stubs/pcsl_*.c /out/network/
cp "$MEHOME/pcsl/network/stubs/pcsl_network_md.h" /out/inc/
cp "$MIDP_OUTPUT_DIR/classes.zip" /out/midp-classes.zip
cp "$JVMBuildSpace/classes.zip" /out/cldc-classes.zip
cp /usr/share/common-licenses/GPL-2 /out/COPYING.phoneME
cp /usr/share/common-licenses/MPL-2.0 /out/lib/LICENSE.MPL-2.0
cp "$MEHOME/midp/src/media-sdl/reference/native/tinysoundfont/LICENSE.TinySoundFont" /out/lib/
cp "$MEHOME/midp/src/media-sdl/reference/native/fkaudio/LICENSE.minimp3" /out/lib/


export MIDP_OUTPUT_DIR=/tmp/midp-silent
build_midp false midp-silent.a
