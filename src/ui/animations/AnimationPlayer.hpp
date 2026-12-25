#pragma once
// AnimationPlayer: turns the game's events into animations and plays them in order. While they play,
// things look as they did before: units keep their old health until the blow lands, and units already
// gone from the game stay on screen until they blow up.

#include <deque>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ui/ScreenPart.hpp"
#include "ui/animations/Animation.hpp"

namespace im {

class AnimationPlayer final : public ScreenPart {
public:
    using ScreenPart::ScreenPart;

    // Takes the game's events. salvo: its ranged attacks play together, a fraction of a second apart.
    void playEvents(bool salvo);
    void update(float dt);
    bool isBusy() const { return !queue_.empty(); }
    bool isAboutViewer() const { return queue_.empty() || queue_.front()->focus; }
    std::vector<const Animation*> live() const;  // the ones playing right now
    const std::string& caption() const { return caption_; }  // what a rival is doing right now, in words
    void clearCaption() { caption_.clear(); }

    // ---- how things look while animations play
    int hpOf(const Unit& u) const;
    int ownerOf(const City& c) const;
    bool facesLeft(const Unit& u) const;
    bool isGhost(int unit) const;
    std::vector<const Unit*> ghosts() const;  // units gone from the game that are still on screen
    // Is a move of this unit playing (then `playing` is set) or waiting to play?
    bool isUnderWay(int unit, sf::Vector2f& pos, P& tile, bool& playing) const;
    std::string unitLabel(int uid) const;  // "Azure Light Tank", "your Recon", "an unseen aircraft"

    // ---- effects, for the animations to use
    void turn(int unit, bool left) { facesLeft_[unit] = left; }
    void showHp(int unit, int hp) { hp_[unit] = hp; }
    void showOwner(int city) { owner_.erase(city); }  // the real one from now on
    void dropGhost(int seq);
    void addFloater(sf::Vector2f pos, std::string text, sf::Color color) { floaters_.push_back({pos, std::move(text), color, 0.f}); }
    void addExplosion(sf::Vector2f pos, bool big) { explosions_.push_back({pos, 0.f, big}); }

    void drawExplosions(Batch& batch) const;
    void drawFloaters(MapCanvas& canvas) const;

private:
    struct Ghost {
        std::unique_ptr<const Unit> unit;
        int seq = 0;  // shown until the animation with this number starts
    };
    struct Floater {
        sf::Vector2f pos;  // world pixels
        std::string text;
        sf::Color color;
        float t = 0.f;
    };
    struct Explosion {
        sf::Vector2f pos;
        float t = 0.f;
        bool big = false;
    };

    std::unique_ptr<Animation> animationFor(const GameEvent& e) const;
    void announce(const GameEvent& e);  // events told with a banner or a sound instead
    void addGhost(int type, const GameEvent& e, int hp, bool done, int seq);
    void begin(Animation& a);
    bool playBatch();  // true while it plays
    bool nearViewer(P p, int r) const;  // within r tiles of the viewer's units or cities

    std::deque<std::unique_ptr<Animation>> queue_;
    int seq_ = 0;
    int batchSeq_ = 0;
    int playingSeq_ = 0;
    std::vector<Ghost> ghosts_;
    std::map<int, int> hp_;          // unit -> what to show instead of its health
    std::map<int, int> owner_;       // city -> who to show as its owner
    std::map<int, bool> facesLeft_;
    std::vector<Floater> floaters_;
    std::vector<Explosion> explosions_;
    std::string caption_;
};

}  // namespace im
