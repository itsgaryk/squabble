// squabble-import-audio: converts Quarrel's XACT audio (media/Audio) on its own.
//   squabble-import-audio <media/Audio folder> <asset root> [--wav] [--ffmpeg PATH] [--metadata-only]
#include "AudioConverter.h"

#include <cstdio>
#include <cstring>

int main(int argc, char** argv) {
    using namespace squabble::import::audio;
    if (argc < 3) {
        std::fprintf(stderr, "usage: squabble-import-audio <media/Audio folder> <asset root> [--wav] [--ffmpeg PATH] [--metadata-only] [--threads N]\n");
        return 2;
    }
    ConvertOptions opt;
    for (int i = 3; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--wav")) opt.decoder.format = OutputFormat::Wav;
        else if (!std::strcmp(argv[i], "--metadata-only")) opt.skipWaves = true;
        else if (!std::strcmp(argv[i], "--ffmpeg") && i + 1 < argc) opt.decoder.ffmpeg = argv[++i];
        else if (!std::strcmp(argv[i], "--threads") && i + 1 < argc) opt.threads = unsigned(std::atoi(argv[++i]));
        else { std::fprintf(stderr, "unknown option %s\n", argv[i]); return 2; }
    }
    opt.log = [](const std::string& s) { std::fprintf(stderr, "%s\n", s.c_str()); };
    ConvertStats st;
    const bool ok = ConvertXactAudio(argv[1], argv[2], opt, &st);
    std::fprintf(stderr, "%u wave banks, %u sound banks, %u cues, %u waves, %u failures\n",
                 st.waveBanks, st.soundBanks, st.cues, st.waves, st.failures);
    return ok ? 0 : 1;
}
