// SPDX-License-Identifier: LicenseRef-CLL-Derivative-AfterLicense-1.0
// Copyright (c) 2026 Canyon Lake Labs
// Strata Engine - Canyon Lake Labs
#include "Audio/AudioSystem.h"
#include "Assets/AssetManager.h"
#include "Assets/AudioClip.h"
#include "Components/Component.h"
#include "Core/Log.h"
#include "Scene/Scene.h"
#include <unordered_map>

#if defined(_WIN32)
  #include <windows.h>
  #define STRATA_LIB_OPEN(n) LoadLibraryA(n)
  #define STRATA_LIB_SYM(h, n) ((void*)GetProcAddress((HMODULE)(h), n))
  #define STRATA_LIB_CLOSE(h) FreeLibrary((HMODULE)(h))
#else
  #include <dlfcn.h>
  #define STRATA_LIB_OPEN(n) dlopen(n, RTLD_NOW | RTLD_LOCAL)
  #define STRATA_LIB_SYM(h, n) dlsym(h, n)
  #define STRATA_LIB_CLOSE(h) dlclose(h)
#endif

namespace strata {

namespace {
// Minimal OpenAL 1.1 ABI subset (declared locally so no OpenAL headers are needed).
using ALenum = int; using ALuint = unsigned int; using ALsizei = int; using ALint = int; using ALfloat = float;
using ALCdevice = void; using ALCcontext = void;
constexpr ALenum AL_POSITION = 0x1004, AL_ORIENTATION = 0x100F, AL_LOOPING = 0x1007, AL_BUFFER = 0x1009,
    AL_GAIN = 0x100A, AL_PITCH = 0x1003, AL_SOURCE_STATE = 0x1010, AL_PLAYING = 0x1012,
    AL_REFERENCE_DISTANCE = 0x1020, AL_MAX_DISTANCE = 0x1023, AL_SOURCE_RELATIVE = 0x202,
    AL_FORMAT_MONO16 = 0x1101, AL_FORMAT_STEREO16 = 0x1103, AL_ROLLOFF_FACTOR = 0x1021;
constexpr ALenum AL_NO_ERROR = 0;
}

struct AudioSystem::Impl {
    void* lib = nullptr;
    ALCdevice* device = nullptr;
    ALCcontext* ctx = nullptr;
    ALCdevice* (*alcOpenDevice)(const char*) = nullptr;
    ALCcontext* (*alcCreateContext)(ALCdevice*, const int*) = nullptr;
    unsigned char (*alcMakeContextCurrent)(ALCcontext*) = nullptr;
    void (*alcDestroyContext)(ALCcontext*) = nullptr;
    unsigned char (*alcCloseDevice)(ALCdevice*) = nullptr;
    void (*alGenSources)(ALsizei, ALuint*) = nullptr;
    void (*alDeleteSources)(ALsizei, const ALuint*) = nullptr;
    void (*alGenBuffers)(ALsizei, ALuint*) = nullptr;
    void (*alDeleteBuffers)(ALsizei, const ALuint*) = nullptr;
    void (*alBufferData)(ALuint, ALenum, const void*, ALsizei, ALsizei) = nullptr;
    void (*alSourcei)(ALuint, ALenum, ALint) = nullptr;
    void (*alSourcef)(ALuint, ALenum, ALfloat) = nullptr;
    void (*alSource3f)(ALuint, ALenum, ALfloat, ALfloat, ALfloat) = nullptr;
    void (*alSourcePlay)(ALuint) = nullptr;
    void (*alSourceStop)(ALuint) = nullptr;
    void (*alGetSourcei)(ALuint, ALenum, ALint*) = nullptr;
    void (*alListener3f)(ALenum, ALfloat, ALfloat, ALfloat) = nullptr;
    void (*alListenerf)(ALenum, ALfloat) = nullptr;
    void (*alListenerfv)(ALenum, const ALfloat*) = nullptr;
    ALenum (*alGetError)() = nullptr;
    std::unordered_map<std::string, ALuint> buffers;   // clip path -> buffer
};

AudioSystem& AudioSystem::Get() { static AudioSystem a; return a; }

bool AudioSystem::Initialize() {
    if (m_impl) return m_available;
    m_impl = new Impl();
    Impl& I = *m_impl;
#if defined(_WIN32)
    const char* names[] = {"OpenAL32.dll", "soft_oal.dll"};
#else
    const char* names[] = {"libopenal.so.1", "libopenal.so"};
#endif
    for (auto n : names) if ((I.lib = STRATA_LIB_OPEN(n))) break;
    if (!I.lib) { m_status = "OpenAL library not found (audio disabled)"; STRATA_WARN("{}", m_status); return false; }

    bool ok = true;
#define LOADFN(f) I.f = reinterpret_cast<decltype(I.f)>(STRATA_LIB_SYM(I.lib, #f)); if (!I.f) ok = false;
    LOADFN(alcOpenDevice) LOADFN(alcCreateContext) LOADFN(alcMakeContextCurrent) LOADFN(alcDestroyContext)
    LOADFN(alcCloseDevice) LOADFN(alGenSources) LOADFN(alDeleteSources) LOADFN(alGenBuffers)
    LOADFN(alDeleteBuffers) LOADFN(alBufferData) LOADFN(alSourcei) LOADFN(alSourcef) LOADFN(alSource3f)
    LOADFN(alSourcePlay) LOADFN(alSourceStop) LOADFN(alGetSourcei) LOADFN(alListener3f) LOADFN(alListenerf)
    LOADFN(alListenerfv) LOADFN(alGetError)
#undef LOADFN
    if (!ok) { m_status = "OpenAL library missing required symbols"; STRATA_WARN("{}", m_status); return false; }

    I.device = I.alcOpenDevice(nullptr);
    if (!I.device) { m_status = "OpenAL loaded but no audio output device"; STRATA_WARN("{}", m_status); return false; }
    I.ctx = I.alcCreateContext(I.device, nullptr);
    if (!I.ctx || !I.alcMakeContextCurrent(I.ctx)) { m_status = "OpenAL context creation failed"; STRATA_WARN("{}", m_status); return false; }
    m_available = true;
    m_status = "OpenAL ready";
    STRATA_INFO("Audio: {}", m_status);
    return true;
}

void AudioSystem::Shutdown() {
    if (!m_impl) return;
    Impl& I = *m_impl;
    if (m_available) {
        for (auto& [_, b] : I.buffers) I.alDeleteBuffers(1, &b);
        I.alcMakeContextCurrent(nullptr);
        I.alcDestroyContext(I.ctx);
        I.alcCloseDevice(I.device);
    }
    if (I.lib) STRATA_LIB_CLOSE(I.lib);
    delete m_impl; m_impl = nullptr;
    m_available = false;
    m_status = "audio shut down";
}

void AudioSystem::SetListener(const Vec3& p, const Vec3& f, const Vec3& u) {
    if (!m_available) return;
    m_impl->alListener3f(AL_POSITION, p.x, p.y, p.z);
    float o[6] = {f.x, f.y, f.z, u.x, u.y, u.z};
    m_impl->alListenerfv(AL_ORIENTATION, o);
}

void AudioSystem::SetMasterVolume(float v) {
    if (m_available) m_impl->alListenerf(AL_GAIN, Clamp(v, 0.0f, 2.0f));
}

bool AudioSystem::Play(AudioSource& s, const Vec3& pos) {
    if (!m_available) return false;
    Impl& I = *m_impl;
    const AudioClip* clip = AssetManager::Get().GetAudio(s.clipPath);
    if (!clip || clip->samples.empty()) return false;
    ALuint& buf = I.buffers[clip->path.empty() ? s.clipPath : clip->path];
    if (!buf) {
        I.alGenBuffers(1, &buf);
        I.alBufferData(buf, clip->channels == 1 ? AL_FORMAT_MONO16 : AL_FORMAT_STEREO16, clip->samples.data(),
                       (ALsizei)(clip->samples.size() * sizeof(int16_t)), clip->sampleRate);
        if (I.alGetError() != AL_NO_ERROR) { I.alDeleteBuffers(1, &buf); buf = 0; return false; }
    }
    if (!s.runtimeSource) I.alGenSources(1, &s.runtimeSource);
    else I.alSourceStop(s.runtimeSource);
    I.alSourcei(s.runtimeSource, AL_BUFFER, (ALint)buf);
    I.alSourcei(s.runtimeSource, AL_LOOPING, s.loop ? 1 : 0);
    UpdateSource(s, pos);
    I.alSourcePlay(s.runtimeSource);
    return true;
}

void AudioSystem::Stop(AudioSource& s) {
    if (!m_available || !s.runtimeSource) return;
    m_impl->alSourceStop(s.runtimeSource);
    m_impl->alDeleteSources(1, &s.runtimeSource);
    s.runtimeSource = 0;
}

bool AudioSystem::IsPlaying(const AudioSource& s) const {
    if (!m_available || !s.runtimeSource) return false;
    ALint st = 0;
    m_impl->alGetSourcei(s.runtimeSource, AL_SOURCE_STATE, &st);
    return st == AL_PLAYING;
}

void AudioSystem::UpdateSource(AudioSource& s, const Vec3& pos) {
    if (!m_available || !s.runtimeSource) return;
    Impl& I = *m_impl;
    ALuint id = s.runtimeSource;
    I.alSourcef(id, AL_GAIN, Clamp(s.volume, 0.0f, 2.0f));
    I.alSourcef(id, AL_PITCH, Clamp(s.pitch, 0.1f, 4.0f));
    I.alSourcei(id, AL_SOURCE_RELATIVE, s.spatial ? 0 : 1);
    if (s.spatial) {
        I.alSource3f(id, AL_POSITION, pos.x, pos.y, pos.z);
        I.alSourcef(id, AL_REFERENCE_DISTANCE, s.minDistance);
        I.alSourcef(id, AL_MAX_DISTANCE, s.maxDistance);
        I.alSourcef(id, AL_ROLLOFF_FACTOR, 1.0f);
    } else {
        I.alSource3f(id, AL_POSITION, 0, 0, 0);
    }
}

void AudioSystem::StopAll(Scene& scene) {
    for (auto& o : scene.Objects())
        if (auto* a = o->Get<AudioSource>()) Stop(*a);
}

} // namespace strata
