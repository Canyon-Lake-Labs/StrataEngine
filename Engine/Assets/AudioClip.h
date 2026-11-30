// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace strata {

// Decoded 16-bit PCM. Formats: WAV (dr_wav), MP3 (dr_mp3), OGG Vorbis (stb_vorbis).
struct AudioClip {
    std::string path;
    int channels = 0;
    int sampleRate = 0;
    std::vector<int16_t> samples;   // interleaved
    double Duration() const {
        return (channels && sampleRate) ? (double)samples.size() / channels / sampleRate : 0.0;
    }
};

bool DecodeAudioFile(const std::string& path, AudioClip& out, std::string* error = nullptr);

} // namespace strata
