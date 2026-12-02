// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Runtime/PlayerSettings.h"
#include "Renderer/SceneRenderer.h"
#include "Runtime/SaveGame.h"
#include <algorithm>

namespace strata {

void PlayerSettings::Clamp() {
    masterVolume = std::max(0.0f, std::min(1.0f, masterVolume));
    mouseSensitivity = std::max(0.1f, std::min(4.0f, mouseSensitivity));
    if (windowWidth < 640 || windowHeight < 360) { windowWidth = 0; windowHeight = 0; }
    windowWidth = std::min(windowWidth, 16384);
    windowHeight = std::min(windowHeight, 16384);
}

void PlayerSettings::ApplyQualityPreset(int preset) {
    RenderSettings r;
    ApplyRenderQuality(r, (RenderQuality)std::max(0, std::min(4, preset)));
    shadows = r.shadows; bloom = r.bloom; fxaa = r.fxaa; ssao = r.ssao; fog = r.fog;
    shadowResolution = r.shadowResolution; softShadows = r.softShadows;
    quality = preset;
}

void PlayerSettings::ApplyTo(RenderSettings& rs) const {
    rs.shadows = shadows; rs.bloom = bloom; rs.fxaa = fxaa; rs.ssao = ssao; rs.fog = fog;
    rs.shadowResolution = shadowResolution;
    rs.softShadows = softShadows;
    rs.toneMapper = std::max(0, std::min(3, toneMapper));
}

Json PlayerSettings::ToJson() const {
    return Json{{"format", "strataplayersettings"}, {"version", 1}, {"shadows", shadows}, {"bloom", bloom},
                {"fxaa", fxaa}, {"ssao", ssao}, {"fog", fog}, {"quality", quality},
                {"shadowResolution", shadowResolution}, {"softShadows", softShadows}, {"toneMapper", toneMapper},
                {"fullscreen", fullscreen}, {"vsync", vsync},
                {"windowWidth", windowWidth}, {"windowHeight", windowHeight},
                {"masterVolume", masterVolume}, {"mouseSensitivity", mouseSensitivity}};
}

PlayerSettings PlayerSettings::FromJson(const Json& j) {
    PlayerSettings s;
    if (!j.is_object()) return s;
    s.shadows = GetOr(j, "shadows", s.shadows);
    s.bloom = GetOr(j, "bloom", s.bloom);
    s.fxaa = GetOr(j, "fxaa", s.fxaa);
    s.ssao = GetOr(j, "ssao", s.ssao);
    s.fog = GetOr(j, "fog", s.fog);
    s.quality = GetOr(j, "quality", s.quality);
    s.quality = std::max(-1, std::min(4, s.quality));
    s.shadowResolution = GetOr(j, "shadowResolution", s.shadowResolution);
    s.softShadows = GetOr(j, "softShadows", s.softShadows);
    s.toneMapper = std::max(0, std::min(3, GetOr(j, "toneMapper", s.toneMapper)));
    s.fullscreen = GetOr(j, "fullscreen", s.fullscreen);
    s.vsync = GetOr(j, "vsync", s.vsync);
    s.windowWidth = GetOr(j, "windowWidth", s.windowWidth);
    s.windowHeight = GetOr(j, "windowHeight", s.windowHeight);
    s.masterVolume = GetOr(j, "masterVolume", s.masterVolume);
    s.mouseSensitivity = GetOr(j, "mouseSensitivity", s.mouseSensitivity);
    s.shadowResolution = std::max(256, std::min(4096, s.shadowResolution));
    s.Clamp();
    return s;
}

fs::Path PlayerSettingsPath(const std::string& projectName) {
    return fs::UserDataDirectory() / "Players" / SanitizeSaveName(projectName) / "settings.json";
}

PlayerSettings LoadPlayerSettings(const fs::Path& file) {
    if (!fs::Exists(file)) return PlayerSettings();
    Json j = Json::parse(fs::ReadText(file), nullptr, false);
    return j.is_discarded() ? PlayerSettings() : PlayerSettings::FromJson(j);
}

bool SavePlayerSettings(const fs::Path& file, const PlayerSettings& s, std::string* error) {
    if (!fs::CreateDirectories(file.parent_path()) || !fs::WriteText(file, s.ToJson().dump(2))) {
        if (error) *error = "cannot write " + file.string();
        return false;
    }
    return true;
}

} // namespace strata
