#include "app/App.hpp"

#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "ai/ComputerPlayer.hpp"
#include "app/Args.hpp"
#include "game/Game.hpp"
#include "save/MapFile.hpp"
#include "save/Paths.hpp"
#include "save/Save.hpp"
#include "ui/Art.hpp"
#include "ui/GameScreen.hpp"
#include "ui/MenuScreen.hpp"
#include "ui/Sound.hpp"
#include "ui/Ui.hpp"

namespace im {

namespace {

class App {
public:
    explicit App(const Args& a) : args_(a) {}

    int run() {
        if (!ui_.init(assetDir())) {
            std::fprintf(stderr, "Could not load fonts from %s\n", assetDir().c_str());
            return 1;
        }
        if (!art_.build()) {
            std::fprintf(stderr, "Could not build the sprite atlas\n");
            return 1;
        }
        snd_.init(!args_.mute);
        if (args_.scale > 0.f) {
            scale_ = args_.scale;
            userScale_ = true;
        }
        const sf::VideoMode desk = sf::VideoMode::getDesktopMode();
        windowSize_ = {static_cast<unsigned>(static_cast<float>(desk.size.x) * 0.88f),
                       static_cast<unsigned>(static_cast<float>(desk.size.y) * 0.88f)};
        createWindow(false);
        menu_ = std::make_unique<MenuScreen>(ui_, art_, snd_);

        sf::Clock clock;
        while (window_.isOpen()) {
            in_.beginFrame();
            pollEvents();
            if (!window_.isOpen()) break;
            const float dt = std::min(clock.restart().asSeconds(), 0.1f);
            ui_.scale = scale_;
            window_.clear(sf::Color::Black);
            if (game_) handleGameAction(game_->frame(window_, in_, dt));
            else handleMenuAction(menu_->frame(window_, in_, dt));
            updateCursor();
            window_.display();
            if (starting_ && --starting_ == 0) startGame();
        }
        return 0;
    }

private:
    Args args_;
    sf::RenderWindow window_;
    Ui ui_;
    Art art_;
    Sound snd_;
    Input in_;
    std::optional<sf::Cursor> crossCursor_, arrowCursor_;
    bool crossOn_ = false;
    std::unique_ptr<MenuScreen> menu_;
    std::unique_ptr<GameScreen> game_;
    float scale_ = 2.f;
    bool userScale_ = false;
    bool fullscreen_ = false;
    sf::Vector2u windowSize_;
    int starting_ = 0;  // frames until the new game is made (so the "please wait" shows first)
    GameSettings next_;

    // Crosshair pointer while a unit is aiming over the map.
    void updateCursor() {
        const bool cross = game_ && game_->wantsCrosshair();
        if (cross == crossOn_) return;
        crossOn_ = cross;
        if (!crossCursor_) crossCursor_ = sf::Cursor::createFromSystem(sf::Cursor::Type::Cross);
        if (!arrowCursor_) arrowCursor_ = sf::Cursor::createFromSystem(sf::Cursor::Type::Arrow);
        if (cross && crossCursor_) window_.setMouseCursor(*crossCursor_);
        else if (!cross && arrowCursor_) window_.setMouseCursor(*arrowCursor_);
    }

    void createWindow(bool fullscreen) {
        crossOn_ = false;
        fullscreen_ = fullscreen;
        if (fullscreen) window_.create(sf::VideoMode::getDesktopMode(), "Ironmarch", sf::State::Fullscreen);
        else window_.create(sf::VideoMode(windowSize_), "Ironmarch", sf::Style::Default);
        window_.setFramerateLimit(60);
        window_.setKeyRepeatEnabled(true);
        const sf::Image icon = art_.appIcon();
        window_.setIcon(icon.getSize(), icon.getPixelsPtr());
        fitScale(window_.getSize());
    }

    void fitScale(sf::Vector2u size) {
        if (!userScale_) scale_ = autoScale(size);
        // Never let the layout drop below 800x450 UI units: the dialogs need that much room.
        while (scale_ > 1.f && (static_cast<float>(size.x) / scale_ < 800.f || static_cast<float>(size.y) / scale_ < 450.f)) scale_ -= 0.5f;
        scale_ = std::max(1.f, scale_);
        ui_.scale = scale_;
    }

    sf::Vector2f toUi(sf::Vector2i p) const { return {static_cast<float>(p.x) / scale_, static_cast<float>(p.y) / scale_}; }

    static int buttonIndex(sf::Mouse::Button b) {
        if (b == sf::Mouse::Button::Left) return 0;
        if (b == sf::Mouse::Button::Right) return 1;
        if (b == sf::Mouse::Button::Middle) return 2;
        return -1;
    }

    void pollEvents() {
        while (const std::optional ev = window_.pollEvent()) {
            if (ev->is<sf::Event::Closed>()) {
                window_.close();
            } else if (const auto* r = ev->getIf<sf::Event::Resized>()) {
                if (!fullscreen_) windowSize_ = r->size;
                fitScale(r->size);
            } else if (const auto* k = ev->getIf<sf::Event::KeyPressed>()) {
                in_.shift = k->shift;
                in_.ctrl = k->control;
                const int ki = static_cast<int>(k->code);
                if (ki >= 0 && ki < 256) in_.held[static_cast<size_t>(ki)] = true;
                if (k->code == sf::Keyboard::Key::F10) {
                    // Cycle the UI size in half steps, as far as the window allows.
                    const sf::Vector2u ws = window_.getSize();
                    const float maxScale =
                        std::max(1.f, std::floor(std::min(static_cast<float>(ws.x) / 800.f, static_cast<float>(ws.y) / 450.f) * 2.f) / 2.f);
                    scale_ = scale_ + 0.5f > maxScale + 0.01f ? 1.f : scale_ + 0.5f;
                    userScale_ = true;
                    fitScale(ws);
                } else if (k->code == sf::Keyboard::Key::F11) {
                    createWindow(!fullscreen_);
                } else {
                    in_.keys.push_back(k->code);
                }
            } else if (const auto* k = ev->getIf<sf::Event::KeyReleased>()) {
                in_.shift = k->shift;
                in_.ctrl = k->control;
                const int ki = static_cast<int>(k->code);
                if (ki >= 0 && ki < 256) in_.held[static_cast<size_t>(ki)] = false;
            } else if (const auto* m = ev->getIf<sf::Event::MouseButtonPressed>()) {
                const int b = buttonIndex(m->button);
                if (b >= 0) {
                    in_.mouse = toUi(m->position);
                    in_.down[static_cast<size_t>(b)] = true;
                    in_.pressed[static_cast<size_t>(b)] = true;
                    in_.pressPos[static_cast<size_t>(b)] = in_.mouse;
                }
            } else if (const auto* m = ev->getIf<sf::Event::MouseButtonReleased>()) {
                const int b = buttonIndex(m->button);
                if (b >= 0) {
                    in_.mouse = toUi(m->position);
                    in_.down[static_cast<size_t>(b)] = false;
                    in_.released[static_cast<size_t>(b)] = true;
                }
            } else if (const auto* m = ev->getIf<sf::Event::MouseMoved>()) {
                in_.mouse = toUi(m->position);
            } else if (const auto* w = ev->getIf<sf::Event::MouseWheelScrolled>()) {
                in_.wheel += w->delta;
            } else if (const auto* te = ev->getIf<sf::Event::TextEntered>()) {
                in_.text.push_back(te->unicode);
            } else if (ev->is<sf::Event::MouseLeft>()) {
                // (Not while a button is held: the map may be being dragged past the edge.)
                if (in_.down == decltype(in_.down){}) in_.mouse = {-1000.f, -1000.f};
            } else if (ev->is<sf::Event::FocusLost>()) {
                in_.held = {};
                in_.down = {};
            }
        }
    }

    bool loadGame(const std::string& slot) {
        if (!fileExists(savePath(slot))) {
            if (game_) game_->setStatus("There is no saved game yet.");
            else if (menu_) menu_->setMessage("There is no saved game yet.");
            return false;
        }
        auto g = std::make_unique<Game>();
        std::string err;
        if (!loadFromFile(*g, savePath(slot), &err)) {
            if (game_) game_->setStatus("Could not load the game: " + err);
            else if (menu_) menu_->setMessage("Could not load the game: " + err);
            return false;
        }
        game_ = std::make_unique<GameScreen>(ui_, art_, snd_, std::move(g));
        game_->setStatus("Game loaded.");
        return true;
    }

    void startGame() {
        if (!menu_ || game_) return;
        MapData data;
        std::string note = "Click where your base should stand.";
        if (const std::string file = menu_->mapFile(); !file.empty()) {
            std::string why;
            if (!loadMapFile(data, file, &why)) {
                menu_->setMessage("Cannot use this map: " + why);
                return;
            }
        } else {
            if (!generateMap(data, next_.mapW, next_.mapH, next_.seed)) {
                menu_->setMessage("Could not make a map. Please try again.");
                return;
            }
            if (menu_->keepMap()) {
                const std::string path = newMapPath(data.name, data.map.w, data.map.h);
                note = saveMapFile(data, path) ? "Map saved as maps/" + std::filesystem::path(path).filename().string() + ". " + note
                                               : "The map could not be saved to " + mapsDir() + ". " + note;
            }
        }
        auto g = std::make_unique<Game>();
        if (!g->newGame(next_, data)) {
            menu_->setMessage("This map has no room for two empires.");
            return;
        }
        menu_->setMessage("");
        game_ = std::make_unique<GameScreen>(ui_, art_, snd_, std::move(g));
        game_->setStatus(note);
        snd_.play(Sfx::Found, 50.f);
    }

    void handleMenuAction(MenuScreen::Action a) {
        switch (a) {
            case MenuScreen::Action::NewGame: {
                if (starting_) break;
                next_ = menu_->settings();
                starting_ = 2;
                menu_->setMessage(menu_->mapFile().empty() ? "Making a map of " + std::to_string(next_.mapW) + " x " + std::to_string(next_.mapH) + " tiles..."
                                                           : "Loading the map...");
                break;
            }
            case MenuScreen::Action::Continue: loadGame("autosave"); break;
            case MenuScreen::Action::LoadQuick: loadGame("quicksave"); break;
            case MenuScreen::Action::Quit: window_.close(); break;
            default: break;
        }
    }

    void handleGameAction(GameScreen::Action a) {
        switch (a) {
            case GameScreen::Action::ToMenu:
                game_.reset();
                menu_ = std::make_unique<MenuScreen>(ui_, art_, snd_);
                break;
            case GameScreen::Action::Quit: window_.close(); break;
            case GameScreen::Action::LoadQuick: loadGame("quicksave"); break;
            default: break;
        }
    }
};

}  // namespace

int runApp(const Args& args) {
    App app(args);
    return app.run();
}

}  // namespace im
