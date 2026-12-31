#include <stdbool.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>

#include "io.c"
#include "color.h"
int vid_info(AVFormatContext *input) { return avformat_find_stream_info(input, NULL); }
int vid_stream(AVFormatContext *input, bool audio) {
    return av_find_best_stream(input, audio ? AVMEDIA_TYPE_AUDIO : AVMEDIA_TYPE_VIDEO, -1, -1, NULL, 0);
}
AVStream *vid_track(AVFormatContext *input, int index) { return input->streams[index]; }
int vid_num(AVStream *s) { return s->time_base.num; }
int vid_den(AVStream *s) { return s->time_base.den; }
double vid_rate(AVStream *s) { return s->avg_frame_rate.den ? av_q2d(s->avg_frame_rate) : 0; }
const char *vid_name(AVStream *s) { return avcodec_get_name(s->codecpar->codec_id); }
AVCodecContext *vid_context(AVStream *s) {
    return avcodec_alloc_context3(avcodec_find_decoder(s->codecpar->codec_id));
}
int vid_parameters(AVCodecContext *c, AVStream *s) {
    c->pkt_timebase = s->time_base;
    return avcodec_parameters_to_context(c, s->codecpar);
}
int vid_start(AVCodecContext *c) { c->thread_count = 1; return avcodec_open2(c, c->codec, NULL); }
void vid_free_codec(AVCodecContext *c) { avcodec_free_context(&c); }
void vid_free_packet(AVPacket *p) { av_packet_free(&p); }
void vid_free_frame(AVFrame *f) { av_frame_free(&f); }
int vid_index(AVPacket *p) { return p->stream_index; }
int vid_flush(AVCodecContext *c) { return avcodec_send_packet(c, NULL); }
int vid_eof(void) { return AVERROR_EOF; }
int vid_again(void) { return AVERROR(EAGAIN); }
int vid_backward(void) { return AVSEEK_FLAG_BACKWARD; }
int64_t vid_pts(AVFrame *f) { return f->best_effort_timestamp; }
bool vid_has_pts(AVFrame *f) { return f->best_effort_timestamp != AV_NOPTS_VALUE; }
int64_t vid_duration(AVFrame *f) { return f->duration; }
int vid_width(AVFrame *f) { return f->width; }
int vid_height(AVFrame *f) { return f->height; }
int vid_samples(AVFrame *f) { return f->nb_samples; }
int vid_channels(AVFrame *f) { return f->ch_layout.nb_channels; }
int vid_sample_rate(AVFrame *f) { return f->sample_rate; }

struct SwsContext *vid_scaler(AVFrame *f, int w, int h) {
    return sws_getContext(f->width, f->height, f->format, w, h, AV_PIX_FMT_RGBA,
                          SWS_BICUBIC, NULL, NULL, NULL);
}
int vid_colors(struct SwsContext *ctx, AVFrame *f) {
    int space = f->colorspace == AVCOL_SPC_UNSPECIFIED ? SWS_CS_DEFAULT : f->colorspace;
    const int *coeff = sws_getCoefficients(space);
    return sws_setColorspaceDetails(ctx, coeff, f->color_range == AVCOL_RANGE_JPEG,
                                     coeff, 1, 0, 65536, 65536);
}
int vid_scale(struct SwsContext *ctx, AVFrame *f, int w, int h, uint8_t *out, size_t size) {
    if (size < (size_t)w * h * 4) return AVERROR(EINVAL);
    if (w == f->width && h == f->height && !(w & 15) && !(h & 1) &&
        f->format == AV_PIX_FMT_YUV420P && !(ctx->flags & SWS_ACCURATE_RND)) {
        video_rgba(f, out);
        return h;
    }
    uint8_t *planes[4] = {out};
    int strides[4] = {w * 4};
    return sws_scale(ctx, (const uint8_t *const *)f->data, f->linesize, 0, f->height, planes, strides);
}
SwrContext *vid_converter(AVFrame *f) {
    SwrContext *ctx = NULL;
    int status = swr_alloc_set_opts2(&ctx, &f->ch_layout, AV_SAMPLE_FMT_S16, f->sample_rate,
                                     &f->ch_layout, f->format, f->sample_rate, 0, NULL);
    return status < 0 ? NULL : ctx;
}
int vid_convert(SwrContext *ctx, AVFrame *f, int16_t *out, size_t size) {
    uint8_t *plane = (uint8_t *)out;
    return swr_convert(ctx, &plane, size / f->ch_layout.nb_channels,
                       (const uint8_t **)f->extended_data, f->nb_samples);
}
void vid_free_converter(SwrContext *ctx) { swr_free(&ctx); }

struct SwsContext *vid_display_scaler(AVFrame *f) {
    return sws_getContext(f->width, f->height, f->format, f->width, f->height, AV_PIX_FMT_RGBA,
        SWS_BICUBIC | SWS_ACCURATE_RND | SWS_FULL_CHR_H_INT, NULL, NULL, NULL);
}
bool vid_wide(AVFrame *f) { return f->format == AV_PIX_FMT_YUV420P10LE; }
bool vid_full(AVFrame *f) { return f->color_range == AVCOL_RANGE_JPEG; }
bool vid_bt2020(AVFrame *f) { return f->colorspace == AVCOL_SPC_BT2020_NCL; }
bool vid_pq(AVFrame *f) { return f->color_trc == AVCOL_TRC_SMPTE2084; }
bool vid_hlg(AVFrame *f) { return f->color_trc == AVCOL_TRC_ARIB_STD_B67; }
float vid_sample(AVFrame *f, int32_t plane, int32_t x, int32_t y) {
    return ((uint16_t *)(f->data[plane] + (ptrdiff_t)y * f->linesize[plane]))[x];
}

const char *vid_decoder_name(const char *name) {
    const AVCodecDescriptor *descriptor = avcodec_descriptor_get_by_name(name);
    const AVCodec *decoder = descriptor ? avcodec_find_decoder(descriptor->id) : NULL;
    return decoder ? decoder->name : name;
}

float vid_exp(float x) { return exp(x); }
float vid_pow(float x, float y) { return pow(x, y); }

int vid_tracks(AVFormatContext *input) { return input->nb_streams; }
bool vid_audio(AVStream *s) { return s->codecpar->codec_type == AVMEDIA_TYPE_AUDIO; }
bool vid_subtitle(AVStream *s) { return s->codecpar->codec_type == AVMEDIA_TYPE_SUBTITLE; }
const char *vid_language(AVStream *s) {
    const AVDictionaryEntry *e = av_dict_get(s->metadata, "language", NULL, 0);
    return e ? e->value : "";
}
double vid_packet_start(AVPacket *p, AVStream *s) {
    return p->pts == AV_NOPTS_VALUE ? -1 : p->pts * av_q2d(s->time_base);
}
double vid_packet_length(AVPacket *p, AVStream *s) { return p->duration * av_q2d(s->time_base); }
int vid_packet_size(AVPacket *p) { return p->size; }
int vid_packet_text(AVPacket *p, AVStream *s, uint8_t *out, size_t count) {
    if (p->size <= 0 || count < (size_t)p->size) return 0;
    int start = 0, end = p->size;
    if (s->codecpar->codec_id == AV_CODEC_ID_MOV_TEXT) {
        if (end < 2) return 0;
        start = 2;
        end = 2 + p->data[0] * 256 + p->data[1];
        if (end > p->size) return 0;
    } else if (s->codecpar->codec_id == AV_CODEC_ID_ASS || s->codecpar->codec_id == AV_CODEC_ID_SSA) {
        for (int i = 0; i < 8; ++i) {
            while (start < end && p->data[start] != ',') ++start;
            if (start == end) return 0;
            ++start;
        }
    }
    int written = 0;
    for (int i = start; i < end; ++i) {
        if (p->data[i] == '\\' && i+1 < end && p->data[i+1] == 'N') {
            out[written++] = '\n';
            ++i;
        } else {
            out[written++] = p->data[i];
        }
    }
    return written;
}
