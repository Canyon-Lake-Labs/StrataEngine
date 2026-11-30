// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#pragma once

#include "Core/Math.h"
#include <string>

namespace strata {

class Scene;
class AudioSource;

// OpenAL is loaded at runtime (libopenal.so.1 / OpenAL32.dll). If the library
// or an output device is missing, Available() is false and every call is a
// harmless no-op; the editor surfaces the reason through StatusText().
class AudioSystem {
public:
    static AudioSystem& Get();

    bool Initialize();
    void Shutdown();
    bool Available() const { return m_available; }
    const std::string& StatusText() const { return m_status; }

    void SetListener(const Vec3& pos, const Vec3& forward, const Vec3& up);
    void SetMasterVolume(float v);

    // Starts (or restarts) playback for a component. Returns false if unavailable or the clip failed to load.
    bool Play(AudioSource& src, const Vec3& worldPos);
    void Stop(AudioSource& src);
    bool IsPlaying(const AudioSource& src) const;
    void UpdateSource(AudioSource& src, const Vec3& worldPos);   // position/volume/pitch refresh
    void StopAll(Scene& scene);

private:
    AudioSystem() = default;
    bool m_available = false;
    std::string m_status = "audio not initialized";
    struct Impl;
    Impl* m_impl = nullptr;
};

} // namespace strata
