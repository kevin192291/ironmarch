#pragma once
// Sound effects synthesised at startup: no audio files needed.

#include <SFML/Audio.hpp>
#include <array>
#include <vector>

namespace im {

enum class Sfx : int { Click, Select, Move, Shot, Explode, Build, Found, Tech, Turn, Error, Victory, Defeat, Count };

class Sound {
public:
    void init(bool enabled);
    void play(Sfx s, float volume = 70.f);
    bool muted = false;

private:
    std::array<sf::SoundBuffer, static_cast<size_t>(Sfx::Count)> buffers_;
    std::vector<sf::Sound> voices_;
    size_t next_ = 0;
    bool ok_ = false;
};

}  // namespace im
