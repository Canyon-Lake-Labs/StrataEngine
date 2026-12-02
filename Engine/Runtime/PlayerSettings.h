// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/FileSystem.h"
#include "Core/Json.h"

namespace strata {

struct RenderSettings;

// Player-facing options that are actually wired up in StrataPlayer.
struct PlayerSettings {
    // Graphics -> RenderSettings
    bool shadows = true;
    bool bloom = true;
    bool fxaa = true;
    bool ssao = true;
    bool fog = true;
    int quality = 3;               // RenderQuality::High
    int shadowResolution = 2048;
    bool softShadows = true;
    int toneMapper = 0;            // ToneMapper (0 ACES .. 3 Linear)
    // Window
    bool fullscreen = false;
    bool vsync = true;
    int windowWidth = 0;      // 0 = leave the default window size
    int windowHeight = 0;
    // Audio / input
    float masterVolume = 1.0f;       // OpenAL listener gain
    float mouseSensitivity = 1.0f;   // scales Input::MouseDelta()

    void Clamp();
    void ApplyQualityPreset(int preset);
    void ApplyTo(RenderSettings& rs) const;
    Json ToJson() const;
    static PlayerSettings FromJson(const Json& j);
};

// <user data>/Players/<sanitized project name>/settings.json
fs::Path PlayerSettingsPath(const std::string& projectName);
PlayerSettings LoadPlayerSettings(const fs::Path& file);
bool SavePlayerSettings(const fs::Path& file, const PlayerSettings& s, std::string* error = nullptr);

} // namespace strata
