#include <errno.h>
#include <stdint.h>
#include <libavformat/avformat.h>

typedef struct HilenFile HilenFile;
extern HilenFile *hl_file_open(const char *, const char *);
extern int64_t hl_file_read(HilenFile *, uint8_t *, size_t);
extern int64_t hl_file_seek(HilenFile *, int64_t, int32_t);
extern void hl_file_drop(HilenFile *);

static int video_read(void *file, uint8_t *buffer, int count) {
    int64_t n = hl_file_read(file, buffer, count);
    return n < 0 ? AVERROR(EIO) : n == 0 ? AVERROR_EOF : (int)n;
}

static int64_t video_seek(void *file, int64_t offset, int mode) {
    if (mode == AVSEEK_SIZE) {
        int64_t old = hl_file_seek(file, 0, SEEK_CUR);
        if (old < 0) return AVERROR(EIO);
        int64_t end = hl_file_seek(file, 0, SEEK_END);
        if (hl_file_seek(file, old, SEEK_SET) != old) return AVERROR(EIO);
        return end;
    }
    return hl_file_seek(file, offset, mode & ~AVSEEK_FORCE);
}

static void drop_io(AVIOContext *io) {
    hl_file_drop(io->opaque);
    av_freep(&io->buffer);
    avio_context_free(&io);
}

AVFormatContext *vid_open(const char *path) {
    HilenFile *file = hl_file_open(path, "rb");
    if (!file) return NULL;
    unsigned char *buffer = av_malloc(32768);
    AVIOContext *io = buffer ? avio_alloc_context(buffer, 32768, 0, file, video_read, NULL, video_seek) : NULL;
    if (!io) {
        av_free(buffer);
        hl_file_drop(file);
        return NULL;
    }
    AVFormatContext *input = avformat_alloc_context();
    if (!input) {
        drop_io(io);
        return NULL;
    }
    input->pb = io;
    input->flags |= AVFMT_FLAG_CUSTOM_IO;
    if (avformat_open_input(&input, NULL, NULL, NULL) < 0) {
        drop_io(io);
        return NULL;
    }
    return input;
}

void vid_close(AVFormatContext *input) {
    AVIOContext *io = input->pb;
    avformat_close_input(&input);
    drop_io(io);
}
