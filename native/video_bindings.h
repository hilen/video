#pragma once
#include <stdbool.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

static AVFormatContext *vid_open(const char *path) {
    AVFormatContext *input = NULL;
    AVDictionary *options = NULL;
    if (av_dict_set(&options, "protocol_whitelist", "file", 0) < 0) return NULL;
    int status = avformat_open_input(&input, path, NULL, &options);
    av_dict_free(&options);
    return status < 0 ? NULL : input;
}
static void vid_close(AVFormatContext *input) { avformat_close_input(&input); }
static int vid_info(AVFormatContext *input) { return avformat_find_stream_info(input, NULL); }
static int vid_stream(AVFormatContext *input, bool audio) {
    return av_find_best_stream(input, audio ? AVMEDIA_TYPE_AUDIO : AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
}
static AVStream *vid_track(AVFormatContext *input, int index) { return input->streams[index]; }
static int vid_num(AVStream *s) { return s->time_base.num; }
static int vid_den(AVStream *s) { return s->time_base.den; }
static double vid_rate(AVStream *s) { return s->avg_frame_rate.den ? av_q2d(s->avg_frame_rate) : 0; }
static const char *vid_name(AVStream *s) { return avcodec_get_name(s->codecpar->codec_id); }
static AVCodecContext *vid_context(AVStream *s) {
    return avcodec_alloc_context3(avcodec_find_decoder(s->codecpar->codec_id));
}
static int vid_parameters(AVCodecContext *c, AVStream *s) {
    c->pkt_timebase = s->time_base;
    return avcodec_parameters_to_context(c, s->codecpar);
}
static int vid_start(AVCodecContext *c) { return avcodec_open2(c, c->codec, NULL); }
static void vid_free_codec(AVCodecContext *c) { avcodec_free_context(&c); }
static void vid_free_packet(AVPacket *p) { av_packet_free(&p); }
static void vid_free_frame(AVFrame *f) { av_frame_free(&f); }
static int vid_index(AVPacket *p) { return p->stream_index; }
static int vid_flush(AVCodecContext *c) { return avcodec_send_packet(c, NULL); }
static int vid_eof(void) { return AVERROR_EOF; }
static int vid_again(void) { return AVERROR(EAGAIN); }
static int vid_backward(void) { return AVSEEK_FLAG_BACKWARD; }
static int64_t vid_pts(AVFrame *f) { return f->best_effort_timestamp; }
static bool vid_has_pts(AVFrame *f) { return f->best_effort_timestamp != AV_NOPTS_VALUE; }
static int64_t vid_duration(AVFrame *f) { return f->duration; }
static int vid_width(AVFrame *f) { return f->width; }
static int vid_height(AVFrame *f) { return f->height; }
static int vid_samples(AVFrame *f) { return f->nb_samples; }
static int vid_channels(AVFrame *f) { return f->ch_layout.nb_channels; }
static int vid_sample_rate(AVFrame *f) { return f->sample_rate; }

static struct SwsContext *vid_scaler(AVFrame *f, int w, int h) {
    return sws_getContext(f->width, f->height, f->format, w, h, AV_PIX_FMT_RGBA,
                          SWS_BICUBIC, NULL, NULL, NULL);
}
static int vid_colors(struct SwsContext *ctx, AVFrame *f) {
    int space = f->colorspace == AVCOL_SPC_UNSPECIFIED ? SWS_CS_DEFAULT : f->colorspace;
    const int *coeff = sws_getCoefficients(space);
    return sws_setColorspaceDetails(ctx, coeff, f->color_range == AVCOL_RANGE_JPEG,
                                     coeff, 1, 0, 65536, 65536);
}
static int vid_scale(struct SwsContext *ctx, AVFrame *f, int w, int h, uint8_t *out, size_t size) {
    if (size < (size_t)w * h * 4) return AVERROR(EINVAL);
    uint8_t *planes[4] = {out};
    int strides[4] = {w * 4};
    return sws_scale(ctx, (const uint8_t *const *)f->data, f->linesize, 0, f->height, planes, strides);
}
static SwrContext *vid_converter(AVFrame *f) {
    SwrContext *ctx = NULL;
    int status = swr_alloc_set_opts2(&ctx, &f->ch_layout, AV_SAMPLE_FMT_S16, f->sample_rate,
                                     &f->ch_layout, f->format, f->sample_rate, 0, NULL);
    return status < 0 ? NULL : ctx;
}
static int vid_convert(SwrContext *ctx, AVFrame *f, int16_t *out, size_t size) {
    uint8_t *plane = (uint8_t *)out;
    return swr_convert(ctx, &plane, size / f->ch_layout.nb_channels,
                       (const uint8_t **)f->extended_data, f->nb_samples);
}
static void vid_free_converter(SwrContext *ctx) { swr_free(&ctx); }

static struct SwsContext *vid_display_scaler(AVFrame *f) {
    return sws_getContext(f->width, f->height, f->format, f->width, f->height, AV_PIX_FMT_RGBA,
        SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, NULL, NULL, NULL);
}
static bool vid_wide(AVFrame *f) { return f->format == AV_PIX_FMT_YUV420P10LE; }
static bool vid_full(AVFrame *f) { return f->color_range == AVCOL_RANGE_JPEG; }
static bool vid_bt2020(AVFrame *f) { return f->colorspace == AVCOL_SPC_BT2020_NCL; }
static bool vid_pq(AVFrame *f) { return f->color_trc == AVCOL_TRC_SMPTE2084; }
static bool vid_hlg(AVFrame *f) { return f->color_trc == AVCOL_TRC_ARIB_STD_B67; }
static float vid_sample(AVFrame *f, int32_t plane, int32_t x, int32_t y) {
    return ((uint16_t *)(f->data[plane] + (ptrdiff_t)y * f->linesize[plane]))[x];
}

static const char *vid_decoder_name(const char *name) {
    const AVCodecDescriptor *descriptor = avcodec_descriptor_get_by_name(name);
    const AVCodec *decoder = descriptor ? avcodec_find_decoder(descriptor->id) : NULL;
    return decoder ? decoder->name : name;
}
