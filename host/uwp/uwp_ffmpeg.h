/* (longshot) The UWP build ships no FFmpeg (no libavcodec/libswscale in the console package), but host/nn_video.c
   still uses their types and a little of their API for the VP8/VP9 path and the picture plumbing. AV1, which is what
   OoT's movies use, is decoded by Media Foundation (host/mf_av1.c) and needs none of FFmpeg beyond the packet/frame
   structures below, which are provided here as working stand-ins.

   Only the surface nn_video.c touches is declared. The VP8/VP9 decoders are not available (avcodec_find_decoder
   returns nothing), exactly as the non-Windows build reports them when FFmpeg lacks them. swscale supports the one
   conversion the movie pools use: NV12 to RGBA. Everything else is the shape of the real API, kept so nn_video.c
   compiles unchanged. */
#ifndef LONGSHOT_UWP
#error "uwp_ffmpeg.h is the UWP stand-in for libavcodec/libswscale; include the real FFmpeg headers elsewhere"
#endif

#ifndef UWP_FFMPEG_H
#define UWP_FFMPEG_H

#include <stdint.h>
#include <stddef.h>
#include <errno.h>   /* EAGAIN, for AVERROR(EAGAIN) in nn_video.c */

#ifdef __cplusplus
extern "C" {
#endif

enum AVCodecID {
    AV_CODEC_ID_NONE,
    AV_CODEC_ID_VP8,
    AV_CODEC_ID_VP9,
    AV_CODEC_ID_AV1,
};

enum AVPixelFormat {
    AV_PIX_FMT_NONE = -1,
    AV_PIX_FMT_YUV420P,
    AV_PIX_FMT_YUVA420P,
    AV_PIX_FMT_NV12,
    AV_PIX_FMT_RGBA,
};

typedef struct AVPacket {
    uint8_t *data;
    int size;
    int64_t pts;
    void *opaque;   /* (the allocation behind data, freed by av_packet_free) */
} AVPacket;

typedef struct AVFrame {
    int width, height;
    int format;      /* enum AVPixelFormat */
    int64_t pts;
    uint8_t *data[8];
    int linesize[8];
} AVFrame;

typedef struct AVCodec {
    const char *name;
} AVCodec;

typedef struct AVCodecContext {
    const AVCodec *codec;
    int thread_count;
} AVCodecContext;

struct SwsContext;

#define AVERROR(e) (-(e))
#define AV_INPUT_BUFFER_PADDING_SIZE 64
#define SWS_BILINEAR 2

/* the codec's find/open/close and the packet/frame plumbing nn_video.c uses */
const AVCodec *avcodec_find_decoder(enum AVCodecID id);
const AVCodec *avcodec_find_decoder_by_name(const char *name);
AVCodecContext *avcodec_alloc_context3(const AVCodec *codec);
int avcodec_open2(AVCodecContext *ctx, const AVCodec *codec, void *options);
void avcodec_free_context(AVCodecContext **ctx);
int avcodec_send_packet(AVCodecContext *ctx, const AVPacket *pkt);
int avcodec_receive_frame(AVCodecContext *ctx, AVFrame *frame);
void avcodec_flush_buffers(AVCodecContext *ctx);

AVPacket *av_packet_alloc(void);
void av_packet_free(AVPacket **pkt);
int av_new_packet(AVPacket *pkt, int size);
AVFrame *av_frame_alloc(void);
void av_frame_unref(AVFrame *frame);
void av_frame_free(AVFrame **frame);

/* swscale: the movie pool's NV12 -> RGBA conversion (OoT's movies are read back as NV12, but the RGBA reader is kept
   working for any game that asks for it) */
struct SwsContext *sws_getContext(int srcW, int srcH, enum AVPixelFormat srcFormat, int dstW, int dstH,
                                  enum AVPixelFormat dstFormat, int flags, void *srcFilter, void *dstFilter,
                                  const double *param);
int sws_scale(struct SwsContext *c, const uint8_t *const srcSlice[], const int srcStride[], int srcSliceY,
              int srcSliceH, uint8_t *const dst[], const int dstStride[]);
void sws_freeContext(struct SwsContext *c);

#ifdef __cplusplus
}
#endif

#endif /* UWP_FFMPEG_H */
