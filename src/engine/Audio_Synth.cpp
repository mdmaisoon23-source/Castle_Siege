// Procedural audio backend: synthesised game sounds and scene music, no assets.
//
// Every sound is built from a tiny recipe of voices (sine / noise / gritty), so the game
// has battle audio without shipping audio files. Set CS_AUDIO_DUMP=/path/out.wav to run
// headless and render exactly what the game would have played to a WAV file (used for
// verification on machines with no sound device).
#include "Engine.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

namespace cs {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxVoices = 32;
constexpr int kOfflineRate = 44100;

struct Voice {
    bool active = false;
    double phase = 0, freq = 440, freqEnd = 440, t = 0, dur = 0.12, amp = 0.2, delay = 0;
    int harm = 0;       // 0 = pure sine, 1 = add an octave for a grittier hit
    int kind = 0;       // 0 sine, 1 noise, 2 gritty (sine + third harmonic)
    uint32_t seed = 1;
};

class SynthAudio final : public IAudio {
public:
    bool Init(const std::string&) override {
        startedMs_ = SDL_GetTicks();
        if (const char* dump = std::getenv("CS_AUDIO_DUMP")) {
            if (*dump) {                       // offline render: no device, capture the event timeline
                offline_ = true;
                dumpPath_ = dump;
                rate_ = kOfflineRate;
                return true;
            }
        }
        SDL_AudioSpec want{};
        want.freq = 44100;
        want.format = AUDIO_S16SYS;
        want.channels = 1;
        want.samples = 1024;
        want.callback = &SynthAudio::Callback;
        want.userdata = this;
        SDL_AudioSpec have{};
        dev_ = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (dev_ == 0) return true;  // no device (headless): stay silent, still succeed
        rate_ = have.freq > 0 ? have.freq : want.freq;
        SDL_PauseAudioDevice(dev_, 0);
        return true;
    }

    void LoadBankAsync(const std::string&) override {}
    bool IsBankLoaded(const std::string&) override { return true; }

    void SetVolume(float music, float sfx) override {
        std::lock_guard<std::mutex> lk(m_);
        musicVol_ = std::clamp(music, 0.f, 1.f);
        sfxVol_ = std::clamp(sfx, 0.f, 1.f);
    }

    void PlayEvent(const std::string& path) override {
        if (offline_) { recs_.push_back({ Now(), path }); return; }
        if (dev_ == 0) return;
        TriggerEvent(path);
    }

    void PlayMusic(const std::vector<std::string>& playlist, bool) override {
        const std::string name = playlist.empty() ? std::string() : playlist.front();
        if (offline_) { recs_.push_back({ Now(), "music:" + name }); return; }
        std::lock_guard<std::mutex> lk(m_);
        musicOn_ = true;
        SetMusicMood(name);
    }
    void StopMusic() override {
        if (offline_) { recs_.push_back({ Now(), std::string("music:") }); return; }
        std::lock_guard<std::mutex> lk(m_);
        musicOn_ = false;
    }

    void Update() override {
        if (!offline_ || dumpPath_.empty()) return;
        if (Now() - lastDump_ < 2.0) return;    // keep a current file on disk even if we get killed
        lastDump_ = Now();
        RenderWav();
    }

    void Shutdown() override {
        if (offline_) { RenderWav(); return; }
        StopMusic();
        if (dev_) { SDL_CloseAudioDevice(dev_); dev_ = 0; }
    }

private:
    double Now() const { return (double)(SDL_GetTicks() - startedMs_) / 1000.0; }

    // ---- voice allocation -------------------------------------------------
    void AddVoice(double f0, double f1, double dur, double amp, int kind, double delay = 0, int harm = 0) {
        for (auto& v : voices_) {
            if (v.active) continue;
            v = Voice{};
            v.active = true;
            v.freq = f0; v.freqEnd = f1; v.dur = dur; v.amp = amp;
            v.kind = kind; v.harm = harm; v.delay = delay;
            v.seed = (uint32_t)(f0 * 97.0) | 1u;
            return;
        }
    }

    // One recipe per named sound; the name is matched as a substring so scenes can use
    // paths like "battle/sword" or "event:/Music/Title".
    void TriggerEvent(const std::string& p) {
        if (std::getenv("CS_AUDIO_TRACE")) fprintf(stderr, "[snd] %s\n", p.c_str());
        std::lock_guard<std::mutex> lk(m_);
        const auto has = [&](const char* s) { return p.find(s) != std::string::npos; };
        if (has("victory")) { AddVoice(523, 523, 0.22, 0.16, 0, 0.00); AddVoice(659, 659, 0.22, 0.16, 0, 0.11);
                              AddVoice(784, 784, 0.26, 0.16, 0, 0.22); AddVoice(1046, 1046, 0.36, 0.15, 0, 0.33); return; }
        if (has("defeat"))  { AddVoice(440, 440, 0.30, 0.16, 0, 0.00); AddVoice(370, 370, 0.30, 0.16, 0, 0.18);
                              AddVoice(294, 294, 0.44, 0.16, 0, 0.36); return; }
        if (has("sword"))   { AddVoice(150, 90, 0.12, 0.20, 2); AddVoice(1800, 900, 0.06, 0.12, 1); return; }
        if (has("arrow"))   { AddVoice(1500, 700, 0.08, 0.12, 0); return; }
        if (has("hit"))     { AddVoice(150, 90, 0.10, 0.18, 2); return; }
        if (has("destroy")) { AddVoice(90, 45, 0.55, 0.26, 2); AddVoice(0, 0, 0.45, 0.20, 1); return; }
        if (has("deploy"))  { AddVoice(420, 640, 0.10, 0.15, 0); return; }
        if (has("flame"))   { AddVoice(0, 0, 0.16, 0.12, 1); return; }
        if (has("tower"))   { AddVoice(950, 620, 0.07, 0.12, 2); return; }
        if (has("boom"))    { AddVoice(70, 40, 0.35, 0.24, 2); AddVoice(0, 0, 0.30, 0.18, 1); return; }
        if (has("coin"))    { AddVoice(1046, 1046, 0.10, 0.13, 0); AddVoice(1568, 1568, 0.12, 0.12, 0, 0.07); return; }
        if (has("click"))   { AddVoice(880, 880, 0.07, 0.14, 0); return; }
        if (has("upgrade")) { AddVoice(659, 659, 0.14, 0.15, 0); AddVoice(784, 784, 0.16, 0.14, 0, 0.08); return; }
        if (has("build"))   { AddVoice(523, 523, 0.14, 0.15, 0); return; }
        uint32_t h = 2166136261u;                        // fallback: a small blip pitched by the name
        for (unsigned char c : p) { h ^= c; h *= 16777619u; }
        const double f = 300.0 + (h % 600u);
        AddVoice(f, f * 0.75, 0.12, 0.14, 0);
    }

    // Scene music: one arpeggio plus a bass, tempo/scale taken from the track name.
    void SetMusicMood(const std::string& name) {
        const auto has = [&](const char* s) { return name.find(s) != std::string::npos; };
        musicIdx_ = 0; musicT_ = 0;
        if (has("Attack") || has("battle")) { tempo_ = 0.22; musicBase_ = 196.0; musicAmp_ = 0.050; scale_ = 0; }
        else if (has("Intro"))              { tempo_ = 0.70; musicBase_ = 174.6; musicAmp_ = 0.035; scale_ = 1; }
        else                                { tempo_ = 0.50; musicBase_ = 220.0; musicAmp_ = 0.032; scale_ = 1; }
    }

    static void Callback(void* ud, Uint8* stream, int len) {
        static_cast<SynthAudio*>(ud)->Mix(reinterpret_cast<int16_t*>(stream), len / (int)sizeof(int16_t));
    }

    void Mix(int16_t* out, int n) {
        std::lock_guard<std::mutex> lk(m_);
        mixf_.assign((size_t)n, 0.f);
        const double dt = 1.0 / rate_;

        for (auto& v : voices_) {
            if (!v.active) continue;
            int i0 = 0;
            if (v.delay > 0) {
                const double adv = (double)n * dt;
                if (v.delay >= adv) { v.delay -= adv; continue; }
                i0 = (int)(v.delay * rate_);
                v.delay = 0;
            }
            for (int i = i0; i < n; ++i) {
                if (v.t >= v.dur) { v.active = false; break; }
                const double k = v.t / v.dur;
                const double f = v.freq + (v.freqEnd - v.freq) * k;
                const double env = std::min(1.0, v.t / 0.005) * (1.0 - k) * (1.0 - k);
                double s = 0;
                if (v.kind == 1) {                                  // noise burst
                    v.seed = v.seed * 1664525u + 1013904223u;
                    s = ((v.seed >> 8) & 0xFFFFFF) / 8388608.0 - 1.0;
                } else {
                    s = std::sin(v.phase);
                    if (v.kind == 2) s = s * 0.65 + std::sin(v.phase * 3.0) * 0.35;
                    else if (v.harm) s = s * 0.7 + std::sin(v.phase * 2.0) * 0.3;
                }
                mixf_[(size_t)i] += (float)(s * env * v.amp) * sfxVol_;
                v.phase += 2.0 * kPi * f * dt;
                if (v.phase > 2.0 * kPi) v.phase -= 2.0 * kPi;
                v.t += dt;
            }
        }

        if (musicOn_) {
            static const int minorLine[8] = { 0, 3, 5, 7, 10, 12, 10, 7 };
            static const int majorLine[8] = { 0, 4, 7, 12, 7, 4, 2, 0 };
            const int* line = scale_ ? majorLine : minorLine;
            for (int i = 0; i < n; ++i) {
                musicT_ += dt;
                if (musicT_ >= tempo_) { musicT_ -= tempo_; musicIdx_ = (musicIdx_ + 1) % 8; }
                const double f = musicBase_ * std::pow(2.0, line[musicIdx_] / 12.0);
                const double env = std::min(1.0, std::min(musicT_, tempo_ - musicT_) / 0.05);
                mixf_[(size_t)i] += (float)(musicAmp_ * env * (std::sin(musicPhase_) + 0.5 * std::sin(musicPhase_ * 2.0))) * musicVol_;
                musicPhase_ += 2.0 * kPi * f * dt;
                if (musicPhase_ > 2.0 * kPi) musicPhase_ -= 2.0 * kPi;
                const double bass = musicBase_ * 0.5;
                mixf_[(size_t)i] += (float)(musicAmp_ * 0.7 * (0.6 + 0.4 * std::sin(musicT_ * 3.0)) * std::sin(bassPhase_));
                bassPhase_ += 2.0 * kPi * bass * dt;
                if (bassPhase_ > 2.0 * kPi) bassPhase_ -= 2.0 * kPi;
            }
        }

        for (int i = 0; i < n; ++i) {
            const float s = std::clamp(mixf_[(size_t)i], -1.f, 1.f);
            out[i] = (int16_t)(s * 32767.f);
        }
    }

    // ---- offline render ---------------------------------------------------
    struct Rec { double at; std::string name; };

    void RenderWav() {
        if (!offline_ || dumpPath_.empty()) return;
        const double dur = Now() + 1.5;
        const int total = (int)(dur * kOfflineRate);
        if (total <= 0) return;
        std::vector<int16_t> out((size_t)total, 0);
        std::vector<int16_t> buf;
        {
            std::lock_guard<std::mutex> lk(m_);              // restart the mix state for a clean render
            for (auto& v : voices_) v = Voice{};
            musicOn_ = false; musicIdx_ = 0; musicT_ = 0; musicPhase_ = 0; bassPhase_ = 0;
        }
        size_t ri = 0;
        for (int i = 0; i < total; i += 1024) {
            const double now = (double)i / (double)kOfflineRate;
            while (ri < recs_.size() && recs_[ri].at <= now) {
                const std::string& nm = recs_[ri].name;
                if (nm.rfind("music:", 0) == 0) {
                    const std::string track = nm.substr(6);
                    std::lock_guard<std::mutex> lk(m_);
                    musicOn_ = !track.empty();
                    if (!track.empty()) SetMusicMood(track);
                } else {
                    TriggerEvent(nm);
                }
                ++ri;
            }
            const int cnt = std::min(1024, total - i);
            buf.assign((size_t)cnt, 0);
            Mix(buf.data(), cnt);
            std::copy(buf.begin(), buf.end(), out.begin() + i);
        }

        std::ofstream f(dumpPath_, std::ios::binary);
        if (!f) return;
        const uint32_t dataBytes = (uint32_t)(out.size() * sizeof(int16_t));
        auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
        auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
        f.write("RIFF", 4); u32(36u + dataBytes); f.write("WAVE", 4);
        f.write("fmt ", 4); u32(16u); u16(1); u16(1); u32((uint32_t)kOfflineRate);
        u32((uint32_t)kOfflineRate * 2u); u16(2); u16(16);
        f.write("data", 4); u32(dataBytes);
        f.write(reinterpret_cast<const char*>(out.data()), (std::streamsize)dataBytes);
    }

    SDL_AudioDeviceID dev_ = 0;
    double rate_ = 44100;
    std::mutex m_;
    float musicVol_ = 0.7f, sfxVol_ = 0.9f;
    Voice voices_[kMaxVoices];
    std::vector<float> mixf_;
    bool musicOn_ = false;
    int musicIdx_ = 0;
    double musicT_ = 0, musicPhase_ = 0, bassPhase_ = 0;
    double tempo_ = 0.5, musicBase_ = 220.0, musicAmp_ = 0.032;
    int scale_ = 1;

    bool offline_ = false;
    std::string dumpPath_;
    std::vector<Rec> recs_;
    Uint32 startedMs_ = 0;
    double lastDump_ = -10.0;
};

} // namespace

std::unique_ptr<IAudio> CreateSynthAudio() { return std::make_unique<SynthAudio>(); }

} // namespace cs
