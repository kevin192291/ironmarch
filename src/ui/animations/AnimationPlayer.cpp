#include "ui/animations/AnimationPlayer.hpp"

#include <algorithm>
#include <cctype>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"
#include "ui/animations/AttackAnimation.hpp"
#include "ui/animations/TileAnimations.hpp"
#include "ui/animations/MoveAnimation.hpp"

namespace im {

using namespace screen;

// ---------------------------------------------------------------- from events to animations

std::unique_ptr<Animation> AnimationPlayer::animationFor(const GameEvent& e) const {
    switch (e.kind) {
        case Ev::Move: return e.path.size() < 2 ? nullptr : std::make_unique<MoveAnimation>(screen_, e);
        case Ev::Attack: {
            const Unit* attacker = game().unit(e.unit);
            return std::make_unique<AttackAnimation>(screen_, e, attacker && attacker->isRanged());
        }
        case Ev::Destroyed: return std::make_unique<DestroyedAnimation>(screen_, e);
        case Ev::Claim: return std::make_unique<ClaimAnimation>(screen_, e);
        case Ev::Board: return std::make_unique<BoardAnimation>(screen_, e);
        case Ev::Unload: return std::make_unique<UnloadAnimation>(screen_, e);
        case Ev::Recruit: return std::make_unique<RecruitAnimation>(screen_, e);
        default: return nullptr;
    }
}

void AnimationPlayer::playEvents(bool salvo) {
    const Game& g = game();
    std::map<int, int> destroyedOwner;  // units already removed from the game by the time we animate
    for (const GameEvent& e : g.events)
        if (e.kind == Ev::Destroyed) destroyedOwner[e.unit] = e.player;
    auto ownerOfUnit = [&](int uid) {
        if (const Unit* u = g.unit(uid)) return u->owner();
        auto it = destroyedOwner.find(uid);
        return it != destroyedOwner.end() ? it->second : -1;
    };
    const int batch = salvo ? ++batchSeq_ : 0;
    float nextShot = 0.f;
    std::map<int, float> landsAt;  // unit id -> when the shell that hits it lands, in the salvo
    for (const GameEvent& e : g.events) {
        const bool byHuman = e.player >= 0 && e.player < static_cast<int>(g.players.size()) && g.player(e.player).human;
        // Rivals are shown only when the player could care: near their units and cities, or against them.
        constexpr int kSight = 10;
        const bool againstViewer = ownerOfUnit(e.other) == viewer() || (e.kind == Ev::Claim && e.a == viewer());
        const bool shown = byHuman || (GameScreen::aiSpeed < 2 && (nearViewer(e.to, kSight) || againstViewer));
        if ((e.kind != Ev::MineOpened && e.kind != Ev::MineFactory) || shown) announce(e);
        if (!shown) continue;

        const Unit* actor = e.kind == Ev::Destroyed ? nullptr : g.unit(e.unit);
        const bool unseen = actor && !g.canSee(viewer(), *actor);
        if (unseen && (e.kind == Ev::Move || e.kind == Ev::Unload || e.kind == Ev::Recruit)) continue;
        std::unique_ptr<Animation> a = animationFor(e);
        if (!a) continue;
        a->seq = ++seq_;
        a->unseen = unseen;
        a->focus = e.player == viewer() || nearViewer(e.to, 2) || againstViewer;

        if (e.kind == Ev::Attack) {
            // Show the HP from before the fight until each blow lands (the first attack's, if several hit one unit).
            hp_.try_emplace(e.unit, e.hpA);
            hp_.try_emplace(e.other, e.hpB);
            if (batch && actor && actor->isGun()) {
                a->batch = batch;
                a->delay = nextShot;
                nextShot += 0.13f;
                landsAt[e.other] = static_cast<const AttackAnimation&>(*a).landsAt();
            }
        } else if (e.kind == Ev::Destroyed) {
            if (auto it = landsAt.find(e.unit); batch && it != landsAt.end()) {
                a->batch = batch;  // blows up when its shell lands, while the others are still flying
                a->delay = it->second;
            }
            auto it = hp_.find(e.unit);
            addGhost(e.other, e, it != hp_.end() ? it->second : 1, false, a->seq);
        } else if (e.kind == Ev::Board) {
            addGhost(e.a, e, std::max(1, e.b), true, a->seq);  // until it has walked to the transport
        } else if (e.kind == Ev::Claim) {
            owner_[e.other] = e.a;
        }
        queue_.push_back(std::move(a));
    }
    game().events.clear();
}

void AnimationPlayer::announce(const GameEvent& e) {
    const Game& g = game();
    const auto empire = [&](int pid) { return g.player(pid).empire; };
    switch (e.kind) {
        case Ev::MineOpened:
            addFloater(tileCenter(e.to) - sf::Vector2f{0.f, 8.f}, "Open!", sf::Color(255, 226, 110));
            snd_.play(Sfx::Build, 45.f);
            break;
        case Ev::MineFactory:
            addFloater(tileCenter(e.to) - sf::Vector2f{0.f, 8.f}, "Factory!", sf::Color(255, 226, 110));
            snd_.play(Sfx::Build, 45.f);
            break;
        case Ev::Built:
            if (e.player == viewer()) snd_.play(Sfx::Build, 45.f);
            break;
        case Ev::Unlocked: {
            if (e.player < 0 || !g.player(e.player).human) break;
            const Unit& kind = unitKind(e.other);
            screen_.showBanner("New unit: " + kind.name() + "!",
                               kind.needsFactory() ? "Recruit it in a city with a Factory." : "Recruit it in any of your cities.", 2.6f);
            snd_.play(Sfx::Tech, 55.f);
            break;
        }
        case Ev::Eliminated:
            if (g.players.size() > 8 && e.player != viewer() && e.a != viewer()) break;  // with many empires, only news about one's own
            screen_.showBanner("The " + empire(e.player) + " has fallen!", "Conquered by the " + empire(e.a) + ".", 2.8f);
            snd_.play(e.player == viewer() ? Sfx::Defeat : Sfx::Victory, 55.f);
            break;
        default: break;
    }
}

void AnimationPlayer::addGhost(int type, const GameEvent& e, int hp, bool done, int seq) {
    std::unique_ptr<Unit> copy = UnitCatalog::instance().create(type, e.unit, e.player, e.to);
    copy->restore(hp, done, done, 0);
    ghosts_.push_back({std::move(copy), seq});
}

bool AnimationPlayer::nearViewer(P p, int r) const {
    if (p == kNoPos) return false;
    for (const Unit* u : game().units.near(p, r))
        if (u->owner() == viewer()) return true;
    for (const City& c : game().cities)
        if (c.owner() == viewer() && manhattan(c.pos(), p) <= r) return true;
    return false;
}

// ---------------------------------------------------------------- playing

void AnimationPlayer::begin(Animation& a) {
    a.started = true;
    if (a.player() != viewer() && a.focus && a.movesCamera()) screen_.camera().bringIntoView(a.place());  // look where a rival is up to something
    if (std::string words = a.caption(); !words.empty()) {
        words[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(words[0])));
        caption_ = std::move(words);
    }
    a.begin();
}

void AnimationPlayer::update(float dt) {
    for (Floater& f : floaters_) f.t += dt;
    std::erase_if(floaters_, [](const Floater& f) { return f.t > 1.3f; });
    for (Explosion& e : explosions_) e.t += dt;
    std::erase_if(explosions_, [](const Explosion& e) { return e.t > 0.5f; });

    // Several short animations can finish in one frame.
    for (int guard = 0; guard < 8 && !queue_.empty(); ++guard) {
        Animation& first = *queue_.front();
        if (!first.started) {
            playingSeq_ = first.seq;
            std::erase_if(ghosts_, [&](const Ghost& gh) { return gh.seq < playingSeq_; });
            begin(first);
        }
        first.t += dt;
        dt = 0.f;
        if (first.batch != 0) {
            if (playBatch()) break;
            continue;
        }
        first.advance();
        if (!first.isFinished()) break;
        first.end();
        queue_.pop_front();
    }
    if (queue_.empty()) {
        ghosts_.clear();
        hp_.clear();
        owner_.clear();
    }
}

bool AnimationPlayer::playBatch() {
    // The animations of one batch play together, each from its own delay; the batch ends when all have.
    const float clock = queue_.front()->t;
    const int batch = queue_.front()->batch;
    size_t n = 0;
    bool playing = false;
    for (; n < queue_.size() && queue_[n]->batch == batch; ++n) {
        Animation& a = *queue_[n];
        if (!a.started) {
            if (clock < a.delay) {
                playing = true;
                continue;
            }
            begin(a);
        }
        a.t = clock - a.delay;
        a.advance();
        if (!a.isFinished()) playing = true;
    }
    if (playing) return true;
    for (size_t k = 0; k < n; ++k) queue_.pop_front();
    return false;
}

std::vector<const Animation*> AnimationPlayer::live() const {
    std::vector<const Animation*> out;
    for (const auto& a : queue_) {
        const Animation& first = *queue_.front();
        if (a.get() != &first && (first.batch == 0 || a->batch != first.batch)) break;
        if (a->isPlaying()) out.push_back(a.get());
    }
    return out;
}

// ---------------------------------------------------------------- how things look meanwhile

int AnimationPlayer::hpOf(const Unit& u) const {
    auto it = hp_.find(u.id());
    return it != hp_.end() ? it->second : u.hp();
}

int AnimationPlayer::ownerOf(const City& c) const {
    auto it = owner_.find(c.id());
    return it != owner_.end() ? it->second : c.owner();
}

bool AnimationPlayer::facesLeft(const Unit& u) const {
    auto it = facesLeft_.find(u.id());
    return it != facesLeft_.end() ? it->second : u.pos().x > game().map.w / 2;  // at first, towards the middle
}

bool AnimationPlayer::isGhost(int unit) const {
    return std::any_of(ghosts_.begin(), ghosts_.end(), [&](const Ghost& gh) { return gh.unit->id() == unit; });
}

std::vector<const Unit*> AnimationPlayer::ghosts() const {
    std::vector<const Unit*> out;
    for (const Ghost& gh : ghosts_)
        if (playingSeq_ < gh.seq) out.push_back(gh.unit.get());
    return out;
}

void AnimationPlayer::dropGhost(int seq) {
    std::erase_if(ghosts_, [&](const Ghost& gh) { return gh.seq == seq; });
}

bool AnimationPlayer::isUnderWay(int unit, sf::Vector2f& pos, P& tile, bool& playing) const {
    for (const auto& a : queue_)
        if (a->carries(unit, pos, tile)) {
            playing = a->started;
            return true;
        }
    return false;
}

std::string AnimationPlayer::unitLabel(int uid) const {
    const Unit* u = game().unit(uid);
    for (const Ghost& gh : ghosts_)
        if (gh.unit->id() == uid) u = gh.unit.get();
    if (!u) return "unit";
    if (!game().canSee(viewer(), *u)) return "an unseen aircraft";
    const std::string whose = u->owner() == viewer() ? "your" : game().player(u->owner()).adjective();
    return whose + " " + u->name();
}

void AnimationPlayer::drawExplosions(Batch& batch) const {
    for (const Explosion& e : explosions_) {
        const int frame = std::clamp(static_cast<int>(e.t / 0.5f * 4.f), 0, 3);
        const float s = e.big ? 46.f : 26.f;
        addQuad(batch, {e.pos.x - s / 2.f, e.pos.y - s / 2.f}, {s, s}, art_.explosion(frame));
    }
}

void AnimationPlayer::drawFloaters(MapCanvas& canvas) const {
    if (!canvas.showsDetail()) return;
    for (const Floater& f : floaters_) {
        const float k = std::clamp(f.t / 1.3f, 0.f, 1.f);
        sf::Color c = f.color;
        c.a = static_cast<uint8_t>(255.f * (k < 0.7f ? 1.f : (1.f - k) / 0.3f));
        canvas.text(f.text, f.pos - sf::Vector2f{0.f, 22.f * k + 8.f}, 12, c, true, 2.f);
    }
}

}  // namespace im
