// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Assets/AudioClip.h"
#include "Core/FileSystem.h"
#include <cstdlib>

#define DR_WAV_IMPLEMENTATION
#define DR_MP3_IMPLEMENTATION
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif
#include "third_party/dr_libs/dr_wav.h"
#include "third_party/dr_libs/dr_mp3.h"
#include "third_party/stb/stb_vorbis.c"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace strata {

bool DecodeAudioFile(const std::string& path, AudioClip& out, std::string* error) {
    auto fail = [&](const std::string& m) { if (error) *error = m; return false; };
    auto data = fs::ReadBinary(path);
    if (data.empty()) return fail("cannot read audio file: " + path);
    std::string ext = fs::Extension(path);
    out = AudioClip();
    out.path = path;

    if (ext == "wav") {
        unsigned int ch = 0, sr = 0;
        drwav_uint64 frames = 0;
        drwav_int16* pcm = drwav_open_memory_and_read_pcm_frames_s16(data.data(), data.size(), &ch, &sr, &frames, nullptr);
        if (!pcm) return fail("invalid WAV: " + path);
        out.channels = (int)ch; out.sampleRate = (int)sr;
        out.samples.assign(pcm, pcm + frames * ch);
        drwav_free(pcm, nullptr);
    } else if (ext == "mp3") {
        drmp3_config cfg;
        drmp3_uint64 frames = 0;
        drmp3_int16* pcm = drmp3_open_memory_and_read_pcm_frames_s16(data.data(), data.size(), &cfg, &frames, nullptr);
        if (!pcm) return fail("invalid MP3: " + path);
        out.channels = (int)cfg.channels; out.sampleRate = (int)cfg.sampleRate;
        out.samples.assign(pcm, pcm + frames * cfg.channels);
        drmp3_free(pcm, nullptr);
    } else if (ext == "ogg") {
        int ch = 0, sr = 0;
        short* pcm = nullptr;
        int frames = stb_vorbis_decode_memory(data.data(), (int)data.size(), &ch, &sr, &pcm);
        if (frames <= 0 || !pcm) return fail("invalid OGG: " + path);
        out.channels = ch; out.sampleRate = sr;
        out.samples.assign(pcm, pcm + (size_t)frames * ch);
        free(pcm);
    } else {
        return fail("unsupported audio format: ." + ext);
    }
    if (out.channels < 1 || out.channels > 2) return fail("only mono/stereo audio is supported");
    return true;
}

} // namespace strata
