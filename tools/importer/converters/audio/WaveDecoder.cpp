#include "WaveDecoder.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <system_error>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace squabble::import::audio {
namespace fs = std::filesystem;
using xact::WaveCodec;
using xact::WaveEntry;

namespace {

void Put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }
void Put32(std::vector<uint8_t>& v, uint32_t x) { Put16(v, x & 0xffff); Put16(v, x >> 16); }
void PutTag(std::vector<uint8_t>& v, const char* t) { v.insert(v.end(), t, t + 4); }

std::vector<uint8_t> Riff(const std::vector<uint8_t>& fmt, std::span<const uint8_t> data) {
    std::vector<uint8_t> v;
    PutTag(v, "RIFF");
    Put32(v, uint32_t(4 + 8 + fmt.size() + 8 + data.size() + (data.size() & 1)));
    PutTag(v, "WAVE");
    PutTag(v, "fmt ");
    Put32(v, uint32_t(fmt.size()));
    v.insert(v.end(), fmt.begin(), fmt.end());
    PutTag(v, "data");
    Put32(v, uint32_t(data.size()));
    v.insert(v.end(), data.begin(), data.end());
    if (data.size() & 1) v.push_back(0);
    return v;
}

bool WriteFile(const fs::path& p, std::span<const uint8_t> bytes) {
    std::ofstream f(p, std::ios::binary);
    f.write(reinterpret_cast<const char*>(bytes.data()), std::streamsize(bytes.size()));
    return bool(f);
}

} // namespace

#ifdef __EMSCRIPTEN__
// A browser has no programs to run: web/import-worker.js has the sound converted. Returns 0 when it is done.
EM_JS(int, ConvertInBrowser, (const char* input, const char* output, int samples, int quality), {
    return Module.convertSound(UTF8ToString(input), UTF8ToString(output), samples, quality);
});

int RunProcess(const std::vector<std::string>&) { return -1; }
#else
int RunProcess(const std::vector<std::string>& args) {
#ifdef _WIN32
    // Not _spawnvp: it would flash a console window per sound when a program
    // without a console (the launcher) runs the importer.
    std::string line;
    for (const std::string& a : args) line += (line.empty() ? "\"" : " \"") + a + "\"";
    STARTUPINFOA si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessA(nullptr, line.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi))
        return -1;
    CloseHandle(pi.hThread);
    DWORD code = 1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code & 0x7fffffff);
#else
    std::vector<char*> argv;
    for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
    argv.push_back(nullptr);
    pid_t pid;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0);
    if (posix_spawnp(&pid, argv[0], &actions, nullptr, argv.data(), environ) != 0) {
        posix_spawn_file_actions_destroy(&actions);
        return -1;
    }
    posix_spawn_file_actions_destroy(&actions);
    int status = 0;
    if (waitpid(pid, &status, 0) < 0) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}
#endif

WaveDecoder::WaveDecoder(DecoderOptions options) : options_(std::move(options)) {}

std::vector<uint8_t> WaveDecoder::MakePcmWav(uint32_t channels, uint32_t sampleRate, std::span<const int16_t> samples) {
    std::vector<uint8_t> fmt;
    Put16(fmt, 1);
    Put16(fmt, channels);
    Put32(fmt, sampleRate);
    Put32(fmt, sampleRate * channels * 2);
    Put16(fmt, channels * 2);
    Put16(fmt, 16);
    std::vector<uint8_t> data;
    data.reserve(samples.size() * 2);
    for (int16_t s : samples) Put16(data, uint16_t(s));
    return Riff(fmt, data);
}

std::vector<int16_t> WaveDecoder::DecodePcm(const WaveEntry& e, std::span<const uint8_t> data, bool bigEndian) {
    std::vector<int16_t> out;
    if (e.format.bitsPerSample == 8) {
        out.reserve(data.size());
        for (uint8_t b : data) out.push_back(int16_t((int(b) - 128) << 8));
    } else {
        out.reserve(data.size() / 2);
        for (size_t i = 0; i + 1 < data.size(); i += 2)
            out.push_back(int16_t(bigEndian ? (data[i] << 8 | data[i + 1]) : (data[i + 1] << 8 | data[i])));
    }
    const size_t want = size_t(e.durationSamples) * e.format.channels;
    if (e.durationSamples && out.size() > want) out.resize(want);
    return out;
}

std::vector<uint8_t> WaveDecoder::MakeRiff(const WaveEntry& e, std::span<const uint8_t> data) {
    const uint32_t ch = e.format.channels;
    const uint32_t rate = e.format.sampleRate;
    std::vector<uint8_t> fmt;
    if (e.format.codec == WaveCodec::Xma) {
        // XMA2WAVEFORMATEX. XACT writes XMA2 in 64 KiB blocks, one stream per
        // channel pair (vgmstream and FAudio make the same assumptions).
        constexpr uint32_t kBlock = 0x10000;
        Put16(fmt, 0x0166);
        Put16(fmt, ch);
        Put32(fmt, rate);
        Put32(fmt, rate * ch * 2);
        Put16(fmt, uint16_t(ch * 2));
        Put16(fmt, 16);
        Put16(fmt, 34);
        Put16(fmt, (ch + 1) / 2);                       // NumStreams
        Put32(fmt, ch == 1 ? 0x4 : ch == 2 ? 0x3 : 0);  // ChannelMask
        Put32(fmt, e.durationSamples);                  // SamplesEncoded
        Put32(fmt, kBlock);                             // BytesPerBlock
        Put32(fmt, 0);                                  // PlayBegin
        Put32(fmt, e.durationSamples);                  // PlayLength
        Put32(fmt, e.loopStart);
        Put32(fmt, e.loopLength);
        fmt.push_back(e.loopLength ? 255 : 0);          // LoopCount
        fmt.push_back(4);                               // EncoderVersion
        Put16(fmt, uint16_t((data.size() + kBlock - 1) / kBlock)); // BlockCount
    } else if (e.format.codec == WaveCodec::Adpcm) {
        // XACT's ADPCM is Microsoft ADPCM with the standard coefficient set;
        // wBlockAlign stores (block align / channels) - 22.
        static const int16_t kCoef[7][2] = {{256, 0}, {512, -256}, {0, 0}, {192, 64}, {240, 0}, {460, -208}, {392, -232}};
        const uint32_t blockAlign = (e.format.blockAlign + 22) * ch;
        const uint32_t samplesPerBlock = (blockAlign - 7 * ch) * 8 / (4 * ch) + 2;
        Put16(fmt, 0x0002);
        Put16(fmt, ch);
        Put32(fmt, rate);
        Put32(fmt, rate * blockAlign / samplesPerBlock);
        Put16(fmt, uint16_t(blockAlign));
        Put16(fmt, 4);
        Put16(fmt, 32);
        Put16(fmt, uint16_t(samplesPerBlock));
        Put16(fmt, 7);
        for (auto& c : kCoef) { Put16(fmt, uint16_t(c[0])); Put16(fmt, uint16_t(c[1])); }
    } else {
        return {};
    }
    return Riff(fmt, data);
}

bool WaveDecoder::RunFfmpeg(const fs::path& in, const fs::path& out, uint32_t exactSamples, std::string* error) const {
#ifdef __EMSCRIPTEN__
    if (options_.format == OutputFormat::Ogg &&
        ConvertInBrowser(in.c_str(), out.c_str(), int(exactSamples), options_.vorbisQuality) == 0)
        return true;
    if (error) *error = "the sound could not be converted";
    return false;
#else
    std::vector<std::string> args = {options_.ffmpeg, "-nostdin", "-hide_banner", "-loglevel", "error", "-y", "-i", in.string()};
    if (exactSamples) {
        // XMA decoders may emit a few samples more or less than XACT plays.
        args.push_back("-af");
        args.push_back("apad=whole_len=" + std::to_string(exactSamples) + ",atrim=end_sample=" + std::to_string(exactSamples));
    }
    if (options_.format == OutputFormat::Ogg) {
        args.insert(args.end(), {"-c:a", "libvorbis", "-q:a", std::to_string(options_.vorbisQuality)});
    } else {
        args.insert(args.end(), {"-c:a", "pcm_s16le"});
    }
    args.push_back(out.string());
    const int rc = RunProcess(args);
    if (rc != 0) {
        if (error) *error = rc < 0 ? "could not run '" + options_.ffmpeg + "'" : "ffmpeg failed (exit code " + std::to_string(rc) + ")";
        return false;
    }
    return true;
#endif
}

bool WaveDecoder::Probe(const fs::path& scratchDir, std::string* message) {
    std::error_code ec;
    fs::create_directories(scratchDir, ec);
    const fs::path in = scratchDir / "probe.wav";
    std::vector<int16_t> silence(441 * 2, 0);
    WriteFile(in, MakePcmWav(2, 44100, silence));
    const OutputFormat wanted = options_.format;
    for (OutputFormat f : {wanted, OutputFormat::Wav}) {
        options_.format = f;
        const fs::path out = scratchDir / (std::string("probe_out") + Extension());
        std::string err;
        if (RunFfmpeg(in, out, 0, &err)) {
            if (message) {
                *message = f == wanted ? "ffmpeg OK" : "ffmpeg has no libvorbis encoder; writing WAV instead of Ogg Vorbis";
            }
            fs::remove(in, ec);
            fs::remove(out, ec);
            return true;
        }
        if (message) *message = err;
        if (f == OutputFormat::Wav) break;
    }
    fs::remove(in, ec);
    return false;
}

bool WaveDecoder::Convert(const WaveEntry& e, std::span<const uint8_t> data, const fs::path& outFile,
                          const fs::path& scratch, std::string* error) const {
    std::vector<uint8_t> riff;
    switch (e.format.codec) {
    case WaveCodec::Pcm: {
        // Banks from the Xbox 360 store 16-bit PCM big-endian.
        auto pcm = DecodePcm(e, data, /*bigEndian*/ true);
        riff = MakePcmWav(e.format.channels, e.format.sampleRate, pcm);
        if (options_.format == OutputFormat::Wav) return WriteFile(outFile, riff);
        break;
    }
    case WaveCodec::Xma:
    case WaveCodec::Adpcm:
        riff = MakeRiff(e, data);
        break;
    case WaveCodec::Wma:
        if (error) *error = "xWMA wave entries are not supported";
        return false;
    }
    fs::path in = scratch;
    in += ".riff.wav";
    if (!WriteFile(in, riff)) {
        if (error) *error = "cannot write " + in.string();
        return false;
    }
    const bool ok = RunFfmpeg(in, outFile, e.format.codec == WaveCodec::Pcm ? 0 : e.durationSamples, error);
    std::error_code ec;
    fs::remove(in, ec);
    return ok;
}

} // namespace squabble::import::audio
