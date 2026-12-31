set -eu
root=$PWD
input=$root/target/input
ff=$input/ffmpeg-9.0
dav=$input/dav1d-1.5.2
musl=$input/musl-1.2.5
arch=$1
case $arch in
 arm64) cpu=aarch64; flags="--target=aarch64-linux-gnu -fPIE -fdirect-access-external-data -ffixed-x18 -fsigned-char -fstack-clash-protection -mno-outline-atomics -mfix-cortex-a53-835769" ;;
 x86_64) cpu=x86_64; flags="--target=x86_64-linux-gnu -fPIE -mno-red-zone -fdirect-access-external-data" ;;
 wasm32) cpu=i386; flags="--target=wasm32-wasip1-threads -matomics -mbulk-memory -pthread" ;;
esac
mkdir -p target/$arch
cd target/$arch
mkdir -p include/bits
link="-fuse-ld=lld -nostdlib -Wl,--unresolved-symbols=ignore-all"
if test "$arch" = wasm32; then
    mkdir -p tools
    ln -sf /usr/bin/clang tools/clang
    ln -sf "$(command -v lld)" tools/wasm-ld
    export PATH="$PWD/tools:$PATH"
    link="-nostdlib -Wl,--no-entry,--allow-undefined -B$PWD/tools"
fi
sed -f "$musl/tools/mkalltypes.sed" "$musl/arch/$cpu/bits/alltypes.h.in" "$musl/include/alltypes.h.in" > include/bits/alltypes.h
flags="$flags -O0 -ffreestanding -fno-stack-protector -fno-math-errno -fno-jump-tables -fno-omit-frame-pointer -ffunction-sections -fdata-sections -fvisibility=hidden -nostdinc -I$PWD/include -I$musl/arch/$cpu -I$musl/arch/generic -I$musl/include -isystem $(clang -print-resource-dir)/include -I$dav/include -U__linux__ -DNDEBUG"
if test ! -f ffbuild/config.mak; then
    sh "$ff/configure-video.sh" --enable-cross-compile --target-os=none --arch=generic --cc=clang --ar=llvm-ar --nm=llvm-nm --ranlib=llvm-ranlib \
      --extra-cflags="$flags" --extra-ldflags="$flags $link" \
      --disable-pic --disable-autodetect --disable-asm --disable-inline-asm --disable-programs --disable-doc --disable-debug --disable-optimizations --disable-pthreads --disable-network --disable-everything --disable-avdevice --disable-avfilter --disable-iconv --disable-symver --enable-libdav1d \
      --enable-demuxer=mov,matroska,avi,mpegts --enable-parser=h264,hevc,av1,flac,aac,mpegaudio,vp9,opus --enable-decoder=h264,hevc,libdav1d,ffv1,flac,aac,mp3,opus,vp8,vp9,vorbis,pcm_s16le,pcm_s24le,pcm_s32le,pcm_f32le,mpeg4,mjpeg,prores
fi
if grep -q "HAVE_GMTIME_R 0" config.h; then sed -i "" "s/HAVE_GMTIME_R 0/HAVE_GMTIME_R 1/;s/HAVE_LOCALTIME_R 0/HAVE_LOCALTIME_R 1/" config.h; fi
if grep -q "HAVE_SYSCTL 1" config.h; then sed -E -i "" "/^#define HAVE_ACCESS /,/^#define HAVE_USLEEP /{ /HAVE_POSIX_MEMALIGN|HAVE_LOCALTIME_R|HAVE_GMTIME_R/!s/ 1$/ 0/; };s/HAVE_INT128 1/HAVE_INT128 0/" config.h; fi
make -j10 libavformat/libavformat.a libavcodec/libavcodec.a libavutil/libavutil.a libswscale/libswscale.a libswresample/libswresample.a > build.log 2>&1 || { grep -E "error:|\*\*\*" build.log | head -15; exit 1; }
mkdir -p dav
cat > dav/config.h <<'END'
#define CONFIG_8BPC 1
#define CONFIG_16BPC 1
#define HAVE_POSIX_MEMALIGN 1
#define HAVE_ASM 0
#define ARCH_X86 0
#define ARCH_X86_64 0
#define ARCH_AARCH64 0
#define ARCH_ARM 0
#define CONFIG_LOG 0
#define CONFIG_BITDEPTH_8 1
#define CONFIG_BITDEPTH_16 1
#define ENDIANNESS_BIG 0
END
echo '#define DAV1D_VERSION "1.5.2"' > dav/vcs_version.h
for src in "$dav"/src/*.c; do
    name=$(basename "$src" .c)
    case $name in
        *_tmpl) depths="8 16" ;;
        *) depths=0 ;;
    esac
    for bit in $depths; do
        def=
        if test "$bit" != 0; then def="-DBITDEPTH=$bit"; fi
        if test "dav/$name$bit.o" -nt ffbuild/config.mak && test "dav/$name$bit.o" -nt "$src" && test "dav/$name$bit.o" -nt "$musl/include/errno.h"; then continue; fi
        clang $flags -std=c11 -D_GNU_SOURCE -Idav -I"$dav" $def -c "$src" -o "dav/$name$bit.o"
    done
done
clang $flags -std=c11 -I. -I"$ff" -c "$root/native/bindings.c" -o bindings.o
exports=$(sed -nE 's/^.*[ *]([a-z0-9_]+)\(.*/-u \1/p' "$root/native/video_bindings.h")
mkdir -p libc
m="$musl/src"
sed -e '/#include "syscall.h"/d' -e '/^extern /,$d' "$m/internal/stdio_impl.h" > libc/stdio_impl.h
cat >> libc/stdio_impl.h <<'END'
#define ferror(f) ((f)->flags & F_ERR)
#endif
END
sed -e 's/long double/double/g;s/LDBL_/DBL_/g;s/frexpl/frexp/g;s/signbit(/__builtin_signbit(/g;s/strerror(errno)/"error"/g;s/__fwritex((void \*)s, l, f)/f->write(f, (const unsigned char *)s, l)/' \
    -e '/FLOCK(f);/,/FUNLOCK(f);/c\
    f->wpos = f->wbase = f->buf; ret = printf_core(f, fmt, \&ap2, nl_arg, nl_type);
' "$m/stdio/vfprintf.c" > libc/print.c
sed 's/#include "atomic.h"/#define a_ctz_l __builtin_ctzl/; /weak_alias/d' "$m/stdlib/qsort.c" > libc/sort.c
for unit in "$root"/native/support.c "$root"/native/scan.c libc/print.c libc/sort.c "$m/stdlib/qsort_nr.c" "$m/stdlib/bsearch.c" "$m/ctype/isdigit.c" "$m/stdio/vsnprintf.c" "$m/stdio/snprintf.c" "$m/math/scalbn.c" "$m/math/frexp.c" "$m/time/"__{secs_to_tm,tm_to_secs,year_to_secs,month_to_secs}.c "$m/string/"{strnlen,strchrnul,strspn,strcspn,strcpy,stpcpy,strncmp,strstr}.c; do
    clang $flags -std=c11 -D__qsort_r=qsort_r -Wno-shift-op-parentheses -D__strchrnul=strchrnul -D__stpcpy=stpcpy -Dhidden= -D_GNU_SOURCE -Dweak_alias\(a,b\)= -Ilibc -I"$m/time" -I. -I"$ff" -c "$unit" -o "libc/$(basename "$unit" .c).o"
done
if test "$arch" = wasm32; then
    lld -flavor wasm -r bindings.o libc/*.o lib*/*.a dav/*.o -o all.o
else
    ld.lld -r -T "$root/native/sections.ld" --gc-sections $exports bindings.o libc/*.o lib*/*.a dav/*.o -o all.o
fi
llvm-nm -u all.o | awk '{print $NF}' | xargs
cp all.o "$root/native/codecs-$arch.o"
