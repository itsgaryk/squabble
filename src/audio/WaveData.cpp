#include "audio/WaveData.h"

#include <algorithm>
#include <cstring>

#define STB_VORBIS_HEADER_ONLY
#define STB_VORBIS_NO_STDIO
#include "third_party/stb_vorbis.c"

namespace audio {

std::shared_ptr<WaveData> WaveData::FromPcm(std::vector<int16_t> samples, int channels, int sampleRate, std::string name) {
    auto w = std::make_shared<WaveData>();
    w->name = std::move(name);
    w->channels = channels;
    w->sampleRate = sampleRate;
    w->frames = channels ? samples.size() / size_t(channels) : 0;
    w->pcm = std::move(samples);
    return w;
}

namespace {
uint32_t Le32(const uint8_t* p) { return uint32_t(p[0]) | uint32_t(p[1]) << 8 | uint32_t(p[2]) << 16 | uint32_t(p[3]) << 24; }
uint16_t Le16(const uint8_t* p) { return uint16_t(p[0] | p[1] << 8); }
} // namespace

std::shared_ptr<WaveData> WaveData::FromFile(std::vector<uint8_t> bytes, std::string name, std::string* error) {
    auto fail = [&](const char* msg) -> std::shared_ptr<WaveData> {
        if (error) *error = name + ": " + msg;
        return nullptr;
    };
    if (bytes.size() >= 4 && std::memcmp(bytes.data(), "OggS", 4) == 0) {
        int err = 0;
        stb_vorbis* v = stb_vorbis_open_memory(bytes.data(), int(bytes.size()), &err, nullptr);
        if (!v) return fail("invalid Ogg Vorbis data");
        const stb_vorbis_info info = stb_vorbis_get_info(v);
        auto w = std::make_shared<WaveData>();
        w->name = std::move(name);
        w->channels = info.channels;
        w->sampleRate = int(info.sample_rate);
        w->frames = stb_vorbis_stream_length_in_samples(v);
        stb_vorbis_close(v);
        w->ogg = std::move(bytes);
        return w;
    }
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 || std::memcmp(bytes.data() + 8, "WAVE", 4) != 0)
        return fail("not a WAV or Ogg file");
    int channels = 0, rate = 0, bits = 0, tag = 0;
    const uint8_t* data = nullptr;
    size_t dataSize = 0;
    for (size_t p = 12; p + 8 <= bytes.size();) {
        const uint32_t size = Le32(&bytes[p + 4]);
        const size_t body = p + 8;
        if (body + size > bytes.size()) break;
        if (std::memcmp(&bytes[p], "fmt ", 4) == 0 && size >= 16) {
            tag = Le16(&bytes[body]);
            channels = Le16(&bytes[body + 2]);
            rate = int(Le32(&bytes[body + 4]));
            bits = Le16(&bytes[body + 14]);
        } else if (std::memcmp(&bytes[p], "data", 4) == 0) {
            data = &bytes[body];
            dataSize = size;
        }
        p = body + size + (size & 1);
    }
    if (tag != 1 || bits != 16 || channels < 1 || rate <= 0 || !data) return fail("unsupported WAV (need 16-bit PCM)");
    std::vector<int16_t> pcm(dataSize / 2);
    for (size_t i = 0; i < pcm.size(); ++i) pcm[i] = int16_t(Le16(data + 2 * i));
    return FromPcm(std::move(pcm), channels, rate, std::move(name));
}

WaveReader::WaveReader(WaveHandle wave) : wave_(std::move(wave)) {
    if (!wave_->ogg.empty()) {
        int err = 0;
        vorbis_ = stb_vorbis_open_memory(wave_->ogg.data(), int(wave_->ogg.size()), &err, nullptr);
    }
}

WaveReader::~WaveReader() {
    if (vorbis_) stb_vorbis_close(vorbis_);
}

int WaveReader::Read(float* out, int frames) {
    const int ch = wave_->channels;
    if (vorbis_) {
        int got = stb_vorbis_get_samples_float_interleaved(vorbis_, ch, out, frames * ch);
        pos_ += uint64_t(got);
        return got;
    }
    if (!wave_->ogg.empty()) return 0; // failed to open
    const uint64_t left = wave_->frames - std::min(pos_, wave_->frames);
    const int n = int(std::min<uint64_t>(left, uint64_t(frames)));
    const int16_t* src = wave_->pcm.data() + pos_ * uint64_t(ch);
    for (int i = 0; i < n * ch; ++i) out[i] = float(src[i]) * (1.0f / 32768.0f);
    pos_ += uint64_t(n);
    return n;
}

void WaveReader::Rewind() {
    pos_ = 0;
    if (vorbis_) stb_vorbis_seek_start(vorbis_);
}

} // namespace audio
