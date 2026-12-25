# Video

Read video frames, audio samples and thumbnails using [FFmpeg](https://ffmpeg.org/). The [manifest](hilen.toml) lists the required native libraries.

The frame tests compare exact channel values on arm64 and x64. FFmpeg rounds colors differently on these processors. Resized thumbnails use a separate conversion path.

See [export.hl](export.hl) for the public interface. Run `hl test .` from the package root with the [Hilen compiler](https://github.com/hilen/hilen).
