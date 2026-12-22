#include "ui/MenuScreen.hpp"

#include <chrono>
#include <cmath>

#include "ui/MapRender.hpp"
#include "save/Paths.hpp"

namespace im {

namespace {

using K = sf::Keyboard::Key;

const char* kMapSizes[] = {"Small", "Medium", "Large"};
const int kMapW[] = {26, 34, 42};
const int kMapH[] = {18, 22, 28};
const char* kDiffs[] = {"Easy", "Normal", "Hard"};
const char* kLimits[] = {"60", "100", "150", "None"};
const int kLimitVals[] = {60, 100, 150, 0};
const char* kColorNames[kMaxPlayers] = {"Azure", "Crimson", "Gilded", "Violet", "Ember", "Tidewater", "Ivory", "Rose"};

}  // namespace

MenuScreen::MenuScreen(Ui& ui, Art& art, Sound& sound) : ui_(ui), art_(art), snd_(sound) {
    const auto seed = static_cast<uint64_t>(std::chrono::steady_clock::now().time_since_epoch().count());
    bgCities_ = generateMap(bg_, 40, 24, 3, seed).cities;
}

void MenuScreen::showHallOfFame() {
    hof_ = loadHallOfFame();
    panel_ = Panel::HallOfFame;
}

GameSettings MenuScreen::settings() const {
    GameSettings s;
    s.mapW = kMapW[mapSize_];
    s.mapH = kMapH[mapSize_];
    s.numHumans = humans_;
    s.numPlayers = std::min(6, humans_ + rivals_);
    s.difficulty = static_cast<Difficulty>(diff_);
    s.turnLimit = kLimitVals[limit_];
    s.seed = static_cast<uint64_t>(std::chrono::system_clock::now().time_since_epoch().count());
    s.humanNames.push_back(name_.empty() ? "Commander" : name_);
    s.humanColors.push_back(color_);
    for (int i = 1; i < humans_; ++i) {
        s.humanNames.push_back("Player " + std::to_string(i + 1));
        s.humanColors.push_back(-1);
    }
    return s;
}

MenuScreen::Action MenuScreen::frame(sf::RenderTarget& t, Input& in, float dt) {
    time_ += dt;
    ui_.begin(t, in);
    const sf::Vector2f size = ui_.size();
    const float W = size.x;
    const float H = size.y;
    Action act = Action::None;

    // Slowly drifting map behind everything.
    {
        const float ww = static_cast<float>(bg_.w * kTile);
        const float wh = static_cast<float>(bg_.h * kTile);
        const float span = std::max(1.f, ww - W);
        const float ph = std::fmod(time_ * 10.f, span * 2.f);
        const float ox = ph < span ? ph : span * 2.f - ph;
        const float oy = std::max(0.f, (wh - H) / 2.f);
        sf::VertexArray va(sf::PrimitiveType::Triangles);
        const int tx0 = static_cast<int>(ox / kTile);
        const int ty0 = static_cast<int>(oy / kTile);
        for (int y = ty0; y <= std::min(bg_.h - 1, ty0 + static_cast<int>(H / kTile) + 1); ++y)
            for (int x = tx0; x <= std::min(bg_.w - 1, tx0 + static_cast<int>(W / kTile) + 1); ++x)
                addTerrainTile(va, art_, bg_, {x, y}, {x * static_cast<float>(kTile) - std::round(ox), y * static_cast<float>(kTile) - std::round(oy)},
                               time_);
        for (const CitySite& c : bgCities_) {
            const sf::Vector2f at{c.pos.x * static_cast<float>(kTile) - std::round(ox), c.pos.y * static_cast<float>(kTile) - std::round(oy)};
            addQuad(va, at, {static_cast<float>(kTile), static_cast<float>(kTile)}, art_.city(c.size, -1));
        }
        t.clear(sf::Color::Black);
        t.draw(va, &art_.atlas);
        ui_.rect({{0, 0}, size}, sf::Color(0, 0, 0, 110));
    }

    ui_.text("IRONMARCH", W / 2.f, 26.f, 52, sf::Color(255, 214, 90), Align::Center, true, 3.f);
    ui_.text("Claim the cities. Build the army. Hold the land.", W / 2.f, 90.f, 14, sf::Color(235, 235, 235), Align::Center, false, 1.f);

    if (panel_ == Panel::Main) {
        const sf::FloatRect cr = ui_.window({{W / 2.f - 130.f, 124.f}, {260.f, 222.f}}, "Main Menu");
        float y = cr.position.y + 8.f;
        auto item = [&](const std::string& label, bool en = true) {
            const bool r = ui_.button({{cr.position.x + 12.f, y}, {cr.size.x - 24.f, 28.f}}, label, en);
            y += 36.f;
            return r;
        };
        if (item("New Game")) {
            panel_ = Panel::NewGame;
            nameFocus_ = true;
            snd_.play(Sfx::Click, 40.f);
        }
        if (item("Continue last game", fileExists(savePath("autosave")))) act = Action::Continue;
        if (item("Load saved game", fileExists(savePath("quicksave")))) act = Action::LoadQuick;
        if (item("Hall of Fame")) showHallOfFame();
        if (item("Quit")) act = Action::Quit;
        if (in.hit(K::Escape)) act = Action::Quit;
    } else if (panel_ == Panel::NewGame) {
        bool close = false;
        const sf::FloatRect cr = ui_.window({{W / 2.f - 230.f, 116.f}, {460.f, 300.f}}, "New Game", &close);
        const float lx = cr.position.x + 10.f;
        const float fx = cr.position.x + 150.f;
        float y = cr.position.y + 8.f;
        auto label = [&](const std::string& s) { ui_.text(s, lx, y + 2.f, 12, pal::Text, Align::Left, true); };
        auto choice = [&](float x, float w, const std::string& s, bool on) { return ui_.button({{x, y}, {w, 20.f}}, s, true, on); };

        label("Your name:");
        const sf::FloatRect nameBox{{fx, y}, {200.f, 20.f}};
        ui_.sunken(nameBox, sf::Color::White);
        if (ui_.clicked(nameBox)) nameFocus_ = true;
        const bool caret = nameFocus_ && std::fmod(time_, 1.f) < 0.55f;
        ui_.text(name_ + (caret ? "|" : ""), fx + 4.f, y + 2.f, 12);
        if (nameFocus_) {
            for (char32_t ch : in.text)
                if (ch >= 32 && ch < 127 && name_.size() < 20) name_.push_back(static_cast<char>(ch));
            if (in.hit(K::Backspace) && !name_.empty()) name_.pop_back();
        }
        y += 30.f;

        label("Your colour:");
        for (int c = 0; c < kMaxPlayers; ++c) {
            const sf::FloatRect r{{fx + static_cast<float>(c) * 30.f, y}, {26.f, 20.f}};
            ui_.bevel(r, c != color_);
            ui_.rect({{r.position.x + 4.f, r.position.y + 4.f}, {18.f, 12.f}}, kPlayerColors[c]);
            if (ui_.hover(r)) ui_.tooltip(std::string(kColorNames[c]) + ": play as the " + empireName(c));
            if (ui_.clicked(r)) color_ = c;
        }
        y += 30.f;

        label("Map size:");
        for (int i = 0; i < 3; ++i)
            if (choice(fx + static_cast<float>(i) * 78.f, 74.f, kMapSizes[i], mapSize_ == i)) mapSize_ = i;
        y += 30.f;

        label("Rival empires:");
        if (ui_.button({{fx, y}, {22.f, 20.f}}, "-", rivals_ > 1)) --rivals_;
        ui_.sunken({{fx + 26.f, y}, {40.f, 20.f}});
        ui_.text(std::to_string(rivals_), fx + 46.f, y + 2.f, 12, pal::Text, Align::Center, true);
        if (ui_.button({{fx + 70.f, y}, {22.f, 20.f}}, "+", humans_ + rivals_ < 6)) ++rivals_;
        ui_.text("computer players", fx + 100.f, y + 2.f, 12, pal::Grey);
        y += 30.f;

        label("Players at this PC:");
        if (ui_.button({{fx, y}, {22.f, 20.f}}, "-", humans_ > 1)) --humans_;
        ui_.sunken({{fx + 26.f, y}, {40.f, 20.f}});
        ui_.text(std::to_string(humans_), fx + 46.f, y + 2.f, 12, pal::Text, Align::Center, true);
        if (ui_.button({{fx + 70.f, y}, {22.f, 20.f}}, "+", humans_ < 4 && humans_ + rivals_ < 6)) ++humans_;
        ui_.text(humans_ > 1 ? "take turns (hotseat)" : "just you", fx + 100.f, y + 2.f, 12, pal::Grey);
        y += 30.f;

        label("Difficulty:");
        for (int i = 0; i < 3; ++i)
            if (choice(fx + static_cast<float>(i) * 78.f, 74.f, kDiffs[i], diff_ == i)) diff_ = i;
        y += 30.f;

        label("Turn limit:");
        for (int i = 0; i < 4; ++i)
            if (choice(fx + static_cast<float>(i) * 58.f, 54.f, kLimits[i], limit_ == i)) limit_ = i;
        y += 30.f;

        const float by = cr.position.y + cr.size.y - 30.f;
        if (ui_.button({{cr.position.x + 10.f, by}, {100.f, 26.f}}, "Back") || in.hit(K::Escape)) close = true;
        if (ui_.button({{cr.position.x + cr.size.x - 150.f, by}, {140.f, 26.f}}, "Start the game!") || in.hit(K::Enter))
            act = Action::NewGame;
        if (close) panel_ = Panel::Main;
    } else {
        bool close = false;
        const sf::FloatRect cr = ui_.window({{W / 2.f - 300.f, 116.f}, {600.f, std::min(H - 130.f, 360.f)}}, "Hall of Fame", &close);
        const float cols[] = {8.f, 34.f, 84.f, 204.f, 334.f, 404.f, 444.f};
        const char* heads[] = {"#", "Score", "Leader", "Empire", "Result", "Turn", "Date / game"};
        for (int i = 0; i < 7; ++i) ui_.text(heads[i], cr.position.x + cols[i], cr.position.y + 2.f, 11, pal::Text, Align::Left, true);
        float y = cr.position.y + 18.f;
        int rank = 1;
        for (const HofEntry& e : hof_) {
            if (y > cr.position.y + cr.size.y - 44.f) break;
            const std::string vals[] = {std::to_string(rank), std::to_string(e.score), e.name, e.empire, e.outcome,
                                        std::to_string(e.turn), e.date};
            for (int i = 0; i < 7; ++i)
                ui_.text(vals[i], cr.position.x + cols[i], y, 12, e.outcome == "Victory" ? pal::Good : pal::Text, Align::Left,
                         i == 1);
            if (ui_.hover({{cr.position.x, y}, {cr.size.x, 15.f}})) ui_.tooltip(e.details);
            y += 15.f;
            ++rank;
        }
        if (hof_.empty())
            ui_.text("No games finished yet. Finish a game to earn your place here.", cr.position.x + 8.f, y, 12, pal::Grey);
        if (ui_.button({{cr.position.x + cr.size.x - 90.f, cr.position.y + cr.size.y - 26.f}, {84.f, 22.f}}, "Back") ||
            in.hit(K::Escape))
            close = true;
        if (close) panel_ = Panel::Main;
    }

    if (!message_.empty()) {
        const float w = ui_.textWidth(message_, 12, true) + 20.f;
        ui_.rect({{W / 2.f - w / 2.f, H - 60.f}, {w, 22.f}}, sf::Color(0, 0, 0, 200));
        ui_.text(message_, W / 2.f, H - 57.f, 12, sf::Color(255, 220, 140), Align::Center, true);
    }
    ui_.text("v0.2  -  an original turn-based strategy game  -  F10 UI size, F11 fullscreen", W / 2.f, H - 20.f, 11,
             sf::Color(220, 220, 220), Align::Center, false, 1.f);
    ui_.end();
    return act;
}

}  // namespace im
