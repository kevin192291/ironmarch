#include "ui/Sound.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "core/Geometry.hpp"
#include "core/Random.hpp"

namespace im {

namespace {

constexpr unsigned kRate = 22050;
constexpr float kPi = 3.14159265f;

enum class Wave { Square, Triangle, Sine, Saw };

struct Synth {
    std::vector<float> buf;
    Rng rng{12345};

    void tone(float freq, float dur, Wave w, float vol, float decay = 6.f, float slide = 0.f, float at = -1.f) {
        const size_t start = at < 0 ? buf.size() : static_cast<size_t>(at * kRate);
        const size_t n = static_cast<size_t>(dur * kRate);
        if (buf.size() < start + n) buf.resize(start + n, 0.f);
        float phase = 0.f;
        for (size_t i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / kRate;
            const float f = freq + slide * t;
            phase += f / kRate;
            phase -= std::floor(phase);
            float v = 0.f;
            switch (w) {
                case Wave::Square: v = phase < 0.5f ? 1.f : -1.f; break;
                case Wave::Triangle: v = 4.f * std::abs(phase - 0.5f) - 1.f; break;
                case Wave::Sine: v = std::sin(phase * 2.f * kPi); break;
                case Wave::Saw: v = 2.f * phase - 1.f; break;
            }
            const float attack = std::min(1.f, t * 400.f);
            buf[start + i] += v * vol * attack * std::exp(-decay * t);
        }
    }
    void noise(float dur, float vol, float decay, float smooth, float at = -1.f) {
        const size_t start = at < 0 ? buf.size() : static_cast<size_t>(at * kRate);
        const size_t n = static_cast<size_t>(dur * kRate);
        if (buf.size() < start + n) buf.resize(start + n, 0.f);
        float lp = 0.f;
        for (size_t i = 0; i < n; ++i) {
            const float t = static_cast<float>(i) / kRate;
            const float r = static_cast<float>(rng.unit() * 2.0 - 1.0);
            lp += (r - lp) * smooth;
            buf[start + i] += lp * vol * std::exp(-decay * t);
        }
    }
    void rest(float dur) { buf.resize(buf.size() + static_cast<size_t>(dur * kRate), 0.f); }

    std::vector<std::int16_t> pcm() const {
        std::vector<std::int16_t> out(buf.size());
        for (size_t i = 0; i < buf.size(); ++i)
            out[i] = static_cast<std::int16_t>(std::clamp(buf[i], -1.f, 1.f) * 30000.f);
        return out;
    }
};

std::vector<std::int16_t> make(Sfx s) {
    Synth y;
    switch (s) {
        case Sfx::Click: y.tone(1800.f, 0.03f, Wave::Square, 0.18f, 90.f); break;
        case Sfx::Select:
            y.tone(660.f, 0.045f, Wave::Square, 0.16f, 20.f);
            y.tone(990.f, 0.06f, Wave::Square, 0.16f, 20.f);
            break;
        case Sfx::Move:
            y.noise(0.09f, 0.5f, 30.f, 0.08f);
            y.tone(110.f, 0.09f, Wave::Triangle, 0.35f, 30.f, -300.f, 0.f);
            break;
        case Sfx::Shot:
            y.noise(0.12f, 0.9f, 28.f, 0.5f);
            y.noise(0.1f, 0.7f, 30.f, 0.5f, 0.09f);
            y.noise(0.1f, 0.6f, 30.f, 0.5f, 0.17f);
            break;
        case Sfx::Explode:
            y.noise(0.7f, 1.0f, 5.f, 0.05f);
            y.tone(70.f, 0.6f, Wave::Sine, 0.6f, 5.f, -60.f, 0.f);
            break;
        case Sfx::Build:
            y.tone(523.f, 0.07f, Wave::Square, 0.12f, 10.f);
            y.tone(659.f, 0.07f, Wave::Square, 0.12f, 10.f);
            y.tone(784.f, 0.14f, Wave::Square, 0.12f, 10.f);
            break;
        case Sfx::Found:
            y.tone(392.f, 0.1f, Wave::Triangle, 0.4f, 4.f);
            y.tone(523.f, 0.1f, Wave::Triangle, 0.4f, 4.f);
            y.tone(659.f, 0.1f, Wave::Triangle, 0.4f, 4.f);
            y.tone(784.f, 0.3f, Wave::Triangle, 0.4f, 4.f);
            break;
        case Sfx::Tech:
            for (float f : {523.f, 659.f, 784.f, 1047.f}) y.tone(f, 0.08f, Wave::Sine, 0.4f, 6.f);
            y.tone(1047.f, 0.25f, Wave::Sine, 0.3f, 8.f);
            break;
        case Sfx::Turn:
            y.tone(659.f, 0.12f, Wave::Sine, 0.35f, 10.f);
            y.tone(988.f, 0.3f, Wave::Sine, 0.3f, 8.f);
            break;
        case Sfx::Error: y.tone(110.f, 0.16f, Wave::Square, 0.18f, 6.f); break;
        case Sfx::Victory:
            for (float f : {392.f, 523.f, 659.f, 784.f}) y.tone(f, 0.14f, Wave::Triangle, 0.4f, 3.f);
            y.tone(1047.f, 0.6f, Wave::Triangle, 0.4f, 2.f);
            break;
        case Sfx::Defeat:
            for (float f : {392.f, 349.f, 311.f}) y.tone(f, 0.22f, Wave::Triangle, 0.4f, 3.f);
            y.tone(262.f, 0.7f, Wave::Triangle, 0.4f, 2.f);
            break;
        default: y.rest(0.01f); break;
    }
    return y.pcm();
}

}  // namespace

void Sound::init(bool enabled) {
    muted = !enabled;
    ok_ = true;
    for (int i = 0; i < static_cast<int>(Sfx::Count); ++i) {
        const auto pcm = make(static_cast<Sfx>(i));
        if (!buffers_[static_cast<size_t>(i)].loadFromSamples(pcm.data(), pcm.size(), 1, kRate, {sf::SoundChannel::Mono}))
            ok_ = false;
    }
    if (!ok_) return;
    voices_.clear();
    for (int i = 0; i < 8; ++i) voices_.emplace_back(buffers_[0]);
}

void Sound::play(Sfx s, float volume) {
    if (muted || !ok_ || voices_.empty()) return;
    sf::Sound& v = voices_[next_];
    next_ = (next_ + 1) % voices_.size();
    v.stop();
    v.setBuffer(buffers_[static_cast<size_t>(s)]);
    v.setVolume(volume);
    v.play();
}

}  // namespace im
