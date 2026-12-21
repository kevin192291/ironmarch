#include "GameScreen.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <ctime>

#include "Ai.hpp"
#include "HallOfFame.hpp"
#include "MapRender.hpp"
#include "Paths.hpp"
#include "Save.hpp"

namespace im {

int GameScreen::aiSpeed = 0;

namespace {

constexpr float kTopH = 22.f;
constexpr float kSideW = 212.f;
constexpr float kStatusH = 18.f;
constexpr float kT = static_cast<float>(kTile);
const sf::Color kOcean{30, 66, 132};

using K = sf::Keyboard::Key;

std::string plus(int v) { return (v >= 0 ? "+" : "") + std::to_string(v); }

sf::Color msgColor(MsgKind k) {
    switch (k) {
        case MsgKind::Good: return {0, 110, 0};
        case MsgKind::Bad: return {170, 0, 0};
        case MsgKind::Combat: return {130, 50, 0};
        case MsgKind::Research: return {0, 0, 150};
        case MsgKind::City: return {0, 90, 110};
        default: return {0, 0, 0};
    }
}

sf::Vector2f at(P p) { return {static_cast<float>(p.x) * kT, static_cast<float>(p.y) * kT}; }

void addLine(sf::VertexArray& va, const Art& art, sf::Vector2f a, sf::Vector2f b, float th, sf::Color col) {
    const sf::Vector2f d = b - a;
    const float len = std::hypot(d.x, d.y);
    if (len < 0.01f) return;
    const sf::Vector2f n{-d.y / len * th / 2.f, d.x / len * th / 2.f};
    const sf::IntRect w = art.white();
    const sf::Vector2f uv{static_cast<float>(w.position.x) + 0.5f, static_cast<float>(w.position.y) + 0.5f};
    const sf::Vertex v[4] = {{a + n, col, uv}, {b + n, col, uv}, {b - n, col, uv}, {a - n, col, uv}};
    va.append(v[0]);
    va.append(v[1]);
    va.append(v[2]);
    va.append(v[0]);
    va.append(v[2]);
    va.append(v[3]);
}

}  // namespace

GameScreen::GameScreen(Ui& ui, Art& art, Sound& sound, std::unique_ptr<Game> game)
    : ui_(ui), art_(art), snd_(sound), g_(std::move(game)) {
    mapText_ = std::make_unique<sf::Text>(ui_.fontBold, "", 12);
    for (const Player& p : g_->players)
        if (p.human) {
            viewer_ = p.id;
            break;
        }
    if (g_->players[static_cast<size_t>(g_->current)].human) viewer_ = g_->current;
    g_->events.clear();  // what happened before this screen existed is not replayed
}

void GameScreen::setStatus(const std::string& s) {
    status_ = s;
    statusTime_ = 4.f;
}

bool GameScreen::humanTurn() const { return !g_->over && g_->players[static_cast<size_t>(g_->current)].human; }

bool GameScreen::canCommand() const {
    return humanTurn() && g_->current == viewer_ && anims_.empty() && dlg_ == Dlg::None;
}

sf::FloatRect GameScreen::centered(float w, float h) const {
    w = std::min(w, W_ - 8.f);
    h = std::min(h, H_ - 8.f);
    return {{std::round((W_ - w) / 2.f), std::round((H_ - h) / 2.f)}, {w, h}};
}

// "Artillery" and "Infantry" stay as they are; "Light Tank" becomes "Light Tanks".
static std::string plural(int type, int n) {
    std::string s = unitInfo(type).name;
    if (n != 1 && !s.empty() && s.back() != 'y') s += 's';
    return s;
}

std::string GameScreen::unitLine(int type) const {
    const UnitInfo& u = unitInfo(type);
    std::string s = "Atk " + std::to_string(u.attack) + "  Def " + std::to_string(u.defense) + "  Move " + std::to_string(u.moves);
    if (u.maxRange > 1) s += "  Range " + std::to_string(u.minRange) + "-" + std::to_string(u.maxRange);
    return s;
}

std::string GameScreen::unitLabel(int uid) const {
    const Unit* u = g_->unit(uid);
    for (const Ghost& gh : ghosts_)
        if (gh.u.id == uid) u = &gh.u;
    if (!u) return "unit";
    const std::string adj = u->owner == viewer_ ? "your" : g_->players[static_cast<size_t>(u->owner)].adjective();
    return adj + " " + unitInfo(u->type).name;
}

void GameScreen::openDialog(const std::string& which) {
    if (which == "city") {
        for (const City& c : g_->cities)
            if (c.owner == viewer_) {
                openCity(c.id);
                return;
            }
    }
    if (which == "research") dlg_ = Dlg::Research;
    if (which == "help") dlg_ = Dlg::Help;
    if (which == "menu") dlg_ = Dlg::Menu;
    if (which == "gameover") dlg_ = Dlg::GameOver;
    if (which == "select") {
        // Prefer a unit that has someone to attack, so the screenshot shows both colours.
        int pick = -1;
        for (const Unit& u : g_->units)
            if (u.owner == viewer_ && g_->canAct(u)) {
                if (pick < 0) pick = u.id;
                if (!g_->attackTargets(u).empty()) {
                    pick = u.id;
                    break;
                }
            }
        if (pick >= 0) select(pick);
    }
}

void GameScreen::openCity(int cityId) {
    dlgCity_ = cityId;
    dlg_ = Dlg::City;
    cityScrollFor_ = -1;  // the unit list starts at the top each time the window opens
    snd_.play(Sfx::Click, 40.f);
}

void GameScreen::closeDialog() {
    if (dlg_ == Dlg::Research) {
        // Closing without a pick still gives the new University's unit: the one highlighted.
        Player& p = me();
        if (p.breakthroughs > 0 && g_->current == viewer_ && p.research >= 0) {
            const int t = p.research;
            if (g_->useBreakthrough(viewer_, t)) {
                drainEvents();
                setStatus(std::string("Your new University discovered the ") + unitInfo(t).name + ". You can recruit it now.");
            }
        }
        if (researchIntro_) {
            // Back to the city it was bought in, ready to recruit the new unit.
            researchIntro_ = false;
            dlg_ = g_->city(dlgCity_) ? Dlg::City : Dlg::None;
            return;
        }
    }
    dlg_ = Dlg::None;
    researchIntro_ = false;
}

std::string GameScreen::researchEta(int type) const {
    const Player& p = g_->players[static_cast<size_t>(viewer_)];
    const int rpt = g_->researchPerTurn(viewer_);
    if (type >= 0 && p.breakthroughs > 0) return "now";  // a University bought this turn discovers it at once
    if (type < 0 || rpt <= 0) return "";
    const int left = std::max(0, unitInfo(type).researchCost - p.rp);
    const int turns = std::max(1, (left + rpt - 1) / rpt);
    return turns == 1 ? "next turn" : std::to_string(turns) + " turns";
}

// ---------------------------------------------------------------- frame

GameScreen::Action GameScreen::frame(sf::RenderTarget& target, Input& in, float dt) {
    t_ = &target;
    in_ = &in;
    dt_ = dt;
    time_ += dt;
    pending_ = Action::None;
    ui_.begin(target, in);
    const sf::Vector2f sz = ui_.size();
    W_ = sz.x;
    H_ = sz.y;
    layout();
    placeMap();
    if (statusTime_ > 0.f) statusTime_ -= dt;
    if (bannerTime_ > 0.f) bannerTime_ -= dt;
    if (pingTime_ > 0.f) pingTime_ -= dt;
    dlgAtStart_ = dlg_;

    detectTurnStart();
    updateAnims(dt * speedFactor());
    if (anims_.empty()) runAi();
    if (g_->over && anims_.empty() && !gameOverShown_) {
        gameOverShown_ = true;
        deselect();
        dlg_ = Dlg::GameOver;
        recordHallOfFame();
        snd_.play(g_->winner == viewer_ ? Sfx::Victory : Sfx::Defeat);
    }

    const bool modal = dlg_ != Dlg::None;
    ui_.enabled = !modal;
    if (!modal) handleKeys();
    if (reSel_ >= 0 && canCommand()) {
        sel_ = reSel_;
        reSel_ = -1;
    }
    Unit* su = selected();
    if (su && canCommand()) {
        mm_ = g_->moveMap(*su);
        targets_ = g_->attackTargets(*su, mm_);
        squad_ = g_->squad(*su);
        if (reAim_) {
            // A volley has played: the guns still ready aim at the next enemy.
            aiming_ = true;
            volley_ = reAim_ == 2 && squad_.size() >= 2;
            reAim_ = 0;
        }
        if (squad_.size() < 2) volley_ = false;
    } else {
        mm_ = MoveMap{};
        targets_.clear();
        squad_.clear();
        aiming_ = false;
    }
    if (aiming_ && su) computeZone(*su);
    else zone_.clear();

    target.clear(sf::Color(40, 40, 40));
    drawMap();
    drawTopBar();
    drawSide();
    drawStatusBar();
    drawBanner();
    ui_.enabled = true;
    drawDialog();
    ui_.end();
    return pending_;
}

void GameScreen::layout() {
    rTop_ = {{0.f, 0.f}, {W_, kTopH}};
    rStatus_ = {{0.f, H_ - kStatusH}, {W_, kStatusH}};
    rSide_ = {{W_ - kSideW, kTopH}, {kSideW, H_ - kTopH - kStatusH}};
    rMap_ = {{0.f, kTopH}, {W_ - kSideW, H_ - kTopH - kStatusH}};
}

void GameScreen::placeMap() {
    const float sc = ui_.scale;
    const sf::FloatRect real{{rMap_.position.x * sc, rMap_.position.y * sc}, {rMap_.size.x * sc, rMap_.size.y * sc}};
    const float ww = static_cast<float>(g_->map.w) * kT;
    const float wh = static_cast<float>(g_->map.h) * kT;
    float s = std::min((real.size.x - 6.f * sc) / ww, (real.size.y - 6.f * sc) / wh);
    if (s >= 1.f) {
        const float fl = std::floor(s);
        if (fl / s >= 0.95f) s = fl;  // whole numbers keep the pixels crisp when it costs little room
    }
    mapScale_ = std::max(0.2f, s);
    mapOrigin_ = {std::round(real.position.x + (real.size.x - ww * mapScale_) / 2.f),
                  std::round(real.position.y + (real.size.y - wh * mapScale_) / 2.f)};
    const int k = std::clamp(static_cast<int>(std::ceil(mapScale_ - 0.001f)), 1, 3);
    if (k != rtScale_ || !world_) {
        world_ = std::make_unique<sf::RenderTexture>();
        if (!world_->resize({static_cast<unsigned>(ww) * static_cast<unsigned>(k), static_cast<unsigned>(wh) * static_cast<unsigned>(k)})) {
            world_.reset();
            return;
        }
        rtScale_ = k;
    }
}

P GameScreen::tileAtMouse() const {
    if (!rMap_.contains(in_->mouse)) return kNoPos;
    const sf::Vector2f real = in_->mouse * ui_.scale;
    const sf::Vector2f w = (real - mapOrigin_) / mapScale_;
    const P p{static_cast<int>(std::floor(w.x / kT)), static_cast<int>(std::floor(w.y / kT))};
    return g_->map.inBounds(p) ? p : kNoPos;
}

sf::Vector2f GameScreen::tileCenter(P p) const { return at(p) + sf::Vector2f{kT / 2.f, kT / 2.f}; }

float GameScreen::speedFactor() const {
    if (humanTurn() && g_->current == viewer_) return 1.f;
    float f = aiSpeed == 1 ? 2.5f : 1.f;
    if (!anims_.empty() && !anims_.front().focus) f *= 2.2f;  // rivals fighting each other: quicker
    if (in_ && in_->isHeld(K::Space)) f *= 4.f;
    return f;
}

// ---------------------------------------------------------------- turn flow

void GameScreen::detectTurnStart() {
    if (g_->turn == lastTurn_ && g_->current == lastPlayer_) return;
    lastTurn_ = g_->turn;
    lastPlayer_ = g_->current;
    caption_.clear();
    if (g_->over) return;
    const Player& p = g_->players[static_cast<size_t>(g_->current)];
    if (!p.human) {
        aiPause_ = aiSpeed == 2 ? 0.f : 0.25f;
        return;
    }
    viewer_ = g_->current;
    deselect();
    disbandArmed_ = false;
    int humans = 0;
    for (const Player& o : g_->players)
        if (o.human && o.alive) ++humans;
    if (humans > 1) dlg_ = Dlg::Handover;
    if (!saveToFile(*g_, savePath("autosave"))) setStatus("Autosave failed!");
    banner_ = "Turn " + std::to_string(g_->turn);
    bannerSub_ = p.empire + ": your move. Income " + plus(g_->income(viewer_)) + " credits.";
    bannerTime_ = 2.2f;
    snd_.play(Sfx::Turn, 45.f);
}

void GameScreen::runAi() {
    if (g_->over || dlg_ != Dlg::None || humanTurn()) return;
    if (aiPause_ > 0.f) {
        aiPause_ -= dt_ * speedFactor();
        return;
    }
    sf::Clock budget;
    for (int i = 0; i < 400; ++i) {
        const bool more = aiStep(*g_, g_->current);
        if (!more) {
            g_->endTurn();
            drainEvents();
            break;
        }
        drainEvents();
        if (!anims_.empty() || budget.getElapsedTime().asMilliseconds() > 12) break;
    }
}

void GameScreen::drainEvents(bool salvo) {
    const Game& g = *g_;
    // Does this happen near the viewer's units or cities?
    auto nearMe = [&](P p, int r) {
        if (p == kNoPos) return false;
        for (const Unit& u : g.units)
            if (u.owner == viewer_ && manhattan(u.pos, p) <= r) return true;
        for (const City& c : g.cities)
            if (c.owner == viewer_ && manhattan(c.pos, p) <= r) return true;
        return false;
    };
    std::map<int, int> destroyedOwner;  // units already removed from the game by the time we animate
    for (const GameEvent& e : g_->events)
        if (e.kind == Ev::Destroyed) destroyedOwner[e.unit] = e.player;
    auto ownerOf = [&](int uid) {
        if (const Unit* u = g.unit(uid)) return u->owner;
        auto it = destroyedOwner.find(uid);
        return it != destroyedOwner.end() ? it->second : -1;
    };
    // A salvo: guns fire a fraction of a second apart and their shells fly together.
    const int batch = salvo ? ++batchSeq_ : 0;
    float nextShot = 0.f;
    std::map<int, float> landsAt;  // unit id -> when the shell that hits it lands, in the salvo
    for (const GameEvent& e : g_->events) {
        const bool byHuman = e.player >= 0 && e.player < static_cast<int>(g.players.size()) &&
                             g.players[static_cast<size_t>(e.player)].human;
        const bool animate = aiSpeed < 2 || byHuman;
        Anim a;
        a.kind = e.kind;
        a.unit = e.unit;
        a.other = e.other;
        a.player = e.player;
        a.from = e.from;
        a.to = e.to;
        a.a = e.a;
        a.b = e.b;
        a.focus = e.player == viewer_ || nearMe(e.to, 2) || ownerOf(e.other) == viewer_ || (e.kind == Ev::Claim && e.a == viewer_);
        switch (e.kind) {
            case Ev::Move:
                if (!animate || e.path.size() < 2) break;
                a.path = e.path;
                a.dur = 0.08f * static_cast<float>(e.path.size() - 1);
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Attack:
                if (!animate) break;
                // Show the HP from before the fight until each blow lands (the first attack's, if several hit one unit).
                hpOverride_.try_emplace(e.unit, e.hpA);
                hpOverride_.try_emplace(e.other, e.hpB);
                a.hpA = e.hpA;
                a.hpB = e.hpB;
                if (const Unit* au = g_->unit(e.unit); au && isRanged(au->type)) {
                    // A shell flies the distance first: longer shots take a little longer.
                    a.ranged = true;
                    const float d = std::hypot(static_cast<float>(e.to.x - e.from.x), static_cast<float>(e.to.y - e.from.y));
                    a.hitAt = 0.14f + 0.05f * d;
                    if (batch) {
                        a.batch = batch;
                        a.delay = nextShot;
                        nextShot += 0.13f;
                        landsAt[e.other] = a.delay + a.hitAt;
                    }
                }
                a.dur = a.hitAt + 0.34f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Destroyed: {
                if (!animate) break;
                a.dur = 0.35f;
                a.seq = ++seq_;
                if (auto it = landsAt.find(e.unit); batch && it != landsAt.end()) {
                    a.batch = batch;  // blows up when its shell lands, while the others are still flying
                    a.delay = it->second;
                }
                anims_.push_back(a);
                Ghost gh;
                gh.u.id = e.unit;
                gh.u.type = e.other;
                gh.u.owner = e.player;
                gh.u.pos = e.to;
                auto it = hpOverride_.find(e.unit);
                gh.u.hp = it != hpOverride_.end() ? it->second : 1;
                gh.seq = a.seq;
                ghosts_.push_back(gh);
                break;
            }
            case Ev::Claim:
                if (!animate) break;
                ownerOverride_[e.other] = e.a;
                a.dur = 0.45f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Recruit:
                if (!animate) break;
                a.dur = 0.15f;
                a.seq = ++seq_;
                anims_.push_back(a);
                break;
            case Ev::Built:
                if (e.player == viewer_) snd_.play(Sfx::Build, 45.f);
                break;
            case Ev::Unlocked:
                if (byHuman) {
                    banner_ = std::string("New unit: ") + unitInfo(e.other).name + "!";
                    bannerSub_ = unitInfo(e.other).needsFactory ? "Recruit it in a city with a Factory." : "Recruit it in any of your cities.";
                    bannerTime_ = 2.6f;
                    snd_.play(Sfx::Tech, 55.f);
                }
                break;
            case Ev::Eliminated:
                banner_ = "The " + g.players[static_cast<size_t>(e.player)].empire + " has fallen!";
                bannerSub_ = "Conquered by the " + g.players[static_cast<size_t>(e.a)].empire + ".";
                bannerTime_ = 2.8f;
                snd_.play(e.player == viewer_ ? Sfx::Defeat : Sfx::Victory, 55.f);
                break;
            default:
                break;
        }
    }
    g_->events.clear();
}

void GameScreen::updateAnims(float dt) {
    for (Floater& f : floaters_) f.t += dt;
    floaters_.erase(std::remove_if(floaters_.begin(), floaters_.end(), [](const Floater& f) { return f.t > 1.3f; }), floaters_.end());
    for (Boom& b : booms_) b.t += dt;
    booms_.erase(std::remove_if(booms_.begin(), booms_.end(), [](const Boom& b) { return b.t > 0.5f; }), booms_.end());

    // Several short anims can finish in one frame.
    for (int guard = 0; guard < 8 && !anims_.empty(); ++guard) {
        Anim& f = anims_.front();
        if (!f.started) {
            f.started = true;
            curSeq_ = f.seq;
            ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(), [&](const Ghost& gh) { return gh.seq <= curSeq_ && gh.seq != f.seq; }),
                          ghosts_.end());
            startAnim(f);
        }
        f.t += dt;
        dt = 0.f;
        if (f.batch == 0) {
            if (f.kind == Ev::Attack) stepAttack(f);
            if (f.t < f.dur) break;
            if (f.kind == Ev::Claim) ownerOverride_.erase(f.other);
            anims_.pop_front();
            continue;
        }
        // A salvo: the anims of one batch play together, each from its own delay; the batch ends when all have.
        const float clock = f.t;
        size_t n = 0;
        bool playing = false;
        for (; n < anims_.size() && anims_[n].batch == f.batch; ++n) {
            Anim& a = anims_[n];
            if (!a.started) {
                if (clock < a.delay) {
                    playing = true;
                    continue;
                }
                a.started = true;
                startAnim(a);
            }
            a.t = clock - a.delay;
            if (a.kind == Ev::Attack) stepAttack(a);
            if (a.t < a.dur) playing = true;
        }
        if (playing) break;
        for (size_t k = 0; k < n; ++k) anims_.pop_front();
    }
    if (anims_.empty()) {
        ghosts_.clear();
        hpOverride_.clear();
        ownerOverride_.clear();
    }
}

void GameScreen::startAnim(Anim& a) {
    const bool mine = a.player == viewer_;
    auto cap = [](std::string s) {
        if (!s.empty()) s[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(s[0])));
        return s;
    };
    const std::string empire = a.player >= 0 ? g_->players[static_cast<size_t>(a.player)].empire : "";
    switch (a.kind) {
        case Ev::Move: caption_ = cap(unitLabel(a.unit)) + " moves."; break;
        case Ev::Attack:
            caption_ = cap(unitLabel(a.unit)) + " attacks " + unitLabel(a.other) + ": -" + std::to_string(a.a) + " HP" +
                       (a.b > 0 ? ", it strikes back: -" + std::to_string(a.b) + " HP." : ".");
            break;
        case Ev::Destroyed: caption_ = cap(unitLabel(a.unit)) + " is destroyed!"; break;
        case Ev::Claim: {
            const City* c = g_->city(a.other);
            const std::string cn = c ? c->name : "a city";
            caption_ = a.a == kNeutral ? "The " + empire + " claims " + cn + "."
                                       : "The " + empire + " captures " + cn + " from the " +
                                             g_->players[static_cast<size_t>(a.a)].empire + "!";
            break;
        }
        case Ev::Recruit: {
            const City* c = g_->city(a.other);
            caption_ = "The " + empire + " recruits " + unitLabel(a.unit) + (c ? " in " + c->name : "") + ".";
            break;
        }
        default: break;
    }
    switch (a.kind) {
        case Ev::Move: {
            const int dx = a.path.back().x - a.path.front().x;
            if (dx != 0) faceLeft_[a.unit] = dx < 0;
            snd_.play(Sfx::Move, mine ? 35.f : 22.f);
            break;
        }
        case Ev::Attack:
            if (a.to.x != a.from.x) faceLeft_[a.unit] = a.to.x < a.from.x;
            if (a.to.x != a.from.x) faceLeft_[a.other] = a.from.x < a.to.x;
            if (a.ranged) snd_.play(Sfx::Shot, a.focus ? 30.f : 12.f);  // the gun fires
            break;
        case Ev::Destroyed:
            ghosts_.erase(std::remove_if(ghosts_.begin(), ghosts_.end(), [&](const Ghost& gh) { return gh.seq == a.seq; }), ghosts_.end());
            booms_.push_back({tileCenter(a.to), 0.f, true});
            snd_.play(Sfx::Explode, 60.f);
            break;
        case Ev::Claim: {
            ownerOverride_.erase(a.other);
            const City* c = g_->city(a.other);
            const sf::Color col = kPlayerColors[g_->players[static_cast<size_t>(a.player)].color];
            floaters_.push_back({tileCenter(a.to) - sf::Vector2f{0.f, 10.f},
                                 (a.a == kNeutral ? "Claimed! +" : "Captured! +") + std::to_string(c ? g_->cityIncome(*c) : 0), col, 0.f});
            snd_.play(Sfx::Found, mine ? 60.f : 40.f);
            break;
        }
        case Ev::Recruit:
            floaters_.push_back({tileCenter(a.to) - sf::Vector2f{0.f, 8.f}, "New!", sf::Color(255, 255, 200), 0.f});
            if (mine) snd_.play(Sfx::Build, 40.f);
            break;
        default:
            break;
    }
}

void GameScreen::stepAttack(Anim& a) {
    if (!a.hit && a.t >= a.hitAt) {
        a.hit = true;
        hpOverride_[a.other] = std::max(0, a.hpB - a.a);
        floaters_.push_back({tileCenter(a.to), "-" + std::to_string(a.a), sf::Color(255, 80, 60), 0.f});
        booms_.push_back({tileCenter(a.to), 0.f, false});
        snd_.play(Sfx::Shot, 55.f);
    }
    if (!a.countered && a.t >= a.hitAt + 0.16f) {
        a.countered = true;
        hpOverride_[a.unit] = std::max(0, a.hpA - a.b);
        if (a.b > 0) {
            floaters_.push_back({tileCenter(a.from), "-" + std::to_string(a.b), sf::Color(255, 160, 60), 0.f});
            booms_.push_back({tileCenter(a.from), 0.f, false});
            snd_.play(Sfx::Shot, 45.f);
        }
    }
}

std::vector<const GameScreen::Anim*> GameScreen::liveAnims() const {
    std::vector<const Anim*> out;
    if (anims_.empty()) return out;
    const Anim& f = anims_.front();
    for (const Anim& a : anims_) {
        if (&a != &f && (f.batch == 0 || a.batch != f.batch)) break;
        if (a.started && a.t < a.dur) out.push_back(&a);
    }
    return out;
}

int GameScreen::liveAttacks() const {
    int n = 0;
    for (const Anim* a : liveAnims())
        if (a->kind == Ev::Attack) ++n;
    return n;
}

// ---------------------------------------------------------------- selection and orders

Unit* GameScreen::selected() {
    Unit* u = g_->unit(sel_);
    return (u && u->owner == viewer_) ? u : nullptr;
}

void GameScreen::select(int uid) {
    const Unit* u = g_->unit(uid);
    if (!u) return;
    sel_ = uid;
    inspect_ = u->pos;
    disbandArmed_ = false;
    aiming_ = false;
    volley_ = false;
    reAim_ = 0;
    reSel_ = -1;
    snd_.play(Sfx::Select, 40.f);
}

void GameScreen::deselect() {
    sel_ = -1;
    disbandArmed_ = false;
    aiming_ = false;
    volley_ = false;
    reAim_ = 0;
    reSel_ = -1;
}

void GameScreen::setAiming(bool on, bool together) {
    Unit* su = selected();
    if (!on || !su) {
        aiming_ = false;
        volley_ = false;
        return;
    }
    const UnitInfo& info = unitInfo(su->type);
    if (!canCommand() || !g_->canAct(*su)) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("The ") + info.name + " has finished for this turn.");
        return;
    }
    if (info.maxRange > 1 && su->moved) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("The ") + info.name + " has moved this turn: guns cannot fire after moving.");
        return;
    }
    const int n = static_cast<int>(g_->squad(*su).size());
    if (together && n < 2) {
        snd_.play(Sfx::Error, 45.f);
        setStatus(std::string("No other ready ") + info.name + " here to attack with. Attack together works with several of one type in a city.");
        return;
    }
    aiming_ = true;
    volley_ = together;
    snd_.play(Sfx::Click, 40.f);
    const bool any = !g_->attackTargets(*su, g_->moveMap(*su)).empty();
    if (!any)
        setStatus(std::string("Attack: no enemy in range. The shaded area shows where the ") + info.name + " can hit.");
    else if (together)
        setStatus("All " + std::to_string(n) + " " + plural(su->type, n) + " aim together: click an enemy with a crosshair and they " +
                  (info.maxRange > 1 ? "fire" : "attack") + " until it is destroyed. A: one at a time.");
    else
        setStatus("Attack: click an enemy marked with a crosshair. Esc or right-click goes back to moving.");
}

void GameScreen::computeZone(const Unit& u) {
    const Map& m = g_->map;
    zone_.assign(static_cast<size_t>(m.w * m.h), 0);
    const UnitInfo& info = unitInfo(u.type);
    if (info.maxRange > 1) {
        // Guns hit a round area around where they stand, but not after moving.
        if (u.moved) return;
        for (int i = 0; i < m.w * m.h; ++i)
            if (inFireRange(u.type, u.pos, m.pos(i))) zone_[static_cast<size_t>(i)] = 1;
        return;
    }
    // Everyone else hits the tiles next to anywhere it can still get to.
    auto mark = [&](P s) {
        for (const P d : kDirs4) {
            const P q = s + d;
            if (m.isLand(q) && q != u.pos) zone_[static_cast<size_t>(m.index(q))] = 1;
        }
    };
    mark(u.pos);
    for (int i = 0; i < m.w * m.h; ++i)
        if (mm_.stop.size() == zone_.size() && mm_.stop[static_cast<size_t>(i)]) mark(m.pos(i));
}

void GameScreen::selectNext() {
    if (!canCommand()) return;
    std::vector<int> ids;
    for (const Unit& u : g_->units)
        if (u.owner == viewer_ && g_->canAct(u)) ids.push_back(u.id);
    if (ids.empty()) {
        setStatus("All your units have acted. Press Enter or click End Turn.");
        deselect();
        return;
    }
    int pick = ids.front();
    for (int id : ids)
        if (id > sel_) {
            pick = id;
            break;
        }
    select(pick);
}

void GameScreen::clickTile(P t) {
    if (t == kNoPos) return;
    inspect_ = t;
    Game& g = *g_;
    Unit* su = selected();
    Unit* tu = g.unitAt(t);
    const City* tc = g.cityAt(t);
    if (!canCommand()) return;
    // Attack mode: clicks only fire. Clicking the unit itself, or another of yours, leaves it.
    if (aiming_ && su) {
        if (tu && tu->owner != viewer_ && std::find(targets_.begin(), targets_.end(), t) != targets_.end()) {
            if (volley_) doVolley(t);
            else doAttack(t);
            return;
        }
        if (t == su->pos) {
            setAiming(false);
            setStatus("Back to moving: click a blue tile.");
            return;
        }
        if (tu && tu->owner == viewer_ && !tc) {
            if (g.canAct(*tu)) select(tu->id);
            return;
        }
        snd_.play(Sfx::Error, 45.f);
        const bool inZone = !zone_.empty() && zone_[static_cast<size_t>(g.map.index(t))];
        if (inZone) setStatus("No enemy there. Aim at an enemy marked with a crosshair.");
        else setStatus(std::string("Out of range: the ") + unitInfo(su->type).name + " can only hit inside the shaded area.");
        return;
    }
    // With a unit selected: attack a red target, or move to a blue tile (your cities included).
    if (su && su->pos != t) {
        if (tu && tu->owner != viewer_ && std::find(targets_.begin(), targets_.end(), t) != targets_.end()) {
            doAttack(t);
            return;
        }
        if (mm_.canStop(g.map, t)) {
            doMove(t);
            return;
        }
    }
    // Any other click on a city opens the city window. Units inside are picked from its list.
    if (tc) {
        deselect();
        openCity(tc->id);
        return;
    }
    if (su && su->pos == t) {
        deselect();
        return;
    }
    if (tu && tu->owner == viewer_) {
        if (g.canAct(*tu)) select(tu->id);
        else {
            deselect();
            setStatus(std::string("This ") + unitInfo(tu->type).name + " has finished for this turn.");
        }
        return;
    }
    if (su) {
        snd_.play(Sfx::Error, 45.f);
        if (tu && tu->owner != viewer_) setStatus("That enemy is out of reach this turn.");
        else setStatus("Out of range: pick one of the blue tiles, or right-click to cancel.");
    }
}

void GameScreen::doMove(P t) {
    const int uid = sel_;
    if (!g_->move(uid, t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents();
    const Unit* u = g_->unit(uid);
    if (!u || u->done) deselect();
    else setStatus("Moved. You can still attack a red target, or press Space to finish.");
}

void GameScreen::doAttack(P t) {
    if (!g_->attack(sel_, t)) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents();
    deselect();
}

void GameScreen::doVolley(P t) {
    const Unit* su = selected();
    if (!su) return;
    const int type = su->type;
    const P from = su->pos;
    const Unit* tu = g_->unitAt(t);
    const std::string targetName = tu ? "the " + unitLabel(tu->id) : "the enemy";
    const VolleyResult r = g_->volley(sel_, t);
    if (r.shots == 0) {
        snd_.play(Sfx::Error, 45.f);
        return;
    }
    drainEvents(true);
    deselect();
    // Say what happened, then keep the rest of the squad ready to aim at the next enemy.
    const bool gun = isRanged(type);
    std::string msg = std::to_string(r.shots) + " " + plural(type, r.shots) + (gun ? " fired" : " attacked");
    if (r.left == 0) msg += r.destroyed > 1 ? ": all " + std::to_string(r.destroyed) + " enemies there destroyed." : ": " + targetName + " is destroyed.";
    else if (r.destroyed > 0) msg += ": " + std::to_string(r.destroyed) + " destroyed, " + std::to_string(r.left) + " left there.";
    else msg += ": " + targetName + " is down to " + std::to_string(r.hpLeft) + " HP.";
    if (r.lost > 0) msg += " You lost " + std::to_string(r.lost) + (r.lost == 1 ? " unit." : " units.");
    std::vector<int> rest;
    for (const Unit& u : g_->units)
        if (u.owner == viewer_ && u.type == type && u.pos == from && g_->canAct(u)) rest.push_back(u.id);
    if (!rest.empty()) {
        const Unit* next = g_->unit(g_->squad(*g_->unit(rest.front())).front());
        reSel_ = next->id;  // selected once the salvo has played
        inspect_ = from;
        const bool more = !g_->attackTargets(*next).empty();
        if (more) reAim_ = rest.size() >= 2 ? 2 : 1;
        msg += " " + std::to_string(rest.size()) + " still ready" + (more ? ": pick the next target." : ".");
    }
    setStatus(msg);
}

void GameScreen::requestEndTurn() {
    if (!canCommand()) return;
    if (g_->readyUnits(viewer_) > 0) dlg_ = Dlg::ConfirmEnd;
    else endTurnNow();
}

void GameScreen::endTurnNow() {
    deselect();
    g_->endTurn();
    drainEvents();
}

void GameScreen::quickSave() {
    if (saveToFile(*g_, savePath("quicksave"))) setStatus("Game saved. F9 loads it.");
    else setStatus("Could not save the game!");
}

void GameScreen::recordHallOfFame() {
    const std::time_t now = std::time(nullptr);
    char date[32];
    std::strftime(date, sizeof(date), "%Y-%m-%d", std::localtime(&now));
    const char* diff[] = {"Easy", "Normal", "Hard"};
    for (const Player& p : g_->players) {
        if (!p.human) continue;
        HofEntry e;
        e.score = g_->computeScore(p.id);
        e.name = p.name;
        e.empire = p.empire;
        e.outcome = g_->winner == p.id ? "Victory" : (p.alive ? "Survived" : "Defeated");
        e.turn = std::min(g_->turn, g_->settings.turnLimit > 0 ? g_->settings.turnLimit : g_->turn);
        e.date = date;
        e.details = std::string(diff[static_cast<int>(g_->settings.difficulty)]) + ", " + std::to_string(g_->map.w) + "x" +
                    std::to_string(g_->map.h) + ", " + std::to_string(g_->players.size() - 1) + " rivals";
        const int rank = addToHallOfFame(e);
        if (p.id == viewer_) hofNote_ = rank > 0 ? "Entered the Hall of Fame at rank #" + std::to_string(rank) + "!" : "";
    }
}

void GameScreen::handleKeys() {
    for (K k : in_->keys) {
        switch (k) {
            case K::Enter: requestEndTurn(); break;
            case K::Space:
                if (Unit* u = selected(); u && canCommand()) {
                    g_->wait(u->id);
                    deselect();
                }
                break;
            case K::N:
            case K::Tab: selectNext(); break;
            case K::R:
            case K::T: dlg_ = Dlg::Research; break;
            case K::H:
            case K::F1: dlg_ = Dlg::Help; break;
            case K::C: {
                const Unit* u = selected();
                const City* c = g_->cityAt(u ? u->pos : inspect_);
                if (c && c->owner == viewer_ && humanTurn()) openCity(c->id);
                break;
            }
            case K::A:
                // A: aim with this unit alone (or stop aiming). G: aim with all of its kind in the city.
                if (selected()) setAiming(!(aiming_ && !volley_), false);
                break;
            case K::G:
                if (selected()) setAiming(!(aiming_ && volley_), true);
                break;
            case K::Escape:
                if (aiming_) setAiming(false);
                else if (sel_ >= 0) deselect();
                else dlg_ = Dlg::Menu;
                break;
            case K::F5: quickSave(); break;
            case K::F9: pending_ = Action::LoadQuick; break;
            case K::M:
                snd_.muted = !snd_.muted;
                setStatus(snd_.muted ? "Sound off." : "Sound on.");
                break;
            default: break;
        }
    }
}

// ---------------------------------------------------------------- map

void GameScreen::worldText(const std::string& s, sf::Vector2f pos, unsigned size, sf::Color c, bool center, float outline) {
    sf::Text& t = *mapText_;
    const unsigned k = static_cast<unsigned>(rtScale_);
    t.setString(sf::String::fromUtf8(s.begin(), s.end()));
    t.setCharacterSize(size * k);
    t.setFillColor(c);
    t.setOutlineColor(sf::Color(0, 0, 0, c.a));
    t.setOutlineThickness(outline * static_cast<float>(k));
    t.setScale({1.f / static_cast<float>(k), 1.f / static_cast<float>(k)});
    const sf::FloatRect b = t.getLocalBounds();
    float x = pos.x;
    if (center) x -= (b.position.x + b.size.x / 2.f) / static_cast<float>(k);
    t.setPosition({std::round(x), std::round(pos.y)});
    world_->draw(t);
}

void GameScreen::drawWorld() {
    Game& g = *g_;
    sf::RenderTexture& rt = *world_;
    const sf::Vector2f wsize{static_cast<float>(g.map.w) * kT, static_cast<float>(g.map.h) * kT};
    rt.setView(sf::View(sf::FloatRect({0.f, 0.f}, wsize)));
    rt.clear(kOcean);
    const sf::Vector2f ts{kT, kT};
    const bool command = canCommand();
    Unit* su = selected();

    // 1. terrain and cities
    sf::VertexArray va(sf::PrimitiveType::Triangles);
    for (int y = 0; y < g.map.h; ++y)
        for (int x = 0; x < g.map.w; ++x) addTerrainTile(va, art_, g.map, {x, y}, at({x, y}), time_);
    for (const City& c : g.cities) {
        auto ov = ownerOverride_.find(c.id);
        const int owner = ov != ownerOverride_.end() ? ov->second : c.owner;
        addQuad(va, at(c.pos), ts, art_.city(c.size, owner < 0 ? -1 : g.players[static_cast<size_t>(owner)].color));
        if (c.has[B_Bunker]) addQuad(va, at(c.pos), ts, art_.bunker());
        if (c.hq) addQuad(va, at(c.pos) + sf::Vector2f{1.f, 1.f}, {10.f, 10.f}, art_.icon(Icon::Star));
    }
    rt.draw(va, &art_.atlas);

    // 3. move range, targets, route
    auto frameTile = [&](sf::VertexArray& v, P p, sf::Color c, float th) {
        const sf::Vector2f a = at(p);
        addSolid(v, art_, {a, {kT, th}}, c);
        addSolid(v, art_, {{a.x, a.y + kT - th}, {kT, th}}, c);
        addSolid(v, art_, {a, {th, kT}}, c);
        addSolid(v, art_, {{a.x + kT - th, a.y}, {th, kT}}, c);
    };
    // A shell's flight: an arc from a to b, higher for longer shots.
    // Shells in a salvo fly on slightly different arcs, so you can see each one.
    auto shellLift = [](const Anim& a) { return a.batch ? 0.8f + 0.2f * static_cast<float>(a.seq % 3) : 1.f; };
    auto arcPoint = [](sf::Vector2f a, sf::Vector2f b, float s, float lift = 1.f) {
        const float h = (6.f + std::hypot(b.x - a.x, b.y - a.y) * 0.3f) * lift;
        return a + (b - a) * s - sf::Vector2f{0.f, h * 4.f * s * (1.f - s)};
    };
    auto crosshair = [&](sf::VertexArray& v, sf::Vector2f c, float r, sf::Color col) {
        for (int pass = 0; pass < 2; ++pass) {
            const float th = pass == 0 ? 3.5f : 1.6f;
            const sf::Color k = pass == 0 ? sf::Color(0, 0, 0, 170) : col;
            constexpr int kSeg = 20;
            for (int i = 0; i < kSeg; ++i) {
                const float a0 = 6.2831853f * static_cast<float>(i) / kSeg;
                const float a1 = 6.2831853f * static_cast<float>(i + 1) / kSeg;
                addLine(v, art_, c + sf::Vector2f{std::cos(a0), std::sin(a0)} * r, c + sf::Vector2f{std::cos(a1), std::sin(a1)} * r, th, k);
            }
            const float in = r * 0.45f, out = r + 4.f;
            addLine(v, art_, c + sf::Vector2f{-out, 0.f}, c + sf::Vector2f{-in, 0.f}, th, k);
            addLine(v, art_, c + sf::Vector2f{in, 0.f}, c + sf::Vector2f{out, 0.f}, th, k);
            addLine(v, art_, c + sf::Vector2f{0.f, -out}, c + sf::Vector2f{0.f, -in}, th, k);
            addLine(v, art_, c + sf::Vector2f{0.f, in}, c + sf::Vector2f{0.f, out}, th, k);
        }
        addSolid(v, art_, {c - sf::Vector2f{1.f, 1.f}, {2.f, 2.f}}, col);
    };
    sf::VertexArray ov(sf::PrimitiveType::Triangles);
    sf::VertexArray aimTop(sf::PrimitiveType::Triangles);  // crosshairs, drawn over the units
    std::vector<P> route;
    P spot = kNoPos;
    if (su && command && aiming_ && zone_.size() == static_cast<size_t>(g.map.w * g.map.h)) {
        // Attack mode: the area the unit can hit is shaded orange, enemies in it get a crosshair.
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 4.f);
        auto inZone = [&](P p) { return g.map.inBounds(p) && zone_[static_cast<size_t>(g.map.index(p))]; };
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            const P p = g.map.pos(i);
            if (p == su->pos) continue;
            if (!zone_[static_cast<size_t>(i)]) {
                addSolid(ov, art_, {at(p), ts}, sf::Color(0, 0, 20, 135));
                continue;
            }
            const sf::Vector2f a = at(p);
            addSolid(ov, art_, {a, ts}, sf::Color(255, 130, 40, static_cast<uint8_t>(55 + 25 * pulse)));
            const sf::Color edge(255, 190, 90, 255);
            for (int d = 0; d < 4; ++d) {
                if (inZone(p + kDirs4[d])) continue;
                if (d == 0) addSolid(ov, art_, {a, {kT, 2.f}}, edge);
                if (d == 1) addSolid(ov, art_, {{a.x + kT - 2.f, a.y}, {2.f, kT}}, edge);
                if (d == 2) addSolid(ov, art_, {{a.x, a.y + kT - 2.f}, {kT, 2.f}}, edge);
                if (d == 3) addSolid(ov, art_, {a, {2.f, kT}}, edge);
            }
        }
        frameTile(ov, su->pos, sf::Color(255, 226, 70), 2.f);
        const bool onTarget = hover_ != kNoPos && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end();
        for (P t : targets_) {
            addSolid(ov, art_, {at(t), ts}, sf::Color(240, 40, 30, 110));
            if (t != hover_) crosshair(aimTop, tileCenter(t), 10.f, sf::Color(255, 90, 70));
        }
        if (onTarget) {
            spot = g.attackSpot(*su, hover_, mm_);
            if (isRanged(su->type)) {
                // Where the shell will fly.
                // Where the shell will fly: a dashed arc whose dashes march towards the target.
                const sf::Vector2f a = tileCenter(su->pos), b = tileCenter(hover_);
                const float len = std::hypot(b.x - a.x, b.y - a.y);
                const int segs = std::max(12, static_cast<int>(len / 5.f));
                const float phase = std::fmod(time_ * 1.5f, 1.f);
                for (int pass = 0; pass < 2; ++pass)
                    for (int k = 0; k < segs; ++k) {
                        const float s0 = static_cast<float>(k) / static_cast<float>(segs);
                        const float s1 = static_cast<float>(k + 1) / static_cast<float>(segs);
                        if (std::fmod(s0 * static_cast<float>(segs) / 3.f - phase + 10.f, 1.f) > 0.6f) continue;
                        if (s0 < 0.08f || s1 > 0.94f) continue;
                        addLine(aimTop, art_, arcPoint(a, b, s0), arcPoint(a, b, s1), pass == 0 ? 5.f : 2.5f,
                                pass == 0 ? sf::Color(40, 30, 0, 200) : sf::Color(255, 226, 70));
                    }
            } else if (spot != kNoPos && spot != su->pos) {
                route = mm_.path(g.map, spot);
            }
            crosshair(aimTop, tileCenter(hover_), 14.f + 1.5f * std::sin(time_ * 8.f), sf::Color(255, 40, 30));
        } else if (hover_ != kNoPos) {
            crosshair(aimTop, tileCenter(hover_), 12.f, inZone(hover_) ? sf::Color(255, 230, 200) : sf::Color(150, 150, 150));
        }
        const sf::Color rc(255, 226, 70);
        for (size_t k = 0; k + 1 < route.size(); ++k)
            addLine(ov, art_, tileCenter(route[k]), tileCenter(route[k + 1]), 5.f, sf::Color(40, 30, 0, 200));
        for (size_t k = 0; k + 1 < route.size(); ++k) addLine(ov, art_, tileCenter(route[k]), tileCenter(route[k + 1]), 3.f, rc);
    } else if (su && command) {
        // Everything the unit cannot reach this turn is dimmed, so the blue area stands out.
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            const P p = g.map.pos(i);
            if (mm_.stop[static_cast<size_t>(i)] || p == su->pos) continue;
            if (std::find(targets_.begin(), targets_.end(), p) != targets_.end()) continue;
            addSolid(ov, art_, {at(p), ts}, sf::Color(0, 0, 20, 85));
        }
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 4.f);
        for (int i = 0; i < g.map.w * g.map.h; ++i) {
            if (!mm_.stop[static_cast<size_t>(i)]) continue;
            const P p = g.map.pos(i);
            const sf::Vector2f a = at(p);
            addSolid(ov, art_, {a, ts}, sf::Color(60, 150, 255, static_cast<uint8_t>(110 + 30 * pulse)));
            const sf::Color edge(210, 240, 255, 255);
            for (int d = 0; d < 4; ++d) {
                const P q = p + kDirs4[d];
                if (mm_.canStop(g.map, q) || q == su->pos) continue;
                if (d == 0) addSolid(ov, art_, {a, {kT, 2.f}}, edge);
                if (d == 1) addSolid(ov, art_, {{a.x + kT - 2.f, a.y}, {2.f, kT}}, edge);
                if (d == 2) addSolid(ov, art_, {{a.x, a.y + kT - 2.f}, {kT, 2.f}}, edge);
                if (d == 3) addSolid(ov, art_, {a, {2.f, kT}}, edge);
            }
        }
        for (P t : targets_) {
            addSolid(ov, art_, {at(t), ts}, sf::Color(240, 40, 30, 130));
            frameTile(ov, t, sf::Color(255, 90, 70, 255), 2.f);
            addQuad(ov, at(t) + sf::Vector2f{8.f, 8.f}, {16.f, 16.f}, art_.icon(Icon::Attack), sf::Color(255, 255, 255, 220));
        }
        if (hover_ != kNoPos) {
            if (mm_.canStop(g.map, hover_)) {
                route = mm_.path(g.map, hover_);
            } else if (std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                spot = g.attackSpot(*su, hover_, mm_);
                if (spot != kNoPos && spot != su->pos) route = mm_.path(g.map, spot);
            }
        }
        // Route: a thick yellow line from the unit to the destination.
        const sf::Color rc(255, 226, 70);
        for (size_t k = 0; k + 1 < route.size(); ++k) {
            const sf::Vector2f a = tileCenter(route[k]);
            const sf::Vector2f b = tileCenter(route[k + 1]);
            const sf::Vector2f lo{std::min(a.x, b.x), std::min(a.y, b.y)};
            const sf::Vector2f hi{std::max(a.x, b.x), std::max(a.y, b.y)};
            addSolid(ov, art_, {{lo.x - 3.f, lo.y - 3.f}, {hi.x - lo.x + 6.f, hi.y - lo.y + 6.f}}, sf::Color(40, 30, 0, 200));
        }
        for (size_t k = 0; k + 1 < route.size(); ++k) {
            const sf::Vector2f a = tileCenter(route[k]);
            const sf::Vector2f b = tileCenter(route[k + 1]);
            const sf::Vector2f lo{std::min(a.x, b.x), std::min(a.y, b.y)};
            const sf::Vector2f hi{std::max(a.x, b.x), std::max(a.y, b.y)};
            addSolid(ov, art_, {{lo.x - 2.f, lo.y - 2.f}, {hi.x - lo.x + 4.f, hi.y - lo.y + 4.f}}, rc);
        }
        if (!route.empty()) {
            const sf::Vector2f e = tileCenter(route.back());
            addSolid(ov, art_, {{e.x - 6.f, e.y - 6.f}, {12.f, 12.f}}, sf::Color(40, 30, 0, 220));
            addSolid(ov, art_, {{e.x - 5.f, e.y - 5.f}, {10.f, 10.f}}, rc);
        }
    }
    if (hover_ != kNoPos && dlg_ == Dlg::None && !aiming_) frameTile(ov, hover_, sf::Color(255, 255, 255, 190), 1.f);
    if (pingTime_ > 0.f && ping_ != kNoPos && std::fmod(pingTime_, 0.4f) < 0.25f) frameTile(ov, ping_, sf::Color(255, 240, 80), 2.f);
    rt.draw(ov, &art_.atlas);

    // What is playing now: one anim, or a whole salvo of shells.
    const std::vector<const Anim*> live = liveAnims();
    sf::VertexArray under(sf::PrimitiveType::Triangles);
    sf::VertexArray over(sf::PrimitiveType::Triangles);
    // Show who is acting: a frame in the actor's colour, a trail for moves, a line from attacker to target.
    for (const Anim* front : live) {
        if (front->player < 0) continue;
        const sf::Color team = kPlayerColors[g.players[static_cast<size_t>(front->player)].color];
        const float blink = 0.6f + 0.4f * std::sin(time_ * 14.f);
        const sf::Color tc(team.r, team.g, team.b, static_cast<uint8_t>(255 * blink));
        if (front->kind == Ev::Move && front->path.size() >= 2) {
            const float steps = static_cast<float>(front->path.size() - 1);
            const float f = std::clamp(front->t / front->dur, 0.f, 1.f) * steps;
            sf::Vector2f last = tileCenter(front->path[0]);
            for (size_t i = 0; i + 1 < front->path.size(); ++i) {
                const float seg = std::clamp(f - static_cast<float>(i), 0.f, 1.f);
                if (seg <= 0.f) break;
                const sf::Vector2f a = tileCenter(front->path[i]);
                const sf::Vector2f b = a + (tileCenter(front->path[i + 1]) - a) * seg;
                addLine(under, art_, a, b, 5.f, sf::Color(0, 0, 0, 160));
                addLine(under, art_, a, b, 3.f, sf::Color(team.r, team.g, team.b, 220));
                last = b;
            }
            addSolid(under, art_, {tileCenter(front->path[0]) - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(team.r, team.g, team.b, 200));
            (void)last;
            frameTile(over, front->path.back(), tc, 2.f);
        } else if (front->kind == Ev::Attack) {
            const sf::Vector2f a = tileCenter(front->from);
            const sf::Vector2f b = tileCenter(front->to);
            if (front->ranged) {
                const float lift = shellLift(*front);
                constexpr int kSeg = 16;
                for (int k = 0; k < kSeg; ++k) {
                    if (k % 2) continue;
                    const sf::Vector2f p0 = arcPoint(a, b, static_cast<float>(k) / kSeg, lift);
                    const sf::Vector2f p1 = arcPoint(a, b, static_cast<float>(k + 1) / kSeg, lift);
                    addLine(under, art_, p0, p1, 4.f, sf::Color(0, 0, 0, 150));
                    addLine(under, art_, p0, p1, 2.f, sf::Color(255, 140, 60, 230));
                }
            } else {
                addLine(under, art_, a, b, 5.f, sf::Color(0, 0, 0, 170));
                addLine(under, art_, a, b, 3.f, sf::Color(255, 70, 50, 240));
            }
            frameTile(over, front->from, tc, 2.f);
            frameTile(over, front->to, sf::Color(255, 60, 40, static_cast<uint8_t>(255 * blink)), 2.f);
        } else if (front->kind == Ev::Claim || front->kind == Ev::Recruit) {
            frameTile(over, front->to, tc, 2.f);
        }
    }
    rt.draw(under, &art_.atlas);

    // 4. units
    sf::VertexArray uv(sf::PrimitiveType::Triangles);
    struct HpTag {
        sf::Vector2f pos;
        int hp;
    };
    std::vector<HpTag> tags;
    sf::Vector2f selPos{-1000.f, -1000.f};
    auto drawUnit = [&](const Unit& u) {
        sf::Vector2f pos = at(u.pos);
        for (const Anim& a : anims_) {
            if (a.kind != Ev::Move || a.unit != u.id) continue;
            if (a.started) {
                const float steps = static_cast<float>(a.path.size() - 1);
                const float f = std::clamp(a.t / a.dur, 0.f, 1.f) * steps;
                const size_t i = std::min(static_cast<size_t>(f), a.path.size() - 2);
                const float fr = f - static_cast<float>(i);
                pos = at(a.path[i]) + (at(a.path[i + 1]) - at(a.path[i])) * fr;
            } else {
                pos = at(a.path.front());
            }
            break;
        }
        for (const Anim* front : live) {
            if (front->kind != Ev::Attack) continue;
            if (front->unit == u.id) {
                const sf::Vector2f dir = at(front->to) - at(front->from);
                const float len = std::max(1.f, std::hypot(dir.x, dir.y));
                if (front->ranged) {
                    pos -= dir / len * (3.f * std::max(0.f, 1.f - front->t / 0.12f));  // recoil
                } else {
                    const float h = front->hitAt;
                    const float f = front->t < h ? front->t / h : std::max(0.f, 1.f - (front->t - h) / 0.12f);
                    pos += dir / len * (7.f * f);
                }
            } else if (front->other == u.id && front->t > front->hitAt && front->t < front->hitAt + 0.16f) {
                pos.x += std::sin(front->t * 90.f) * 2.f;
            }
        }
        const bool isSel = su && u.id == su->id;
        if (isSel) {
            pos.y -= std::abs(std::sin(time_ * 6.f)) * 2.f;
            selPos = pos;
        }
        auto fl = faceLeft_.find(u.id);
        const bool left = fl != faceLeft_.end() ? fl->second : u.pos.x > g.map.w / 2;
        sf::Color tint = sf::Color::White;
        if (u.owner == g.current && humanTurn() && u.done) tint = sf::Color(120, 120, 120);
        const sf::Color team = kPlayerColors[g.players[static_cast<size_t>(u.owner)].color];
        const auto mul = [](sf::Color a, sf::Color b) {
            return sf::Color(static_cast<uint8_t>(a.r * b.r / 255), static_cast<uint8_t>(a.g * b.g / 255), static_cast<uint8_t>(a.b * b.b / 255), a.a);
        };
        addSolid(uv, art_, {pos + sf::Vector2f{3.f, 26.f}, {26.f, 6.f}}, sf::Color(0, 0, 0, 200));
        addSolid(uv, art_, {pos + sf::Vector2f{4.f, 27.f}, {24.f, 4.f}}, mul(team, tint));
        const sf::IntRect src = art_.unit(u.type, g.players[static_cast<size_t>(u.owner)].color);
        if (left) addQuad(uv, pos + sf::Vector2f{kT, 0.f}, {-kT, kT}, src, tint);
        else addQuad(uv, pos, ts, src, tint);
        auto ho = hpOverride_.find(u.id);
        const int hp = ho != hpOverride_.end() ? ho->second : u.hp;
        if (hp < kMaxHp) tags.push_back({pos, hp});
    };
    // Units sharing a tile (a city garrison) are drawn as one piece with a count badge.
    struct CountTag {
        sf::Vector2f pos;
        int n;
    };
    std::vector<CountTag> counts;
    std::map<int, std::vector<const Unit*>> stacks;
    std::vector<const Unit*> moving;
    for (const Unit& u : g.units) {
        bool hidden = false;
        for (const Ghost& gh : ghosts_)
            if (gh.u.id == u.id) hidden = true;
        if (hidden) continue;
        P tile = u.pos;
        bool walking = false;
        for (const Anim& a : anims_) {
            if (a.kind != Ev::Move || a.unit != u.id) continue;
            if (a.started) walking = true;
            else tile = a.path.front();
            break;
        }
        if (walking) moving.push_back(&u);
        else stacks[g.map.index(tile)].push_back(&u);
    }
    for (const auto& [idx, list] : stacks) {
        auto rank = [&](const Unit* u) {
            if (su && u->id == su->id) return 1 << 30;
            for (const Anim* a : live)
                if (a->kind == Ev::Attack && (a->unit == u->id || a->other == u->id)) return 1 << 29;
            return unitInfo(u->type).defense * u->hp;
        };
        const Unit* top = list.front();
        for (const Unit* u : list)
            if (rank(u) > rank(top)) top = u;
        drawUnit(*top);
        if (list.size() > 1) counts.push_back({at(g.map.pos(idx)), static_cast<int>(list.size())});
    }
    for (const Unit* u : moving) drawUnit(*u);
    for (const Ghost& gh : ghosts_)
        if (curSeq_ < gh.seq) drawUnit(gh.u);
    if (selPos.x > -999.f) {
        const float pulse = 0.5f + 0.5f * std::sin(time_ * 7.f);
        const sf::Color yc(255, 230, 60, static_cast<uint8_t>(150 + 105 * pulse));
        const float L = 8.f;
        for (int cx = 0; cx < 2; ++cx)
            for (int cy = 0; cy < 2; ++cy) {
                const float x = selPos.x + (cx ? kT - L : 0.f) + (cx ? 1.f : -1.f);
                const float y = selPos.y + (cy ? kT - 2.f : 0.f) + (cy ? 1.f : -1.f);
                addSolid(uv, art_, {{x, y}, {L, 2.f}}, yc);
                addSolid(uv, art_, {{selPos.x + (cx ? kT - 2.f : 0.f) + (cx ? 1.f : -1.f), selPos.y + (cy ? kT - L : 0.f) + (cy ? 1.f : -1.f)}, {2.f, L}}, yc);
            }
    }
    for (const HpTag& t : tags) addSolid(uv, art_, {{t.pos.x + kT - 11.f, t.pos.y + kT - 12.f}, {11.f, 11.f}}, sf::Color(0, 0, 0, 210));
    for (const CountTag& c : counts) {
        addSolid(uv, art_, {{c.pos.x + kT - 15.f, c.pos.y}, {15.f, 12.f}}, sf::Color(255, 240, 160, 240));
        addSolid(uv, art_, {{c.pos.x + kT - 14.f, c.pos.y + 1.f}, {13.f, 10.f}}, sf::Color(20, 20, 20, 240));
    }
    rt.draw(uv, &art_.atlas);
    uv.clear();

    for (const Anim* front : live) {
        if (front->kind != Ev::Attack || !front->ranged) continue;
        const sf::Vector2f a = tileCenter(front->from);
        const sf::Vector2f b = tileCenter(front->to);
        const float lift = shellLift(*front);
        const float launch = 0.04f;
        if (front->t < 0.1f) {
            const sf::Vector2f m = arcPoint(a, b, 0.06f, lift);
            addSolid(over, art_, {m - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(255, 210, 90, 230));
            addSolid(over, art_, {m - sf::Vector2f{2.f, 2.f}, {4.f, 4.f}}, sf::Color(255, 255, 230));
        }
        if (front->t >= launch && front->t < front->hitAt) {
            const float s = (front->t - launch) / (front->hitAt - launch);
            for (int k = 4; k >= 1; --k) {
                const sf::Vector2f q = arcPoint(a, b, std::max(0.f, s - 0.03f * static_cast<float>(k)), lift);
                const float r = 1.5f + static_cast<float>(k) * 1.f;
                addSolid(over, art_, {q - sf::Vector2f{r, r}, {2.f * r, 2.f * r}}, sf::Color(210, 210, 210, static_cast<uint8_t>(160 - 40 * k)));
            }
            const sf::Vector2f q = arcPoint(a, b, s, lift);
            addSolid(over, art_, {q - sf::Vector2f{6.f, 6.f}, {12.f, 12.f}}, sf::Color(255, 160, 40, 90));
            addSolid(over, art_, {q - sf::Vector2f{4.f, 4.f}, {8.f, 8.f}}, sf::Color(30, 30, 30));
            addSolid(over, art_, {q - sf::Vector2f{2.f, 2.f}, {4.f, 4.f}}, sf::Color(255, 220, 110));
        }
    }
    rt.draw(over, &art_.atlas);
    rt.draw(aimTop, &art_.atlas);
    for (const Boom& b : booms_) {
        const float life = 0.5f;
        const int frame = std::clamp(static_cast<int>(b.t / life * 4.f), 0, 3);
        const float s = b.big ? 46.f : 26.f;
        addQuad(uv, {b.pos.x - s / 2.f, b.pos.y - s / 2.f}, {s, s}, art_.explosion(frame));
    }
    rt.draw(uv, &art_.atlas);

    // 5. text over units: city names, HP, floating numbers
    for (const City& c : g.cities) {
        auto ov = ownerOverride_.find(c.id);
        const int owner = ov != ownerOverride_.end() ? ov->second : c.owner;
        const sf::Color col = owner < 0 ? sf::Color(235, 235, 235) : kPlayerColors[g.players[static_cast<size_t>(owner)].color];
        worldText(c.name, at(c.pos) + sf::Vector2f{kT / 2.f, kT - 3.f}, 9, col, true, 1.6f);
    }
    for (const HpTag& t : tags)
        worldText(std::to_string(t.hp), t.pos + sf::Vector2f{kT - 5.5f, kT - 13.f}, 9, sf::Color::White, true);
    for (const CountTag& c : counts)
        worldText("x" + std::to_string(c.n), c.pos + sf::Vector2f{kT - 7.5f, -1.f}, 9, sf::Color(255, 240, 160), true);
    if (su && command && aiming_ && volley_) {
        // The whole squad is aiming: say so over its tile.
        const float bob = std::sin(time_ * 5.f) * 1.5f;
        worldText("ALL " + std::to_string(squad_.size()), at(su->pos) + sf::Vector2f{kT / 2.f, -9.f + bob}, 10, sf::Color(255, 190, 70), true, 2.f);
    }
    for (const Floater& f : floaters_) {
        const float k = std::clamp(f.t / 1.3f, 0.f, 1.f);
        sf::Color c = f.color;
        c.a = static_cast<uint8_t>(255.f * (k < 0.7f ? 1.f : (1.f - k) / 0.3f));
        worldText(f.text, f.pos - sf::Vector2f{0.f, 22.f * k + 8.f}, 12, c, true, 2.f);
    }
    rt.display();
}

void GameScreen::drawMap() {
    Game& g = *g_;
    ui_.rect(rMap_, sf::Color(24, 52, 104));
    hover_ = (ui_.enabled && ui_.hover(rMap_)) ? tileAtMouse() : kNoPos;
    if (!world_) return;
    drawWorld();
    // The map is drawn in screen pixels, not UI units, so it stays sharp.
    t_->setView(sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(t_->getSize()))));
    sf::Texture& tex = const_cast<sf::Texture&>(world_->getTexture());
    const float s = mapScale_ / static_cast<float>(rtScale_);
    tex.setSmooth(std::abs(s - 1.f) > 0.001f);
    sf::Sprite sp(tex);
    sp.setPosition(mapOrigin_);
    sp.setScale({s, s});
    t_->draw(sp);
    t_->setView(ui_.view());

    // What would a click do? Shown in the status bar, and as a tooltip for attacks.
    hint_.clear();
    Unit* su = selected();
    if (!humanTurn() && !g.over) {
        hint_ = caption_.empty() ? "The " + g.players[static_cast<size_t>(g.current)].empire + " is moving." : caption_;
        hint_ += "   (Hold Space to speed up.)";
    } else if (g.over) {
        hint_ = "The game is over.";
    } else if (su && canCommand()) {
        const UnitInfo& ui = unitInfo(su->type);
        hint_ = std::string(ui.name) + " selected: click a blue tile to move, or a red enemy to attack (A: aim). Right-click cancels.";
        if (su->moved) hint_ = std::string(ui.name) + " has moved: click a red enemy to attack, or press Space to finish.";
        const int n = static_cast<int>(squad_.size());
        if (aiming_) hint_ = std::string(ui.name) + " is aiming: click an enemy with a crosshair. Esc or right-click: back to moving.";
        if (aiming_ && volley_)
            hint_ = "All " + std::to_string(n) + " " + plural(su->type, n) +
                    " are aiming together: click an enemy with a crosshair. A: one at a time. Esc: back to moving.";
        else if (n >= 2 && !aiming_)
            hint_ += " G: all " + std::to_string(n) + " here attack together.";
        if (hover_ != kNoPos) {
            const P spot = g.attackSpot(*su, hover_, mm_);
            const Unit* tu = spot != kNoPos ? g.defenderAt(*su, spot, hover_) : nullptr;
            if (tu && aiming_ && volley_ && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                // Work the whole volley out on a copy of the board.
                const VolleyResult r = g.previewVolley(su->id, hover_);
                const Player& ep = g.players[static_cast<size_t>(tu->owner)];
                const int there = r.left + r.destroyed;
                const bool gun = ui.maxRange > 1;
                std::string tip = "All " + std::to_string(n) + " " + plural(su->type, n) + (gun ? " fire at " : " attack ") +
                                  (there > 1 ? "the " + std::to_string(there) + " " + ep.adjective() + " units here" : "the " + ep.adjective() + " " + unitInfo(tu->type).name) +
                                  ":\n";
                if (r.left == 0)
                    tip += (there > 1 ? "all destroyed" : "destroyed") + std::string(" by ") + std::to_string(r.shots) + (gun ? " shots" : " attacks") +
                           (r.shots < r.squad ? ", " + std::to_string(r.squad - r.shots) + " stay ready." : ".");
                else
                    tip += std::to_string(r.shots) + (gun ? " shots: " : " attacks: ") +
                           (r.destroyed > 0 ? std::to_string(r.destroyed) + " destroyed, " + std::to_string(r.left) + " left." : "it is left with " + std::to_string(r.hpLeft) + " HP.");
                if (r.lost > 0) tip += "\nCounter-attacks destroy " + std::to_string(r.lost) + " of yours.";
                else if (r.taken > 0) tip += "\nCounter-attacks cost you " + std::to_string(r.taken) + " HP in all.";
                else if (gun) tip += "\nGuns cannot be hit back.";
                ui_.tooltip(tip);
                hint_ = "Click to attack together. " + tip;
                std::replace(hint_.begin(), hint_.end(), '\n', ' ');
            } else if (tu && std::find(targets_.begin(), targets_.end(), hover_) != targets_.end()) {
                const AttackPreview pv = g.preview(*su, spot, *tu);
                const Player& ep = g.players[static_cast<size_t>(tu->owner)];
                std::string tip = "Attack the " + ep.adjective() + " " + unitInfo(tu->type).name + ":\n";
                tip += pv.kills ? "it is destroyed (" + std::to_string(pv.dmg) + " damage)." : "it loses " + std::to_string(pv.dmg) + " HP.";
                if (pv.counter > 0) tip += "\nIt strikes back: you lose " + std::to_string(pv.counter) + " HP" + (pv.dies ? " and are destroyed!" : ".");
                else if (!pv.kills) tip += "\nIt cannot strike back.";
                ui_.tooltip(tip);
                hint_ = (ui.maxRange > 1 ? "Click to fire. " : "Click to attack. ") + tip;
                std::replace(hint_.begin(), hint_.end(), '\n', ' ');
            } else if (aiming_) {
                const bool inZone = !zone_.empty() && zone_[static_cast<size_t>(g.map.index(hover_))];
                if (hover_ == su->pos) hint_ = "Click to stop aiming and go back to moving.";
                else if (inZone) hint_ = "In range, but there is no enemy here to hit.";
                else hint_ = "Out of range. The " + std::string(ui.name) + " can only hit inside the shaded area.";
            } else if (mm_.canStop(g.map, hover_)) {
                const City* c = g.cityAt(hover_);
                if (c && c->owner != viewer_)
                    hint_ = "Click to move here and " + std::string(c->owner < 0 ? "claim " : "capture ") + c->name + " (+" +
                            std::to_string(g.cityIncome(*c)) + " credits a turn).";
                else if (c)
                    hint_ = "Click to move into " + c->name + " (" + std::to_string(g.countAt(hover_)) + " units inside). Defence +" +
                            std::to_string(g.defensePct(hover_)) + "%.";
                else
                    hint_ = "Click to move here. Defence on this tile: +" + std::to_string(g.defensePct(hover_)) + "%.";
            } else if (const City* c = g.cityAt(hover_)) {
                if (hover_ == su->pos || c->owner == viewer_)
                    hint_ = "Click to open " + c->name + ".";
                else
                    hint_ = "Out of reach this turn. Click to look at " + c->name + ".";
            } else if (hover_ == su->pos) {
                hint_ = "Click again to cancel the selection.";
            } else {
                hint_ = "Out of range this turn. Blue tiles are reachable.";
            }
        }
    } else if (canCommand()) {
        hint_ = "Click one of your units to select it (bright ones can still act). Click your city to recruit and build.";
        if (hover_ != kNoPos) {
            if (const City* c = g.cityAt(hover_); c && c->owner == viewer_) {
                const int n = g.countAt(hover_);
                hint_ = "Click to open " + c->name + ": build, recruit" +
                        (n > 0 ? ", and give orders to the " + std::to_string(n) + (n == 1 ? " unit" : " units") + " inside." : ".");
            } else if (c) {
                hint_ = "Click to look at " + c->name + (c->owner < 0 ? " (neutral: walk a unit in to claim it)." : ".");
            } else if (const Unit* tu = g.unitAt(hover_); tu && tu->owner == viewer_) {
                hint_ = g.canAct(*tu) ? "Click to select this unit." : "This unit has finished for this turn.";
            }
        }
    }

    if (ui_.enabled && hover_ != kNoPos) {
        if (ui_.clicked(rMap_, 0)) clickTile(hover_);
        if (ui_.clicked(rMap_, 1)) {
            if (aiming_) setAiming(false);
            else {
                deselect();
                inspect_ = hover_;
            }
        }
    }
}

// ---------------------------------------------------------------- panels

void GameScreen::drawTopBar() {
    Game& g = *g_;
    const Player& pl = me();
    ui_.bevel(rTop_, true);
    float x = 3.f;
    auto btn = [&](const std::string& label, float w) {
        const bool r = ui_.button({{x, 3.f}, {w, 16.f}}, label);
        x += w + 2.f;
        return r;
    };
    if (btn("Menu", 44.f)) dlg_ = Dlg::Menu;
    if (btn("Research", 62.f)) dlg_ = Dlg::Research;
    if (btn("Help", 40.f)) dlg_ = Dlg::Help;
    x += 8.f;
    const int shownTurn = g.settings.turnLimit > 0 ? std::min(g.turn, g.settings.turnLimit) : g.turn;
    x += ui_.text("Turn " + std::to_string(shownTurn) + (g.settings.turnLimit > 0 ? " / " + std::to_string(g.settings.turnLimit) : ""), x, 3.f,
                  12, pal::Text, Align::Left, true) +
         14.f;
    ui_.sprite(art_.atlas, art_.icon(Icon::Money), {x, 3.f});
    x += 18.f;
    const float mx = x;
    x += ui_.text(std::to_string(pl.money), x, 3.f, 12, pal::Text, Align::Left, true) + 4.f;
    x += ui_.text("(" + plus(g.income(viewer_)) + " a turn)", x, 3.f, 11, pal::Grey) + 14.f;
    if (ui_.hover({{mx - 18.f, 2.f}, {x - mx + 18.f, 18.f}})) ui_.tooltip("Credits. Every city you own pays tax at the start of your turn.");
    ui_.sprite(art_.atlas, art_.icon(Icon::Research), {x, 3.f});
    x += 18.f;
    const int rpt = g.researchPerTurn(viewer_);
    std::string research;
    sf::Color rc = pal::Text;
    if (pl.breakthroughs > 0 && pl.research >= 0) {
        research = "New University: pick a unit to unlock now!";
        rc = sf::Color(0, 0, 170);
    } else if (pl.research >= 0 && rpt > 0)
        research = std::string(unitInfo(pl.research).name) + " " + std::to_string(pl.rp) + "/" + std::to_string(unitInfo(pl.research).researchCost) +
                   " (+" + std::to_string(rpt) + ", ready " + (researchEta(pl.research) == "next turn" ? "next turn" : "in " + researchEta(pl.research)) + ")";
    else if (pl.research < 0)
        research = "All units known";
    else {
        research = "No University: build one to research new units";
        rc = pal::Bad;
    }
    const float rw = ui_.text(research, x, 3.f, 12, rc);
    if (ui_.hover({{x - 18.f, 2.f}, {rw + 18.f, 18.f}}))
        ui_.tooltip("Research unlocks new unit types. Universities produce research points. Click to choose what to research.");
    if (ui_.clicked({{x - 18.f, 2.f}, {rw + 18.f, 18.f}})) dlg_ = Dlg::Research;
    x += rw;

    const Player& cur = g.players[static_cast<size_t>(g.current)];
    const bool aiMoving = !g.over && !cur.human;
    const std::string who = aiMoving ? cur.empire + " is moving..." : pl.empire;
    const float ew = ui_.textWidth(who, 12, true);
    const float ex = W_ - ew - 8.f;
    if (ex > x + 20.f) {
        const sf::Color col = kPlayerColors[(aiMoving ? cur : pl).color];
        ui_.rect({{ex - 15.f, 5.f}, {11.f, 11.f}}, pal::Dark);
        ui_.rect({{ex - 14.f, 6.f}, {9.f, 9.f}}, col);
        ui_.text(who, ex, 3.f, 12, aiMoving ? pal::Bad : pal::Text, Align::Left, true);
    }
}

void GameScreen::drawSide() {
    Game& g = *g_;
    ui_.bevel(rSide_, true);
    const float x = rSide_.position.x + 5.f;
    const float w = kSideW - 10.f;
    float y = rSide_.position.y + 4.f;

    // --- selected unit
    Unit* su = selected();
    const int squadN = su ? static_cast<int>(g.squad(*su).size()) : 0;  // ready units of its kind sharing its city
    const sf::FloatRect ub{{x, y}, {w, squadN >= 2 ? 156.f : 134.f}};
    ui_.groupBox(ub, "Selected unit");
    if (su) {
        const UnitInfo& info = unitInfo(su->type);
        ui_.sunken({{x + 6.f, y + 16.f}, {38.f, 38.f}}, sf::Color(86, 140, 52));
        ui_.sprite(art_.atlas, art_.unit(su->type, me().color), {x + 9.f, y + 19.f});
        ui_.text(info.name, x + 50.f, y + 13.f, 12, pal::Text, Align::Left, true);
        ui_.text("HP " + std::to_string(su->hp) + "/10", x + 50.f, y + 28.f, 11);
        ui_.progress({{x + 100.f, y + 31.f}, {w - 106.f, 8.f}}, static_cast<float>(su->hp) / kMaxHp,
                     su->hp > 6 ? sf::Color(40, 180, 40) : (su->hp > 3 ? sf::Color(220, 180, 20) : sf::Color(210, 40, 30)));
        ui_.text("Attack " + std::to_string(info.attack) + "   Defence " + std::to_string(info.defense), x + 50.f, y + 42.f, 11);
        std::string mv = "Move " + std::to_string(info.moves) + " (" + moveClassName(info.mc) + ")";
        if (info.maxRange > 1) mv += "  Range " + std::to_string(info.minRange) + "-" + std::to_string(info.maxRange);
        ui_.text(mv, x + 8.f, y + 58.f, 11);
        const bool gun = info.maxRange > 1;
        std::string st = !su->moved ? (gun ? "Ready: move or fire, not both." : "Ready: can move and attack.")
                                    : (g.canAct(*su) ? "Moved: can still attack." : "Finished for this turn.");
        ui_.text(st, x + 8.f, y + 72.f, 11, su->moved ? pal::Grey : pal::Good);
        const float bw = (w - 16.f) / 2.f;
        const bool ok = canCommand();
        const float by = y + 90.f;
        if (ui_.button({{x + 6.f, by}, {bw, 19.f}}, "Move", ok, !aiming_) && aiming_) setAiming(false);
        const bool canAim = ok && g.canAct(*su) && !(gun && su->moved);
        const sf::FloatRect ab{{x + 10.f + bw, by}, {bw, 19.f}};
        if (ui_.button(ab, "Attack (A)", canAim, aiming_ && !volley_)) setAiming(!(aiming_ && !volley_), false);
        if (ui_.hover(ab))
            ui_.tooltip(gun && su->moved ? "Guns cannot fire after moving."
                                         : "Aim: shows how far this unit can hit, and marks the enemies in reach with a crosshair.");
        if (squadN >= 2) {
            // Several of this kind in the city: one order for all of them.
            const sf::FloatRect vb{{x + 6.f, by + 22.f}, {w - 12.f, 19.f}};
            const std::string label = "All " + std::to_string(squadN) + (gun ? " fire together (G)" : " attack together (G)");
            if (ui_.button(vb, label, canAim, aiming_ && volley_)) setAiming(!(aiming_ && volley_), true);
            if (ui_.hover(vb))
                ui_.tooltip("Attack together: all " + std::to_string(squadN) + " ready " + plural(su->type, squadN) +
                            " in this city aim as one.\nClick an enemy: they " + (gun ? "fire" : "attack") +
                            " one after another until it is destroyed,\nand the rest stay ready for the next target." +
                            (gun ? "" : "\nUnits not next to the enemy step out of the city to attack."));
        }
        if (ui_.button({{x + 6.f, y + ub.size.y - 22.f}, {bw, 17.f}}, "Done (Space)", ok)) {
            g.wait(su->id);
            deselect();
        }
        if (ui_.button({{x + 10.f + bw, y + ub.size.y - 22.f}, {bw, 17.f}}, "Next (N)", ok)) selectNext();
    } else {
        float ty = y + 15.f;
        const int ready = g.readyUnits(viewer_);
        std::string msg = humanTurn() ? (ready > 0 ? "Click one of your units on the map. Units in a city: click the city, then the unit. " +
                                                         std::to_string(ready) + (ready == 1 ? " unit" : " units") + " can still act."
                                                   : "All your units have acted. End the turn when you are ready.")
                                      : "Please wait while the other empires move.";
        for (const auto& line : ui_.wrap(msg, w - 14.f, 11)) {
            ui_.text(line, x + 7.f, ty, 11, pal::Grey);
            ty += 13.f;
        }
        if (ui_.button({{x + 6.f, y + ub.size.y - 22.f}, {w - 12.f, 17.f}}, "Select next unit (N)", canCommand() && ready > 0)) selectNext();
    }
    y += ub.size.y + 3.f;

    // --- tile under the mouse (or last clicked)
    const sf::FloatRect tb{{x, y}, {w, 134.f}};
    ui_.groupBox(tb, "Tile");
    const P tp = hover_ != kNoPos ? hover_ : inspect_;
    if (tp != kNoPos && g.map.inBounds(tp)) {
        float ly = y + 13.f;
        const Tile& tile = g.map.at(tp);
        const City* c = g.cityAt(tp);
        const Unit* tu = g.unitAt(tp);
        if (c) {
            const std::string owner = c->owner < 0 ? "Neutral" : g.players[static_cast<size_t>(c->owner)].empire;
            ui_.text(c->name, x + 7.f, ly, 12, pal::Text, Align::Left, true);
            ui_.text(std::string(citySizeName(c->size)), x + w - 7.f, ly, 11, pal::Grey, Align::Right);
            ly += 15.f;
            ui_.text(owner, x + 7.f, ly, 11, c->owner < 0 ? pal::Grey : pal::Text);
            ui_.text("Tax +" + std::to_string(g.cityIncome(*c)), x + w - 7.f, ly, 11, pal::Text, Align::Right);
            ly += 14.f;
            if (c->owner < 0) {
                ui_.text("Walk a unit in to claim it.", x + 7.f, ly, 11, pal::Good);
                ly += 14.f;
            } else {
                float ix = x + 7.f;
                for (int b = 0; b < B_Count; ++b)
                    if (c->has[static_cast<size_t>(b)]) {
                        ui_.sprite(art_.atlas, art_.buildingIcon(b), {ix, ly});
                        ix += 18.f;
                    }
                if (ix == x + 7.f) ui_.text("No buildings yet.", ix, ly, 11, pal::Grey);
                ly += 18.f;
            }
            ui_.text("Defence +" + std::to_string(g.defensePct(tp)) + "% for units inside", x + 7.f, ly, 11);
            ly += 14.f;
        } else {
            std::string name = terrainInfo(tile.terrain).name;
            if (tile.road) name += " with a road";
            ui_.text(name, x + 7.f, ly, 12, pal::Text, Align::Left, true);
            ly += 15.f;
            if (tile.terrain == Terrain::Water) {
                ui_.text("No unit can enter water.", x + 7.f, ly, 11, pal::Grey);
                ly += 14.f;
            } else {
                ui_.text("Defence +" + std::to_string(g.defensePct(tp)) + "%", x + 7.f, ly, 11);
                ly += 14.f;
                auto cost = [&](MoveClass mc) {
                    const int v = g.map.moveCost(tp, mc);
                    return v >= kImpassable ? std::string("no") : std::to_string(v);
                };
                ui_.text("Move cost: foot " + cost(MC_Foot) + ", wheels " + cost(MC_Wheels) + ", tracks " + cost(MC_Tracks), x + 7.f, ly, 10,
                         pal::Grey);
                ly += 14.f;
            }
        }
        const std::vector<int> here = g.unitsAt(tp);
        if (here.size() == 1) {
            const Player& op = g.players[static_cast<size_t>(tu->owner)];
            ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
            ui_.text(op.adjective() + " " + unitInfo(tu->type).name + ", HP " + std::to_string(tu->hp), x + 19.f, ly, 11);
        } else if (here.size() > 1) {
            // A garrison: one small icon per unit; click one of yours to select it.
            const Player& op = g.players[static_cast<size_t>(tu->owner)];
            ui_.rect({{x + 7.f, ly + 3.f}, {8.f, 8.f}}, kPlayerColors[op.color]);
            ui_.text(std::to_string(here.size()) + " " + op.adjective() + " units", x + 19.f, ly, 11);
            float ix = x + 6.f;
            // As many icons as fit, then "+N more".
            const size_t fit = static_cast<size_t>((w - 12.f) / 33.f);
            const size_t shown = here.size() > fit ? fit - 1 : here.size();
            if (here.size() > shown)
                ui_.text("+" + std::to_string(here.size() - shown) + " more", x + 6.f + 33.f * static_cast<float>(shown) + 2.f, ly + 17.f, 11, pal::Grey);
            for (size_t k = 0; k < shown; ++k) {
                const Unit* hu = g.unit(here[k]);
                if (!hu) continue;
                const sf::FloatRect cell{{ix, ly + 14.f}, {31.f, 18.f}};
                const bool isSel = hu->id == sel_;
                const bool ready = hu->owner == viewer_ && g.canAct(*hu) && g.current == viewer_;
                if (isSel) ui_.rect(cell, sf::Color(255, 230, 60));
                ui_.sprite(art_.atlas, art_.unit(hu->type, op.color), {ix + 1.f, ly + 15.f}, 0.5f,
                           ready || hu->owner != viewer_ ? sf::Color::White : sf::Color(120, 120, 120));
                ui_.text(std::to_string(hu->hp), ix + 18.f, ly + 17.f, 10, hu->hp < kMaxHp ? pal::Bad : pal::Text);
                if (ui_.hover(cell))
                    ui_.tooltip(std::string(unitInfo(hu->type).name) + ", HP " + std::to_string(hu->hp) + "/10" +
                                (hu->owner != viewer_ ? "" : ready ? "\nOpen the city to give it orders." : "\nFinished for this turn."));
                ix += 33.f;
            }
        }
        if (c && c->owner == viewer_ && humanTurn()) {
            if (ui_.button({{x + 6.f, y + tb.size.y - 22.f}, {w - 12.f, 17.f}}, "Manage " + c->name + " (C)", g.current == viewer_))
                openCity(c->id);
        }
    } else {
        ui_.text("Point at a tile for details.", x + 7.f, y + 14.f, 11, pal::Grey);
    }
    y += tb.size.y + 3.f;

    // --- message log
    const float endY = rSide_.position.y + rSide_.size.y - 40.f;
    const sf::FloatRect lb{{x, y}, {w, std::max(40.f, endY - y)}};
    ui_.sunken(lb, sf::Color::White);
    struct Line {
        std::string text;
        sf::Color color;
        P where;
        bool first;
    };
    std::vector<Line> lines;
    int counted = 0;
    for (auto it = g.log.rbegin(); it != g.log.rend() && counted < 40; ++it) {
        if (it->player >= 0 && it->player != viewer_) continue;
        ++counted;
        const auto wrapped = ui_.wrap(it->text, lb.size.x - 10.f, 11);
        for (size_t k = wrapped.size(); k-- > 0;) lines.push_back({wrapped[k], msgColor(it->kind), it->where, k == 0});
    }
    std::reverse(lines.begin(), lines.end());
    const int visible = static_cast<int>((lb.size.y - 4.f) / 12.f);
    if (ui_.hover(lb) && in_->wheel != 0.f) logScroll_ += in_->wheel > 0 ? 2 : -2;
    logScroll_ = std::clamp(logScroll_, 0, std::max(0, static_cast<int>(lines.size()) - visible));
    const int end = static_cast<int>(lines.size()) - logScroll_;
    const int start = std::max(0, end - visible);
    float ly = lb.position.y + 2.f;
    for (int i = start; i < end; ++i) {
        const Line& l = lines[static_cast<size_t>(i)];
        const sf::FloatRect r{{lb.position.x + 2.f, ly}, {lb.size.x - 4.f, 12.f}};
        if (l.where != kNoPos && ui_.hover(r)) {
            ui_.rect(r, sf::Color(220, 230, 255));
            if (ui_.clicked(r)) {
                ping_ = l.where;
                pingTime_ = 1.6f;
            }
        }
        ui_.text(l.text, lb.position.x + (l.first ? 4.f : 10.f), ly - 1.f, 11, l.color);
        ly += 12.f;
    }

    // --- end turn
    const sf::FloatRect eb{{x, rSide_.position.y + rSide_.size.y - 36.f}, {w, 32.f}};
    if (g.over) {
        if (ui_.button(eb, "Game over")) dlg_ = Dlg::GameOver;
    } else {
        const bool flash = canCommand() && g.readyUnits(viewer_) == 0 && std::fmod(time_, 1.f) < 0.5f;
        if (ui_.button(eb, flash ? "> End Turn <" : "End Turn (Enter)", canCommand())) requestEndTurn();
    }
}

void GameScreen::drawStatusBar() {
    ui_.bevel(rStatus_, true);
    const sf::FloatRect inner{{rStatus_.position.x + 2.f, rStatus_.position.y + 2.f}, {rStatus_.size.x - 4.f, rStatus_.size.y - 4.f}};
    ui_.sunken(inner, pal::Face);
    const bool showStatus = statusTime_ > 0.f && !status_.empty();
    ui_.text(showStatus ? status_ : hint_, inner.position.x + 5.f, inner.position.y, 11, showStatus ? pal::Bad : pal::Text);
}

void GameScreen::drawBanner() {
    if (bannerTime_ <= 0.f || banner_.empty()) return;
    const float a = std::clamp(bannerTime_ / 0.4f, 0.f, 1.f);
    const float w = std::max(ui_.textWidth(banner_, 22, true), ui_.textWidth(bannerSub_, 12)) + 40.f;
    const sf::FloatRect r{{rMap_.position.x + (rMap_.size.x - w) / 2.f, rMap_.position.y + 14.f}, {w, 52.f}};
    ui_.rect(r, sf::Color(0, 0, 0, static_cast<uint8_t>(170 * a)));
    ui_.frame(r, sf::Color(255, 220, 120, static_cast<uint8_t>(200 * a)));
    ui_.text(banner_, r.position.x + w / 2.f, r.position.y + 4.f, 22, sf::Color(255, 230, 140, static_cast<uint8_t>(255 * a)), Align::Center,
             true);
    ui_.text(bannerSub_, r.position.x + w / 2.f, r.position.y + 32.f, 12, sf::Color(235, 235, 235, static_cast<uint8_t>(255 * a)),
             Align::Center);
}

// ---------------------------------------------------------------- dialogs

void GameScreen::drawDialog() {
    const bool fresh = dlg_ != dlgAtStart_;
    // A window opened by this frame's click must not also take that click: a button under the
    // cursor would fire at once.
    const auto pressed = in_->pressed;
    const auto released = in_->released;
    if (fresh) {
        in_->pressed = {};
        in_->released = {};
    }
    switch (dlg_) {
        case Dlg::City: dlgCity(); break;
        case Dlg::Research: dlgResearch(); break;
        case Dlg::Menu: dlgMenu(); break;
        case Dlg::Help: dlgHelp(); break;
        case Dlg::Handover: dlgHandover(); break;
        case Dlg::GameOver: dlgGameOver(); break;
        case Dlg::ConfirmEnd: dlgConfirmEnd(); break;
        default: break;
    }
    if (!fresh && dlg_ == dlgAtStart_ && dlg_ != Dlg::None && dlg_ != Dlg::Handover && dlg_ != Dlg::GameOver && in_->hit(K::Escape))
        closeDialog();
    if (fresh) {
        in_->pressed = pressed;
        in_->released = released;
    }
}

void GameScreen::dlgCity() {
    Game& g = *g_;
    City* c = g.city(dlgCity_);
    if (!c) {
        closeDialog();
        return;
    }
    cityRows_.clear();
    const bool mine = c->owner == viewer_;  // other cities are shown read-only
    const bool myMove = mine && g.current == viewer_ && humanTurn() && anims_.empty();
    bool close = false;
    const std::string ownerName = c->owner < 0 ? "Neutral" : g.players[static_cast<size_t>(c->owner)].empire;
    const sf::FloatRect cr = ui_.window(centered(620.f, 338.f),
                                        c->name + "  -  " + citySizeName(c->size) + (mine ? "" : "  (" + ownerName + ")"), &close);
    const float x0 = cr.position.x;
    const float y0 = cr.position.y;
    const Player& pl = me();
    const int ownerColor = c->owner < 0 ? -1 : g.players[static_cast<size_t>(c->owner)].color;

    // Left: the city and what it gives you.
    ui_.sunken({{x0 + 4.f, y0 + 4.f}, {72.f, 72.f}}, sf::Color(86, 140, 52));
    ui_.sprite(art_.atlas, art_.city(c->size, ownerColor), {x0 + 8.f, y0 + 8.f}, 2.f);
    float ly = y0 + 4.f;
    auto row = [&](Icon ic, const std::string& label, const std::string& val, sf::Color col = pal::Text) {
        ui_.sprite(art_.atlas, art_.icon(ic), {x0 + 82.f, ly});
        ui_.text(label, x0 + 100.f, ly + 1.f, 11);
        ui_.text(val, x0 + 194.f, ly + 1.f, 11, col, Align::Right, true);
        ly += 18.f;
    };
    row(Icon::Money, "Tax", "+" + std::to_string(g.cityIncome(*c)));
    row(Icon::Defense, "Defence", "+" + std::to_string(g.defensePct(c->pos)) + "%");
    row(Icon::Research, "Research", c->has[B_University] ? "+" + std::to_string(g.cityResearch(*c)) : "-");
    row(Icon::Hospital, "Healing", std::to_string(c->has[B_Hospital] ? kHospitalHeal : kCityHeal) + " HP");
    ly = y0 + 84.f;
    const std::vector<int> inside = g.unitsAt(c->pos);
    ui_.text("In the city (" + std::to_string(inside.size()) + (inside.size() == 1 ? " unit):" : " units):"), x0 + 6.f, ly, 11, pal::Text,
             Align::Left, true);
    ly += 14.f;
    // The units inside, in a list that scrolls when there are more than fit.
    constexpr int kListRows = 6;
    constexpr float kRowH = 17.f;
    const int total = static_cast<int>(inside.size());
    if (cityScrollFor_ != c->id) {
        cityScrollFor_ = c->id;
        cityScroll_ = 0;
    }
    cityList_ = {{x0 + 4.f, ly}, {194.f, kListRows * kRowH + 4.f}};
    ui_.sunken(cityList_, sf::Color::White);
    const bool scrolls = total > kListRows;
    const float rowW = cityList_.size.x - (scrolls ? 17.f : 4.f);
    if (scrolls) {
        if (ui_.hover(cityList_) && in_->wheel != 0.f) cityScroll_ += in_->wheel > 0.f ? -1 : 1;
        ui_.scrollbar({{cityList_.position.x + cityList_.size.x - 15.f, cityList_.position.y + 2.f}, {13.f, cityList_.size.y - 4.f}}, total,
                      kListRows, cityScroll_);
    } else {
        cityScroll_ = 0;
    }
    if (inside.empty())
        ui_.text(mine ? "Nobody! An enemy could walk in." : "Empty: walk a unit in to take it.", x0 + 8.f, ly + 3.f, 11, mine ? pal::Bad : pal::Good);
    ly += 2.f;
    for (int k = cityScroll_; k < std::min(total, cityScroll_ + kListRows); ++k) {
        const Unit* iu = g.unit(inside[static_cast<size_t>(k)]);
        if (!iu) continue;
        const bool ready = mine && g.canAct(*iu) && myMove;
        const sf::FloatRect row{{x0 + 6.f, ly}, {rowW, kRowH}};
        cityRows_[iu->id] = row;
        if (mine && ui_.hover(row)) {
            ui_.rect(row, ready ? sf::Color(214, 224, 255) : sf::Color(205, 205, 205));
            ui_.tooltip(ready ? "Click to give this unit orders." : "This unit has finished for this turn.");
        }
        const bool dim = mine && !ready;
        ui_.sprite(art_.atlas, art_.unit(iu->type, g.players[static_cast<size_t>(iu->owner)].color), {x0 + 8.f, ly + 1.f}, 0.5f,
                   dim ? sf::Color(120, 120, 120) : sf::Color::White);
        ui_.text(std::string(unitInfo(iu->type).name) + ", HP " + std::to_string(iu->hp) + (dim ? " (done)" : ""), x0 + 28.f, ly + 2.f, 11,
                 dim ? pal::Grey : pal::Text);
        if (ready && ui_.clicked(row)) {
            close = true;
            select(iu->id);
            setStatus(std::string(unitInfo(iu->type).name) + " selected: click a blue tile to move out, or a red enemy to attack.");
        }
        ly += kRowH;
    }
    ly = cityList_.position.y + cityList_.size.y + 6.f;
    // Attack together: one button for each kind with two or more ready units here.
    int volleyLead = -1;
    bool squads = false;
    if (mine && myMove) {
        std::vector<std::vector<int>> groups;
        std::array<bool, U_Count> seen{};
        for (int id : inside) {
            const Unit* iu = g.unit(id);
            if (!iu || iu->owner != viewer_ || seen[static_cast<size_t>(iu->type)]) continue;
            seen[static_cast<size_t>(iu->type)] = true;
            std::vector<int> sq = g.squad(*iu);
            if (sq.size() >= 2) groups.push_back(std::move(sq));
        }
        std::stable_sort(groups.begin(), groups.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
        if (groups.size() > 2) groups.resize(2);
        for (const auto& sq : groups) {
            const Unit* lead = g.unit(sq.front());
            const int n = static_cast<int>(sq.size());
            const bool gun = isRanged(lead->type);
            const bool any = !g.attackTargets(*lead).empty();
            const sf::FloatRect br{{x0 + 4.f, ly}, {194.f, 18.f}};
            if (ui_.button(br, "All " + std::to_string(n) + " " + plural(lead->type, n) + (gun ? " fire" : " attack"), any)) {
                volleyLead = lead->id;
                close = true;
            }
            if (ui_.hover(br))
                ui_.tooltip(any ? "Attack together: aim all " + std::to_string(n) + " " + plural(lead->type, n) +
                                      " at once.\nClick an enemy on the map and they " + (gun ? "fire" : "attack") +
                                      " until it is destroyed."
                                : "No enemy in range of the " + plural(lead->type, n) + " here.");
            ly += 21.f;
            squads = true;
        }
        if (squads) ly += 2.f;
    }
    if (mine) {
        ui_.text("Treasury: " + std::to_string(pl.money) + " credits", x0 + 6.f, ly, 11, pal::Text, Align::Left, true);
        ly += 14.f;
        ui_.text("Income: " + plus(g.income(viewer_)) + " a turn", x0 + 6.f, ly, 11, pal::Grey);
        ly += 20.f;
    }
    float hy = ly;
    // (No room for the note under the attack-together buttons: the rows' tooltips say the same.)
    const std::string note = !mine ? "Cities pay tax every turn to whoever holds them."
                             : squads ? ""
                                      : "Click a unit above to give it orders (scroll for more). The strongest one defends. Recruit as many as "
                                        "you can pay for: they can act at once. Vehicles need a Factory.";
    for (const auto& line : ui_.wrap(note, 190.f, 10)) {
        ui_.text(line, x0 + 6.f, hy, 10, pal::Grey);
        hy += 12.f;
    }

    // Middle: buildings.
    const float bx = x0 + 204.f;
    const float bw = 200.f;
    const sf::FloatRect bbox{{bx, y0 + 2.f}, {bw, cr.size.y - 30.f}};
    ui_.groupBox(bbox, "Buildings");
    float by = y0 + 18.f;
    for (int b = 0; b < B_Count; ++b) {
        const BuildingInfo& bi = buildingInfo(b);
        const bool has = c->has[static_cast<size_t>(b)];
        ui_.sprite(art_.atlas, art_.buildingIcon(b), {bx + 6.f, by});
        ui_.text(bi.name, bx + 26.f, by, 12, has ? pal::Good : pal::Text, Align::Left, true);
        const sf::FloatRect br{{bx + bw - 70.f, by - 1.f}, {64.f, 17.f}};
        if (has) {
            ui_.text("Built", br.position.x + br.size.x / 2.f, by, 11, pal::Good, Align::Center, true);
        } else if (!mine) {
            ui_.text("-", br.position.x + br.size.x / 2.f, by, 11, pal::Grey, Align::Center);
        } else {
            std::string why;
            const bool ok = g.canBuild(*c, b, &why) && myMove;
            if (ui_.button(br, "Build " + std::to_string(bi.cost), ok)) {
                const bool firstUniversity = b == B_University && g.researchPerTurn(viewer_) == 0;
                if (g.build(c->id, b)) {
                    drainEvents();
                    if (firstUniversity) {
                        // Let the player choose what the new University works on.
                        dlg_ = Dlg::Research;
                        researchIntro_ = true;
                    }
                }
            }
            if (!ok && ui_.hover(br)) ui_.tooltip(why.empty() ? "Not now." : why);
        }
        float dy = by + 16.f;
        const std::string desc = has && b == B_University
                                     ? "Makes +" + std::to_string(g.cityResearch(*c)) + " research points every turn (R: research)."
                                     : std::string(bi.desc);
        for (const auto& line : ui_.wrap(desc, bw - 32.f, 10)) {
            ui_.text(line, bx + 26.f, dy, 10, pal::Grey);
            dy += 11.f;
        }
        by += 55.f;
    }

    // Right: recruit (your cities), or how to take it (other cities).
    const float rx = x0 + 410.f;
    const float rw = cr.size.x - 414.f;
    if (!mine) {
        ui_.groupBox({{rx, y0 + 2.f}, {rw, cr.size.y - 30.f}}, ownerName);
        const std::string how =
            c->owner < 0 ? "Nobody owns this city. Walk any of your units into it to claim it: +" + std::to_string(g.cityIncome(*c)) +
                               " credits a turn for you, and a safe place for your army."
                         : "This city belongs to the " + ownerName + ". Destroy the units inside, then walk one of yours in to capture it" +
                               " (+" + std::to_string(g.cityIncome(*c)) + " credits a turn).";
        float hy2 = y0 + 20.f;
        for (const auto& line : ui_.wrap(how, rw - 16.f, 11)) {
            ui_.text(line, rx + 8.f, hy2, 11);
            hy2 += 14.f;
        }
        if (ui_.button({{cr.position.x + cr.size.x - 84.f, cr.position.y + cr.size.y - 22.f}, {80.f, 20.f}}, "Close") ||
            (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
            close = true;
        if (close) closeDialog();
        return;
    }
    ui_.groupBox({{rx, y0 + 2.f}, {rw, cr.size.y - 30.f}}, "Recruit (as many as you can pay for)");
    float ry = y0 + 17.f;
    for (int t = 0; t < U_Count; ++t) {
        const UnitInfo& info = unitInfo(t);
        const bool known = pl.unlocked[static_cast<size_t>(t)];
        const sf::FloatRect rowR{{rx + 3.f, ry - 1.f}, {rw - 6.f, 30.f}};
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {rx + 4.f, ry + 4.f}, 0.75f, known ? sf::Color::White : sf::Color(90, 90, 90));
        ui_.text(info.name, rx + 30.f, ry, 11, known ? pal::Text : pal::Grey, Align::Left, true);
        std::string brief = "Atk " + std::to_string(info.attack) + " Def " + std::to_string(info.defense) + " Mv " + std::to_string(info.moves);
        if (info.maxRange > 1) brief += " R" + std::to_string(info.minRange) + "-" + std::to_string(info.maxRange);
        ui_.text(known ? brief : "Needs research", rx + 30.f, ry + 13.f, 10, pal::Grey);
        std::string why;
        const bool ok = g.canRecruit(*c, t, &why) && myMove;
        const sf::FloatRect br{{rx + rw - 48.f, ry + 3.f}, {42.f, 18.f}};
        if (ui_.button(br, std::to_string(info.cost), ok)) {
            if (g.recruit(c->id, t)) {
                drainEvents();
                setStatus(std::string("Recruited: ") + info.name + ". " + std::to_string(pl.money) + " credits left.");
            }
        }
        if (ui_.hover(rowR))
            ui_.tooltip(std::string(info.name) + " - " + std::to_string(info.cost) + " credits\n" + info.desc + "\n" + unitLine(t) +
                        (ok ? "\nClick the price to recruit." : "\n" + why));
        ry += 30.f;
    }

    // Bottom buttons.
    std::vector<int> myCities;
    for (const City& o : g.cities)
        if (o.owner == viewer_) myCities.push_back(o.id);
    const float fy = cr.position.y + cr.size.y - 22.f;
    auto cycle = [&](int dir) {
        auto it = std::find(myCities.begin(), myCities.end(), c->id);
        if (it == myCities.end()) return;
        const int i = static_cast<int>(it - myCities.begin());
        const int n = static_cast<int>(myCities.size());
        dlgCity_ = myCities[static_cast<size_t>(((i + dir) % n + n) % n)];
    };
    if (ui_.button({{x0 + 4.f, fy}, {80.f, 20.f}}, "< Prev city", myCities.size() > 1)) cycle(-1);
    if (ui_.button({{x0 + 88.f, fy}, {80.f, 20.f}}, "Next city >", myCities.size() > 1)) cycle(1);
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, fy}, {80.f, 20.f}}, "Close")) close = true;
    if (dlg_ == dlgAtStart_ && in_->hit(K::Enter)) close = true;
    if (close) closeDialog();
    if (volleyLead >= 0 && dlg_ == Dlg::None) {
        select(volleyLead);
        setAiming(true, true);
    }
}

void GameScreen::dlgResearch() {
    Game& g = *g_;
    Player& pl = g.players[static_cast<size_t>(viewer_)];
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(568.f, 316.f), "Research: unlock new units", &close);
    {
        const int rpt0 = g.researchPerTurn(viewer_);
        std::string head;
        if (pl.breakthroughs > 0)
            head = "Your new University discovers a unit right now. Click the one you want.";
        else if (rpt0 > 0)
            head = "Click a unit to research it. Points carry over if you switch. You have " + std::to_string(pl.rp) + " points.";
        else
            head = "Build a University in one of your cities to start researching.";
        if (pl.breakthroughs > 0) ui_.rect({{cr.position.x + 2.f, cr.position.y + 2.f}, {cr.size.x - 4.f, 18.f}}, sf::Color(255, 246, 170));
        ui_.text(head, cr.position.x + 8.f, cr.position.y + 4.f, 12, rpt0 > 0 ? pal::Text : pal::Bad, Align::Left, true);
    }
    struct Slot {
        int type, col, row;
    };
    const Slot slots[] = {{U_Infantry, 0, 0},  {U_Recon, 0, 1},      {U_Bazooka, 1, 0}, {U_LightTank, 1, 1},
                          {U_Artillery, 1, 2}, {U_BattleTank, 2, 1}, {U_Rockets, 2, 2}, {U_HeavyTank, 3, 1}};
    const float bw = 128.f, bh = 58.f;
    sf::Vector2f pos[U_Count];
    for (const Slot& s : slots)
        pos[s.type] = {cr.position.x + 8.f + static_cast<float>(s.col) * 140.f, cr.position.y + 28.f + static_cast<float>(s.row) * 66.f};
    for (const Slot& s : slots) {
        const int pre = unitInfo(s.type).prereq;
        if (pre < 0) continue;
        const sf::Color lc = pl.unlocked[static_cast<size_t>(pre)] ? sf::Color(40, 120, 40) : sf::Color(110, 110, 110);
        const float y = pos[s.type].y + bh / 2.f;
        ui_.rect({{pos[pre].x + bw, y - 1.f}, {pos[s.type].x - pos[pre].x - bw, 2.f}}, lc);
    }
    const bool canPick = g.current == viewer_ && humanTurn();
    for (const Slot& s : slots) {
        const int t = s.type;
        const UnitInfo& info = unitInfo(t);
        const sf::FloatRect r{pos[t], {bw, bh}};
        researchBoxes_[t] = r;
        const bool known = pl.unlocked[static_cast<size_t>(t)];
        const bool current = pl.research == t;
        const bool avail = g.canResearch(viewer_, t);
        sf::Color face = known ? sf::Color(176, 222, 170) : (current ? sf::Color(255, 238, 140) : (avail ? sf::Color::White : sf::Color(205, 205, 205)));
        if (avail && !current && ui_.hover(r)) face = sf::Color(214, 224, 255);
        ui_.bevel(r, !current, face);
        ui_.sprite(art_.atlas, art_.unit(t, pl.color), {r.position.x + 4.f, r.position.y + 4.f}, 0.75f);
        ui_.text(info.name, r.position.x + 30.f, r.position.y + 4.f, 11, pal::Text, Align::Left, true);
        std::string sub;
        if (known) sub = info.researchCost == 0 ? "Known from the start" : "Known";
        else if (current && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (current) sub = std::to_string(pl.rp) + "/" + std::to_string(info.researchCost) + (researchEta(t).empty() ? "" : ", " + researchEta(t));
        else if (avail && pl.breakthroughs > 0) sub = "Click: get it now";
        else if (avail) sub = std::to_string(info.researchCost) + " points" + (researchEta(t).empty() ? "" : " (" + researchEta(t) + ")");
        else sub = std::string("Needs ") + unitInfo(info.prereq).name;
        ui_.text(sub, r.position.x + 30.f, r.position.y + 18.f, 10, known ? pal::Good : pal::Grey);
        ui_.text("Atk " + std::to_string(info.attack) + " Def " + std::to_string(info.defense) + " Mv " + std::to_string(info.moves),
                 r.position.x + 6.f, r.position.y + 40.f, 10, pal::Grey);
        if (!current) ui_.text(std::to_string(info.cost) + " cr", r.position.x + bw - 6.f, r.position.y + 40.f, 10, pal::Grey, Align::Right);
        if (current) ui_.progress({{r.position.x + 30.f, r.position.y + 31.f}, {bw - 36.f, 6.f}},
                                  static_cast<float>(pl.rp) / static_cast<float>(info.researchCost), sf::Color(60, 90, 200));
        if (ui_.hover(r))
            ui_.tooltip(std::string(info.name) + ": " + info.desc + "\n" + unitLine(t) + "\nCost " + std::to_string(info.cost) + " credits" +
                        (info.needsFactory ? ", needs a Factory." : ".") + (avail && !current ? "\nClick to research it next." : ""));
        if (avail && canPick && ui_.clicked(r) && pl.breakthroughs > 0) {
            // The new University's discovery: unlocked on the spot.
            if (g.useBreakthrough(viewer_, t)) {
                drainEvents();
                setStatus(std::string("Your new University discovered the ") + info.name + ". You can recruit it now.");
                closeDialog();
                return;
            }
        } else if (avail && canPick && ui_.clicked(r)) {
            g.setResearch(viewer_, t);
            snd_.play(Sfx::Click, 40.f);
            setStatus(std::string("Researching the ") + info.name + (researchEta(t).empty() ? "." : ": ready " + (researchEta(t) == "next turn" ? researchEta(t) : "in " + researchEta(t)) + "."));
        }
    }
    const float fy = cr.position.y + cr.size.y - 22.f;
    const int rpt = g.researchPerTurn(viewer_);
    int unis = 0;
    for (const City& c : g.cities)
        if (c.owner == viewer_ && c.has[B_University]) ++unis;
    if (rpt > 0)
        ui_.text("Research: +" + std::to_string(rpt) + " points a turn from " + std::to_string(unis) + (unis == 1 ? " University." : " Universities."),
                 cr.position.x + 8.f, fy + 2.f, 12);
    else
        ui_.text("You have no University. Build one in a city to research new units.", cr.position.x + 8.f, fy + 2.f, 12, pal::Bad, Align::Left,
                 true);
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, fy}, {80.f, 20.f}}, "Close") || (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
        close = true;
    if (close) closeDialog();
}

void GameScreen::dlgMenu() {
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(250.f, 262.f), "Game Menu", &close);
    float y = cr.position.y + 6.f;
    auto item = [&](const std::string& label, bool en = true) {
        const bool r = ui_.button({{cr.position.x + 10.f, y}, {cr.size.x - 20.f, 24.f}}, label, en);
        y += 29.f;
        return r;
    };
    if (item("Resume")) close = true;
    if (item("Save game (F5)", !g_->over && anims_.empty())) {
        quickSave();
        close = true;
    }
    if (item("Load saved game (F9)", fileExists(savePath("quicksave")))) pending_ = Action::LoadQuick;
    if (item("How to play")) dlg_ = Dlg::Help;
    ui_.text("Enemy moves:", cr.position.x + 10.f, y + 2.f, 11, pal::Text, Align::Left, true);
    const char* speeds[] = {"Normal", "Fast", "Instant"};
    for (int i = 0; i < 3; ++i)
        if (ui_.button({{cr.position.x + 88.f + static_cast<float>(i) * 50.f, y}, {48.f, 20.f}}, speeds[i], true, aiSpeed == i)) aiSpeed = i;
    y += 29.f;
    if (item("Quit to main menu")) pending_ = Action::ToMenu;
    if (item("Exit Ironmarch")) pending_ = Action::Quit;
    if (close) closeDialog();
}

void GameScreen::dlgHelp() {
    bool close = false;
    static const char* kHelp =
        "GOAL: Take over the land. Each empire starts with a capital and three units. Every other city is neutral. "
        "An empire that loses all its cities is out. The last empire standing wins. If there is a turn limit, the "
        "highest score wins when it runs out.\n"
        "\n"
        "MOVING: Click one of your units (for units inside a city, click the city, then the unit in the city window). "
        "Blue tiles show where it can go this turn and red tiles show enemies it can "
        "attack. Click a blue tile and the unit walks there. Click a red enemy and it moves next to it and attacks; "
        "point at the enemy first to see the damage. Right-click or Esc cancels. Each unit moves once and attacks once "
        "per turn. Grey units have finished.\n"
        "\n"
        "CITIES: Walk any unit into a neutral city to claim it. You can capture an enemy city once nobody is standing "
        "in it. Cities pay tax every turn and protect the units inside (+40% defence). Your city can hold any number of units: when "
        "it is attacked, the unit best able to resist defends. Click your city to build a Factory "
        "(vehicles), a Bank (+50% tax), a University (research points), a Bunker (+40% defence) or a Hospital (faster "
        "healing). Recruit as many units as you can pay for: they appear inside the city "
        "and can act at once.\n"
        "\n"
        "ATTACKING: Press A (or click Attack) to aim the selected unit. The shaded area is everywhere it can hit this "
        "turn, and enemies in reach get a crosshair. Click one to fire. Artillery hits targets 2 to 6 tiles away, "
        "Rocket Launchers 3 to 8. Esc or right-click goes back to moving.\n"
        "\n"
        "ATTACK TOGETHER: Several units of one kind in a city can take one order. Select one and press G (or click "
        "'All N fire together'), or use the 'All N ...' button in the city window, then click an enemy. They fire one "
        "after another until it is destroyed; the rest stay ready and aim at the next target.\n"
        "\n"
        "COMBAT: The attacker strikes first. If the defender survives and is next to the attacker, it strikes back "
        "with what it has left. Forests, hills, mountains and cities protect the defender. Artillery and rockets fire "
        "from a distance and nobody can strike back at them, but they cannot move and fire in the same turn. Units "
        "heal inside your cities.\n"
        "\n"
        "KEYS: A attack mode, G attack together, N next unit, Space finish unit, C manage city, R research, Enter end turn, F5 save, F9 load, M sound, "
        "F10 UI size, F11 fullscreen, Esc menu. Hold Space to speed up the enemy turns.";
    // As wide as the screen allows; the text gets smaller if it still does not fit.
    const float ww = std::min(720.f, W_ - 16.f);
    const float wh = std::min(470.f, H_ - 16.f);
    unsigned size = 12;
    float lh = 15.f;
    std::vector<std::string> lines = ui_.wrap(kHelp, ww - 16.f, size);
    while (size > 9 && static_cast<float>(lines.size()) * lh > wh - 56.f) {
        --size;
        lh -= 1.3f;
        lines = ui_.wrap(kHelp, ww - 16.f, size);
    }
    const sf::FloatRect cr = ui_.window(centered(ww, std::min(wh, static_cast<float>(lines.size()) * lh + 40.f)), "How to play", &close);
    float y = cr.position.y + 4.f;
    for (const auto& line : lines) {
        ui_.text(line, cr.position.x + 8.f, y, size);
        y += lh;
    }
    if (ui_.button({{cr.position.x + cr.size.x - 84.f, cr.position.y + cr.size.y - 22.f}, {80.f, 20.f}}, "Close")) close = true;
    if (close) closeDialog();
}

void GameScreen::dlgHandover() {
    const Player& pl = me();
    const sf::FloatRect cr = ui_.window(centered(360.f, 130.f), "Turn " + std::to_string(g_->turn));
    ui_.rect({{cr.position.x + 10.f, cr.position.y + 12.f}, {16.f, 16.f}}, kPlayerColors[pl.color]);
    ui_.text(pl.name + " of the " + pl.empire, cr.position.x + 34.f, cr.position.y + 11.f, 13, pal::Text, Align::Left, true);
    ui_.text("It is your turn.", cr.position.x + 10.f, cr.position.y + 38.f, 12);
    if (ui_.button({{cr.position.x + cr.size.x / 2.f - 60.f, cr.position.y + cr.size.y - 32.f}, {120.f, 26.f}}, "Begin turn") ||
        (dlg_ == dlgAtStart_ && in_->hit(K::Enter)))
        closeDialog();
}

void GameScreen::dlgConfirmEnd() {
    const int ready = g_->readyUnits(viewer_);
    const sf::FloatRect cr = ui_.window(centered(330.f, 112.f), "End turn?");
    ui_.text(std::to_string(ready) + (ready == 1 ? " of your units can" : " of your units can") + " still act.", cr.position.x + 10.f,
             cr.position.y + 10.f, 12, pal::Text, Align::Left, true);
    ui_.text("End your turn anyway?", cr.position.x + 10.f, cr.position.y + 28.f, 12);
    const float by = cr.position.y + cr.size.y - 30.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {140.f, 24.f}}, "End turn") || (dlg_ == dlgAtStart_ && in_->hit(K::Enter))) {
        closeDialog();
        endTurnNow();
        return;
    }
    if (ui_.button({{cr.position.x + cr.size.x - 150.f, by}, {140.f, 24.f}}, "Keep playing")) closeDialog();
}

void GameScreen::dlgGameOver() {
    Game& g = *g_;
    bool close = false;
    const sf::FloatRect cr = ui_.window(centered(480.f, 320.f), "The game is over", &close);
    const bool won = g.winner == viewer_;
    const std::string head = won ? "Victory!" : (me().alive ? "The game has ended" : "Defeat");
    ui_.text(head, cr.position.x + cr.size.x / 2.f, cr.position.y + 4.f, 24, won ? pal::Good : pal::Bad, Align::Center, true);
    ui_.text(g.overReason, cr.position.x + cr.size.x / 2.f, cr.position.y + 36.f, 12, pal::Text, Align::Center);
    std::vector<const Player*> order;
    for (const Player& p : g.players) order.push_back(&p);
    std::sort(order.begin(), order.end(), [&](const Player* a, const Player* b) { return g.computeScore(a->id) > g.computeScore(b->id); });
    float y = cr.position.y + 60.f;
    ui_.text("Empire", cr.position.x + 30.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Leader", cr.position.x + 180.f, y, 11, pal::Text, Align::Left, true);
    ui_.text("Score", cr.position.x + 380.f, y, 11, pal::Text, Align::Right, true);
    ui_.text("Status", cr.position.x + 392.f, y, 11, pal::Text, Align::Left, true);
    y += 16.f;
    for (const Player* p : order) {
        ui_.rect({{cr.position.x + 12.f, y + 2.f}, {12.f, 12.f}}, kPlayerColors[p->color]);
        ui_.text(p->empire, cr.position.x + 30.f, y, 12, pal::Text, Align::Left, p->id == viewer_);
        ui_.text(p->name, cr.position.x + 180.f, y, 12);
        ui_.text(std::to_string(g.computeScore(p->id)), cr.position.x + 380.f, y, 12, pal::Text, Align::Right, true);
        ui_.text(g.winner == p->id ? "Winner" : (p->alive ? "Alive" : "Fallen"), cr.position.x + 392.f, y, 12,
                 g.winner == p->id ? pal::Good : (p->alive ? pal::Text : pal::Bad));
        y += 16.f;
    }
    if (!hofNote_.empty())
        ui_.text(hofNote_, cr.position.x + cr.size.x / 2.f, cr.position.y + cr.size.y - 50.f, 12, pal::Good, Align::Center, true);
    const float by = cr.position.y + cr.size.y - 26.f;
    if (ui_.button({{cr.position.x + 10.f, by}, {120.f, 22.f}}, "View the map")) close = true;
    if (ui_.button({{cr.position.x + cr.size.x - 130.f, by}, {120.f, 22.f}}, "Main menu")) pending_ = Action::ToMenu;
    if (close) closeDialog();
}

}  // namespace im
