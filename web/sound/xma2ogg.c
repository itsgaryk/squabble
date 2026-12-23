// Turns the game's sounds into Ogg Vorbis in the browser: what the importer runs ffmpeg for elsewhere.
// A program of its own (sound.wasm, see build.sh), because it holds FFmpeg's XMA decoder (LGPL 2.1).
// web/import-worker.js calls it for one sound at a time.
#include <emscripten.h>
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <stdio.h>
#include <vorbis/vorbisenc.h>

typedef struct {
    FILE* file;
    ogg_stream_state stream;
    vorbis_info info;
    vorbis_comment comment;
    vorbis_dsp_state dsp;
    vorbis_block block;
    int64_t written, wanted;  // samples; wanted 0: all there are
    int failed;
} Encoder;

static void WritePage(Encoder* e, const ogg_page* page) {
    if (fwrite(page->header, 1, (size_t)page->header_len, e->file) != (size_t)page->header_len ||
        fwrite(page->body, 1, (size_t)page->body_len, e->file) != (size_t)page->body_len)
        e->failed = 1;
}

static int Start(Encoder* e, int channels, int rate, float quality) {
    vorbis_info_init(&e->info);
    if (vorbis_encode_init_vbr(&e->info, channels, rate, quality)) return -1;
    vorbis_comment_init(&e->comment);
    vorbis_analysis_init(&e->dsp, &e->info);
    vorbis_block_init(&e->dsp, &e->block);
    ogg_stream_init(&e->stream, 1);
    ogg_packet head[3];
    vorbis_analysis_headerout(&e->dsp, &e->comment, &head[0], &head[1], &head[2]);
    for (int i = 0; i < 3; ++i) ogg_stream_packetin(&e->stream, &head[i]);
    ogg_page page;
    while (ogg_stream_flush(&e->stream, &page)) WritePage(e, &page);
    return 0;
}

static void Drain(Encoder* e) {
    ogg_packet packet;
    ogg_page page;
    while (vorbis_analysis_blockout(&e->dsp, &e->block) == 1) {
        vorbis_analysis(&e->block, NULL);
        vorbis_bitrate_addblock(&e->block);
        while (vorbis_bitrate_flushpacket(&e->dsp, &packet)) {
            ogg_stream_packetin(&e->stream, &packet);
            while (ogg_stream_pageout(&e->stream, &page)) WritePage(e, &page);
        }
    }
}

// `frame` NULL: silence. Nothing past the wanted length.
static void Add(Encoder* e, const AVFrame* frame, int64_t samples) {
    int64_t at = 0;
    if (e->wanted && samples > e->wanted - e->written) samples = e->wanted - e->written;
    while (at < samples) {
        const int n = samples - at > 1024 ? 1024 : (int)(samples - at);
        float** out = vorbis_analysis_buffer(&e->dsp, n);
        for (int c = 0; c < e->info.channels; ++c) {
            for (int i = 0; i < n; ++i) {
                float v = 0;
                if (frame && frame->format == AV_SAMPLE_FMT_FLTP) v = ((const float*)frame->extended_data[c])[at + i];
                else if (frame && frame->format == AV_SAMPLE_FMT_S16)
                    v = ((const int16_t*)frame->extended_data[0])[(at + i) * e->info.channels + c] / 32768.0f;
                else if (frame && frame->format == AV_SAMPLE_FMT_S16P)
                    v = ((const int16_t*)frame->extended_data[c])[at + i] / 32768.0f;
                out[c][i] = v;
            }
        }
        vorbis_analysis_wrote(&e->dsp, n);
        Drain(e);
        at += n;
    }
    if (samples > 0) e->written += samples;
}

// The WAV file `in` (PCM, XMA or MS ADPCM) becomes `out`, exactly `samples` long unless that is 0.
// `quality` as ffmpeg's -q:a. Returns 0, or a negative number for the step that failed.
EMSCRIPTEN_KEEPALIVE int Convert(const char* in, const char* out, int samples, int quality) {
    AVFormatContext* format = NULL;
    AVCodecContext* codec = NULL;
    AVPacket* packet = av_packet_alloc();
    AVFrame* frame = av_frame_alloc();
    Encoder e = {0};
    int result = -1, started = 0;
    av_log_set_level(AV_LOG_FATAL);
    if (avformat_open_input(&format, in, NULL, NULL) < 0) goto done;
    result = -2;
    if (format->nb_streams != 1) goto done;
    const AVCodecParameters* par = format->streams[0]->codecpar;
    const AVCodec* decoder = avcodec_find_decoder(par->codec_id);
    if (!decoder || !(codec = avcodec_alloc_context3(decoder))) goto done;
    if (avcodec_parameters_to_context(codec, par) < 0 || avcodec_open2(codec, decoder, NULL) < 0) goto done;
    result = -3;
    if (!(e.file = fopen(out, "wb"))) goto done;
    e.wanted = samples;
    if (Start(&e, codec->ch_layout.nb_channels, codec->sample_rate, (float)quality / 10.0f)) goto done;
    started = 1;
    for (int ended = 0; !ended;) {
        const int read = av_read_frame(format, packet);
        ended = read < 0;
        // A packet that can't be decoded is left out, as ffmpeg does.
        avcodec_send_packet(codec, ended ? NULL : packet);
        av_packet_unref(packet);
        while (avcodec_receive_frame(codec, frame) >= 0) {
            Add(&e, frame, frame->nb_samples);
            av_frame_unref(frame);
        }
    }
    result = -4;
    if (e.written == 0) goto done;
    if (e.wanted > e.written) Add(&e, NULL, e.wanted - e.written);
    vorbis_analysis_wrote(&e.dsp, 0);
    Drain(&e);
    ogg_page page;
    while (ogg_stream_flush(&e.stream, &page)) WritePage(&e, &page);
    result = e.failed ? -5 : 0;
done:
    if (started) {
        ogg_stream_clear(&e.stream);
        vorbis_block_clear(&e.block);
        vorbis_dsp_clear(&e.dsp);
        vorbis_comment_clear(&e.comment);
    }
    vorbis_info_clear(&e.info);
    if (e.file && fclose(e.file)) result = -5;
    av_frame_free(&frame);
    av_packet_free(&packet);
    avcodec_free_context(&codec);
    avformat_close_input(&format);
    return result;
}
