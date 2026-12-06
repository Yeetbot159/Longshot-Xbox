/* (longshot) The UWP stand-in for the libavcodec/libswscale surface host/nn_video.c uses. See uwp_ffmpeg.h.
   VP8/VP9 are not decoded here (no FFmpeg); AV1 goes through Media Foundation (host/mf_av1.c). The packet and frame
   allocations are real: dec_submit copies each AV1 submission into an AVPacket, and decode_next reads its data, size
   and pts back out. swscale converts NV12 to RGBA for the pool's RGBA reader. */
#include "uwp_ffmpeg.h"
#include <stdlib.h>
#include <string.h>

/* ---- the codec: nothing to find on UWP, so the AV1 path falls through to Media Foundation ---- */
const AVCodec *avcodec_find_decoder(enum AVCodecID id) { (void)id; return NULL; }
const AVCodec *avcodec_find_decoder_by_name(const char *name) { (void)name; return NULL; }
AVCodecContext *avcodec_alloc_context3(const AVCodec *codec) { (void)codec; return NULL; }
int avcodec_open2(AVCodecContext *ctx, const AVCodec *codec, void *options) {
    (void)ctx; (void)codec; (void)options;
    return -1;
}
void avcodec_free_context(AVCodecContext **ctx) {
    if (ctx && *ctx) { free(*ctx); *ctx = NULL; }
}
int avcodec_send_packet(AVCodecContext *ctx, const AVPacket *pkt) { (void)ctx; (void)pkt; return -1; }
int avcodec_receive_frame(AVCodecContext *ctx, AVFrame *frame) { (void)ctx; (void)frame; return -1; }
void avcodec_flush_buffers(AVCodecContext *ctx) { (void)ctx; }

/* ---- packet/frame plumbing ---- */
AVPacket *av_packet_alloc(void) {
    return (AVPacket *)calloc(1, sizeof(AVPacket));
}
int av_new_packet(AVPacket *pkt, int size) {
    if (!pkt || size < 0) return -1;
    pkt->opaque = malloc((size_t)size + AV_INPUT_BUFFER_PADDING_SIZE);
    if (!pkt->opaque) return -1;
    pkt->data = (uint8_t *)pkt->opaque;
    pkt->size = size;
    return 0;
}
void av_packet_free(AVPacket **pkt) {
    if (pkt && *pkt) { free((*pkt)->opaque); free(*pkt); *pkt = NULL; }
}
AVFrame *av_frame_alloc(void) {
    return (AVFrame *)calloc(1, sizeof(AVFrame));
}
void av_frame_unref(AVFrame *frame) {
    if (frame) memset(frame, 0, sizeof *frame);
}
void av_frame_free(AVFrame **frame) {
    if (frame && *frame) { free(*frame); *frame = NULL; }
}

/* ---- swscale: NV12 -> RGBA (BT.601, limited range) ---- */
struct SwsContext {
    int srcW, srcH, dstW, dstH;
    enum AVPixelFormat srcFormat, dstFormat;
};

struct SwsContext *sws_getContext(int srcW, int srcH, enum AVPixelFormat srcFormat, int dstW, int dstH,
                                  enum AVPixelFormat dstFormat, int flags, void *srcFilter, void *dstFilter,
                                  const double *param) {
    (void)flags; (void)srcFilter; (void)dstFilter; (void)param;
    if (srcFormat != AV_PIX_FMT_NV12 || dstFormat != AV_PIX_FMT_RGBA) return NULL;   /* the one conversion used here */
    struct SwsContext *c = (struct SwsContext *)calloc(1, sizeof *c);
    if (c) {
        c->srcW = srcW, c->srcH = srcH, c->dstW = dstW, c->dstH = dstH;
        c->srcFormat = srcFormat, c->dstFormat = dstFormat;
    }
    return c;
}

static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

int sws_scale(struct SwsContext *c, const uint8_t *const srcSlice[], const int srcStride[], int srcSliceY,
              int srcSliceH, uint8_t *const dst[], const int dstStride[]) {
    (void)srcSliceY;
    if (!c) return 0;
    if (c->srcFormat != AV_PIX_FMT_NV12 || c->dstFormat != AV_PIX_FMT_RGBA) return 0;
    const uint8_t *y = srcSlice[0], *uv = srcSlice[1];
    uint8_t *rgba = dst[0];
    const int w = c->dstW > 0 ? c->dstW : c->srcW;
    for (int row = 0; row < srcSliceH; row++) {
        uint8_t *out = rgba + (size_t)row * dstStride[0];
        for (int x = 0; x < w; x++) {
            const int u = (int)uv[(row / 2) * srcStride[1] + (x & ~1)] - 128;
            const int v = (int)uv[(row / 2) * srcStride[1] + (x & ~1) + 1] - 128;
            const int yy = ((int)y[row * srcStride[0] + x] - 16) * 298;
            out[4 * x + 0] = (uint8_t)clamp8((yy + 409 * v + 128) >> 8);
            out[4 * x + 1] = (uint8_t)clamp8((yy - 100 * u - 208 * v + 128) >> 8);
            out[4 * x + 2] = (uint8_t)clamp8((yy + 516 * u + 128) >> 8);
            out[4 * x + 3] = 0xff;
        }
    }
    return srcSliceH;
}

void sws_freeContext(struct SwsContext *c) { free(c); }
