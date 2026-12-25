#pragma once
// A tiny immediate-mode UI drawn in the grey, bevelled style of 90s Windows apps.

#include <SFML/Graphics.hpp>
#include <array>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace im {

struct Input {
    sf::Vector2f mouse{-1000.f, -1000.f};
    std::array<bool, 3> down{};
    std::array<bool, 3> pressed{};
    std::array<bool, 3> released{};
    std::array<sf::Vector2f, 3> pressPos{};
    float wheel = 0.f;
    std::vector<sf::Keyboard::Key> keys;  // pressed this frame (with key repeat)
    std::array<bool, 256> held{};
    bool shift = false;
    bool ctrl = false;
    std::u32string text;

    void beginFrame() {
        pressed = {};
        released = {};
        wheel = 0.f;
        keys.clear();
        text.clear();
    }
    bool hit(sf::Keyboard::Key k) const {
        for (auto key : keys)
            if (key == k) return true;
        return false;
    }
    bool isHeld(sf::Keyboard::Key k) const {
        const int i = static_cast<int>(k);
        return i >= 0 && i < 256 && held[static_cast<size_t>(i)];
    }
};

namespace pal {
inline const sf::Color Face{192, 192, 192};
inline const sf::Color Light{255, 255, 255};
inline const sf::Color Hi{223, 223, 223};
inline const sf::Color Shadow{128, 128, 128};
inline const sf::Color Dark{0, 0, 0};
inline const sf::Color Text{0, 0, 0};
inline const sf::Color Grey{128, 128, 128};
inline const sf::Color Title1{0, 0, 128};
inline const sf::Color Title2{16, 132, 208};
inline const sf::Color Select{0, 0, 128};
inline const sf::Color Good{0, 110, 0};
inline const sf::Color Bad{170, 0, 0};
inline const sf::Color Tip{255, 255, 225};
}  // namespace pal

enum class Align { Left, Center, Right };

// The UI scale that suits a window of `px` pixels: 2 screen pixels per UI pixel when an 800x450
// layout fits at that size, else 1.
float autoScale(sf::Vector2u px);

class Ui {
public:
    bool init(const std::string& assetDir);
    void begin(sf::RenderTarget& t, Input& in);
    void end();

    void rect(sf::FloatRect r, sf::Color c);
    void frame(sf::FloatRect r, sf::Color c, float th = 1.f);
    void bevel(sf::FloatRect r, bool raised, sf::Color face = pal::Face);
    void sunken(sf::FloatRect r, sf::Color face = sf::Color::White);
    void groupBox(sf::FloatRect r, const std::string& title);
    void gradient(sf::FloatRect r, sf::Color left, sf::Color right);
    float text(const std::string& s, float x, float y, unsigned size = 12, sf::Color c = pal::Text, Align a = Align::Left,
               bool bold = false, float outline = 0.f);
    float textWidth(const std::string& s, unsigned size = 12, bool bold = false);
    // Measuring text is slow, so the lines are remembered: windows ask for them again every frame.
    std::vector<std::string> wrap(const std::string& s, float width, unsigned size = 12);
    void sprite(const sf::Texture& tex, sf::IntRect src, sf::Vector2f pos, float scale = 1.f, sf::Color tint = sf::Color::White);

    bool hover(sf::FloatRect r) const;
    bool clicked(sf::FloatRect r, int button = 0) const;
    bool button(sf::FloatRect r, const std::string& label, bool enabled = true, bool latched = false);
    // Win95-style vertical scroll bar for `total` rows shown `visible` at a time; `first` is the
    // first row shown. The arrows step one row; pressing the track moves the thumb there and drags it.
    void scrollbar(sf::FloatRect r, int total, int visible, int& first);
    sf::FloatRect window(sf::FloatRect r, const std::string& title, bool* closeClicked = nullptr);
    void progress(sf::FloatRect r, float frac, sf::Color c);
    void tooltip(const std::string& s);

    // Size of the screen in UI units (pixels divided by `scale`), and the view that maps UI units to pixels.
    sf::Vector2f size() const;
    sf::View view() const;

    // Buttons drawn this frame (label, rect, enabled), so tests can press them by name.
    struct ButtonInfo {
        std::string label;
        sf::FloatRect rect;
        bool enabled;
    };
    std::vector<ButtonInfo> buttons;
    bool enabled = true;  // false while a modal dialog covers this widget layer
    float scale = 1.f;    // screen pixels per UI unit (the chunky 90s look uses 2)
    sf::RenderTarget* target = nullptr;
    Input* in = nullptr;
    sf::Font font;
    sf::Font fontBold;

private:
    std::map<std::tuple<std::string, float, unsigned, float>, std::vector<std::string>> wrapped_;  // by text, width, size, scale
    std::unique_ptr<sf::Text> txt_;
    sf::RectangleShape shape_;
    std::string tip_;
};

}  // namespace im
