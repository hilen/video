# Video

The [video library](export.hl) reads frames, audio tracks, subtitles and
thumbnails. The [movie package](export/export.hl) handles export and
streaming. These libraries can run without a view or a window.

Run `make video` on the build host to prepare the codec objects and
build the archive. The [input script](native/prepare.sh) verifies the
source archives for [FFmpeg](https://ffmpeg.org/), [dav1d](https://code.videolan.org/videolan/dav1d)
and [musl](https://musl.libc.org/). Their license files go in `target/licenses`.
Applications link the compiled archive. The codec objects require a
binary-only package release.

Run `make test` to check decoding and track selection. Build the
`images`, `playback` and `web` archives before building `export`.
Run `hl test .` from `export/tests` to check export and cancellation.
