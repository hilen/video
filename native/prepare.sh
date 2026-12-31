set -eu
cd target/input
fetch() {
    file=${1##*/}
    test -f "$file" || curl -fsSL --retry 2 "$1" -o "$file"
    printf '%s  %s\n' "$2" "$file" | shasum -a 256 -c -
    tar xf "$file"
}
fetch https://ffmpeg.org/releases/ffmpeg-9.0.tar.xz 7f607a00dd0d28a729d5a4811205812eef01cf6ef6155025febb6f36a9062d52
fetch https://musl.libc.org/releases/musl-1.2.5.tar.gz a9a118bbe84d8764da0ea0d28b3ab3fae8477fc7e4085d90102b8596fc7c75e4
fetch https://downloads.videolan.org/pub/videolan/dav1d/1.5.2/dav1d-1.5.2.tar.xz cce88ebcffd3f790bde49caa75f97b9cc2dd54ca8f57e38c62707266ec71bc4e
mkdir -p ../licenses
cp ffmpeg-9.0/COPYING.LGPLv2.1 ../licenses/ffmpeg
cp musl-1.2.5/COPYRIGHT ../licenses/musl
cp dav1d-1.5.2/COPYING ../licenses/dav1d
cd ffmpeg-9.0
sed 's/^enabled libdav1d .*require_pkg_config.*/enabled libdav1d \&\& enable libdav1d/' configure > configure-video.sh
sed -i '' 's/1000000000.0L/1000000000.0/' libavutil/avsscanf.c
sed -i '' 's/(uintptr_t)av_log_default_callback/0/' libavutil/log.c
sed -i '' '/^#elif defined(BITINT_MAXWIDTH)/s/.*/#elif 0/' libavutil/int128.h
sed -i '' '/^    if (!\*control) {/,/^    }/c\
    char expected = 0; if (__atomic_compare_exchange_n(control, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {\
        routine();\
        __atomic_store_n(control, 2, __ATOMIC_RELEASE);\
    } else {\
        while (__atomic_load_n(control, __ATOMIC_ACQUIRE) != 2) {}\
    }
' libavutil/thread.h
cat >> ../musl-1.2.5/include/math.h <<'END'
#undef isinf
#undef isnan
#undef isfinite
#undef isnormal
#undef fpclassify
#define isinf __builtin_isinf
#define isnan __builtin_isnan
#define isfinite __builtin_isfinite
#define isnormal __builtin_isnormal
#define fpclassify(x) __builtin_fpclassify(FP_NAN,FP_INFINITE,FP_NORMAL,FP_SUBNORMAL,FP_ZERO,x)
END
sed -i '' 's/^#define errno .*/extern _Atomic int video_errno;\
#define errno video_errno/' ../musl-1.2.5/include/errno.h
