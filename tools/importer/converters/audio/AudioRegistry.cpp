// Registers the XACT audio converter with squabble-import.
//   media/Audio/quarrel.xgs  -> Audio/quarrel.xgs.json
//   media/Audio/<Bank>.xsb   -> Audio/<Bank>.xsb.json
//   media/Audio/<Bank>.xwb   -> Audio/<Bank>.xwb.json + Audio/<Bank>/<NNN>.ogg
// XMA needs an ffmpeg executable: on PATH, or named by SQUABBLE_FFMPEG.
// SQUABBLE_AUDIO_FORMAT=wav writes WAV instead of Ogg Vorbis.
#include "AudioConverter.h"
#include "core/Converter.h"

#include <cstdlib>
#include <optional>

namespace {

namespace imp = squabble::importer;
namespace audio = squabble::import::audio;

class XactAudioConverter final : public imp::Converter {
public:
    std::string_view name() const override { return "audio.xact"; }
    bool match(std::string_view path) const override {
        return imp::HasPrefix(path, "media/Audio/") &&
               (imp::HasExtension(path, ".xwb") || imp::HasExtension(path, ".xsb") || imp::HasExtension(path, ".xgs"));
    }
    bool convert(const std::string& path, imp::ConvertContext& ctx) override {
        auto data = ctx.source.read(path);
        if (!data) return ctx.error("cannot read");
        const std::filesystem::path scratch = ctx.out.root() / ".import-tmp" / "audio";
        const audio::WaveDecoder* decoder = nullptr;
        if (imp::HasExtension(path, ".xwb")) {
            decoder = Decoder(scratch, ctx);
            if (!decoder) {
                if (ctx.requireAudio) return ctx.error("the sound converter (ffmpeg) does not run: " + probeMessage_);
                ctx.warn("ffmpeg not usable (" + probeMessage_ + "); wrote wave list only. Install FFmpeg or set SQUABBLE_FFMPEG.");
            }
        }
        audio::ConvertStats stats;
        std::vector<std::string> messages;
        auto log = [&](const std::string& m) { messages.push_back(m); };
        auto sink = [&](const std::string& rel, std::span<const uint8_t> bytes) { return ctx.out.write(rel, bytes); };
        const std::string file(path.substr(path.rfind('/') + 1));
        const bool ok = audio::ConvertAudioFile(file, *data, sink, decoder, 0, scratch, log, stats,
                                                [&](double part) { return ctx.progress(part); });
        std::error_code ec;
        std::filesystem::remove_all(scratch, ec);
        std::filesystem::remove(scratch.parent_path(), ec); // only if empty
        if (!ok) return ctx.error(messages.empty() ? "cannot parse" : messages.back());
        if (stats.failures) {
            for (const std::string& m : messages) ctx.warn(m);
            return ctx.error(std::to_string(stats.failures) + " wave(s) failed to decode");
        }
        return true;
    }

private:
    const audio::WaveDecoder* Decoder(const std::filesystem::path& scratch, imp::ConvertContext&) {
        if (!probed_) {
            probed_ = true;
            audio::DecoderOptions opt;
            if (const char* ff = std::getenv("SQUABBLE_FFMPEG")) opt.ffmpeg = ff;
            if (const char* fmt = std::getenv("SQUABBLE_AUDIO_FORMAT"); fmt && std::string(fmt) == "wav")
                opt.format = audio::OutputFormat::Wav;
            decoder_.emplace(opt);
            if (!decoder_->Probe(scratch, &probeMessage_)) decoder_.reset();
        }
        return decoder_ ? &*decoder_ : nullptr;
    }
    bool probed_ = false;
    std::string probeMessage_;
    std::optional<audio::WaveDecoder> decoder_;
};

} // namespace

SQUABBLE_IMPORT_CONVERTER(XactAudioConverter);
