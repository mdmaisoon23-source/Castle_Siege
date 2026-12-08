// Procedural audio backend: synthesised UI blips + a quiet ambient loop, no assets.
#include "Engine.h"

#include <SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace cs {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr int kMaxVoices = 16;

struct Voice {
    bool active = false;
    double phase = 0, freq = 440, freqEnd = 440, t = 0, dur = 0.12, amp = 0.2;
    int harm = 0;  // 0 = pure sine, 1 = add an octave for a grittier hit
};

class SynthAudio final : public IAudio {
public:
    bool Init(const std::string&) override {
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

    void PlayEvent(const std::string& path) override {
        if (dev_ == 0) return;
        uint32_t h = 2166136261u;
        for (unsigned char c : path) { h ^= c; h *= 16777619u; }

        double f = 300.0 + (h % 600u);
        double dur = 0.12;
        int harm = 0;
        if (path.find("click") != std::string::npos)      { f = 880.0; dur = 0.07; }
        else if (path.find("build") != std::string::npos) { f = 523.0; }
        else if (path.find("upgrade") != std::string::npos) { f = 659.0; }
        else if (path.find("battle") != std::string::npos) { f = 294.0; dur = 0.20; harm = 1; }
        f *= 1.0 + double(int(h % 7u) - 3) * 0.01;  // small hash jitter per call

        std::lock_guard<std::mutex> lk(m_);
        for (auto& v : voices_) {
            if (v.active) continue;
            v = Voice{};
            v.active = true; v.freq = f; v.freqEnd = f * 0.75;
            v.dur = dur; v.amp = 0.20; v.harm = harm;
            break;
        }
    }

    void PlayMusic(const std::vector<std::string>&, bool) override {
        std::lock_guard<std::mutex> lk(m_);
        musicOn_ = true;
    }
    void StopMusic() override {
        std::lock_guard<std::mutex> lk(m_);
        musicOn_ = false;
    }

    void Update() override {}

    void Shutdown() override {
        StopMusic();
        if (dev_) { SDL_CloseAudioDevice(dev_); dev_ = 0; }
    }

private:
    static void Callback(void* ud, Uint8* stream, int len) {
        static_cast<SynthAudio*>(ud)->Mix(reinterpret_cast<int16_t*>(stream), len / (int)sizeof(int16_t));
    }

    void Mix(int16_t* out, int n) {
        std::lock_guard<std::mutex> lk(m_);
        mixf_.assign((size_t)n, 0.f);
        const double dt = 1.0 / rate_;

        for (auto& v : voices_) {
            if (!v.active) continue;
            for (int i = 0; i < n; ++i) {
                if (v.t >= v.dur) { v.active = false; break; }
                double k = v.t / v.dur;
                double f = v.freq + (v.freqEnd - v.freq) * k;
                double env = std::min(1.0, v.t / 0.005) * (1.0 - k) * (1.0 - k);
                double s = std::sin(v.phase);
                if (v.harm) s = s * 0.7 + std::sin(v.phase * 2.0) * 0.3;
                mixf_[(size_t)i] += (float)(s * env * v.amp);
                v.phase += 2.0 * kPi * f * dt;
                if (v.phase > 2.0 * kPi) v.phase -= 2.0 * kPi;
                v.t += dt;
            }
        }

        if (musicOn_) {
            static const int notes[8] = { 0, 3, 5, 7, 10, 7, 5, 3 };  // A minor pentatonic
            const double noteDur = 0.6;
            for (int i = 0; i < n; ++i) {
                musicT_ += dt;
                if (musicT_ >= noteDur) { musicT_ -= noteDur; musicIdx_ = (musicIdx_ + 1) % 8; }
                double f = 220.0 * std::pow(2.0, notes[musicIdx_] / 12.0);
                double env = std::min(1.0, std::min(musicT_, noteDur - musicT_) / 0.05);
                mixf_[(size_t)i] += (float)(0.035 * env * (std::sin(musicPhase_) + 0.5 * std::sin(musicPhase_ * 2.0)));
                musicPhase_ += 2.0 * kPi * f * dt;
                if (musicPhase_ > 2.0 * kPi) musicPhase_ -= 2.0 * kPi;
            }
        }

        for (int i = 0; i < n; ++i) {
            float s = std::clamp(mixf_[(size_t)i], -1.f, 1.f);
            out[i] = (int16_t)(s * 32767.f);
        }
    }

    SDL_AudioDeviceID dev_ = 0;
    double rate_ = 44100;
    std::mutex m_;
    Voice voices_[kMaxVoices];
    std::vector<float> mixf_;
    bool musicOn_ = false;
    int musicIdx_ = 0;
    double musicT_ = 0, musicPhase_ = 0;
};

} // namespace

std::unique_ptr<IAudio> CreateSynthAudio() { return std::make_unique<SynthAudio>(); }

} // namespace cs
