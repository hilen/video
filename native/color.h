#pragma once
#include <libavcodec/avcodec.h>
#include <libswscale/swscale.h>

static int channel(int y, int delta) {
    return av_clip_uint8((y + delta + 1) >> 1);
}

// Round half units only after combining luma and chroma.
static void video_rgba(const AVFrame *f, uint8_t *out) {
    int space = f->colorspace == AVCOL_SPC_UNSPECIFIED ? SWS_CS_DEFAULT : f->colorspace;
    const int *matrix = sws_getCoefficients(space);
    int full = f->color_range == AVCOL_RANGE_JPEG;
    int cy = full ? 8192 : (65536 * 255 / 219 + 4) >> 3;
    int c[4];
    for (int i = 0; i < 4; i++) {
        int value = i < 2 ? matrix[i] : -matrix[i];
        if (full) value = value * 224 / 255;
        c[i] = (value + 4) >> 3;
    }
    for (int row = 0; row < f->height; row++) {
        const uint8_t *luma = f->data[0] + (ptrdiff_t)row * f->linesize[0];
        const uint8_t *cb = f->data[1] + (ptrdiff_t)(row / 2) * f->linesize[1];
        const uint8_t *cr = f->data[2] + (ptrdiff_t)(row / 2) * f->linesize[2];
        for (int x = 0; x < f->width; x++) {
            int y = ((luma[x] - (full ? 0 : 16)) * cy) >> 12;
            int u = cb[x / 2] - 128;
            int v = cr[x / 2] - 128;
            *out++ = channel(y, v * c[0] >> 12);
            *out++ = channel(y, (u * c[2] >> 12) + (v * c[3] >> 12));
            *out++ = channel(y, u * c[1] >> 12);
            *out++ = 255;
        }
    }
}
