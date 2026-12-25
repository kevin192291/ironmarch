#include "ui/map/MapView.hpp"

#include <algorithm>
#include <cmath>
#include <map>

#include "ui/GameScreen.hpp"
#include "ui/GameScreenShared.hpp"
#include "ui/MapRender.hpp"
#include "ui/animations/AnimationPlayer.hpp"
#include "ui/modes/MapMode.hpp"

namespace im {

using namespace screen;

MapView::MapView(GameScreen& screen) : ScreenPart(screen), canvas_(art_, screen.camera(), ui_.fontBold) {}

void MapView::draw(sf::FloatRect area) {
    ui_.rect(area, sf::Color(24, 52, 104));
    const bool mouseHere = ui_.enabled && ui_.hover(area) && isOnMap(input().mouse);
    screen_.setHover(mouseHere ? screen_.camera().tileAt(input().mouse) : kNoPos);
    if (!canvas_.begin()) return;
    drawWorld();
    canvas_.end();
    // The map is drawn in screen pixels, not UI units, so it stays sharp.
    sf::RenderTarget& target = screen_.target();
    target.setView(sf::View(sf::FloatRect({0.f, 0.f}, sf::Vector2f(target.getSize()))));
    canvas_.copyTo(target);
    target.setView(ui_.view());
    drawZoomButtons(area);
    updateHint();
    if (ui_.enabled && screen_.hover() != kNoPos) handleClicks(area);
}

void MapView::drawWorld() {
    drawTerrain();
    Batch things;
    drawMines(things);
    drawCities(things);
    canvas_.draw(things);

    Batch ranges, aim;
    drawRanges(ranges, aim);
    canvas_.draw(ranges);

    // What is playing now: one animation, or a whole salvo of shells.
    const Live live = screen_.animations().live();
    Batch under, over;
    for (const Animation* a : live) {
        if (a->player() < 0) continue;
        a->drawBelowUnits(canvas_, under);
        a->drawFrames(canvas_, over);
    }
    canvas_.draw(under);

    Units units;
    collectUnits(units, live);
    addSelectionCorners(units);
    if (canvas_.showsDetail()) addMineIcons(units.pictures);
    addBadges(units);
    canvas_.draw(units.pictures);

    for (const Animation* a : live) a->drawAboveUnits(canvas_, over);
    canvas_.draw(over);
    canvas_.draw(aim);
    Batch explosions;
    screen_.animations().drawExplosions(explosions);
    canvas_.draw(explosions);
    drawLabels(units);
}

sf::Color MapView::ownerColor(int owner) const { return kPlayerColors[game().player(owner).color]; }

// ---------------------------------------------------------------- the land

void MapView::drawTerrain() {
    const MapCamera& cam = screen_.camera();
    if (cam.showsDetail()) {
        // Building thousands of tiles takes time, so they are kept while the view and the waves stay the same.
        const P lo = cam.firstTile(), hi = cam.lastTile();
        const std::array<int, 5> key{lo.x, lo.y, hi.x, hi.y, static_cast<int>(time() * 1.5f)};
        if (key != terrainFor_ || terrain_.getVertexCount() == 0 || game().placing) {
            terrainFor_ = key;
            terrain_.clear();
            for (int y = lo.y; y <= hi.y; ++y)
                for (int x = lo.x; x <= hi.x; ++x) addTerrainTile(terrain_, art_, game().map, {x, y}, at({x, y}), time());
        }
        canvas_.draw(terrain_);
        return;
    }
    if (!overview_) buildOverview();
    if (!overview_) return;
    sf::Sprite all(*overview_);
    all.setScale({kT, kT});
    canvas_.draw(all);
}

void MapView::buildOverview() {
    const Map& m = game().map;
    sf::Image img({static_cast<unsigned>(m.w), static_cast<unsigned>(m.h)});
    for (int y = 0; y < m.h; ++y)
        for (int x = 0; x < m.w; ++x) {
            const Tile& t = m.at({x, y});
            sf::Color c = kOcean;
            switch (t.terrain) {
                case Terrain::Plains: c = {92, 146, 58}; break;
                case Terrain::Forest: c = {44, 96, 40}; break;
                case Terrain::Hills: c = {142, 130, 74}; break;
                case Terrain::Mountains: c = {126, 118, 112}; break;
                case Terrain::Desert: c = {214, 188, 120}; break;
                case Terrain::Swamp: c = {84, 104, 74}; break;
                case Terrain::Snow: c = {228, 234, 240}; break;
                default: break;
            }
            c = art_.mapColor(t.terrain, c);
            if (t.road) c = art_.hasSet() ? sf::Color(136, 136, 136) : sf::Color(176, 152, 104);
            img.setPixel({static_cast<unsigned>(x), static_cast<unsigned>(y)}, c);
        }
    overview_ = std::make_unique<sf::Texture>();
    if (!overview_->loadFromImage(img)) {
        overview_.reset();
        return;
    }
    overview_->setSmooth(true);
    (void)overview_->generateMipmap();  // shrinks cleanly when a pixel covers several tiles
}

void MapView::drawMines(Batch& batch) const {
    for (const Mine& m : game().mines) {
        if (!screen_.camera().inView(m.pos)) continue;
        if (canvas_.showsDetail()) {
            addQuad(batch, at(m.pos), {kT, kT}, art_.mine(m.kind, m.open));
            continue;
        }
        const float px = canvas_.pixel();
        const Unit* truck = game().truckAt(m);
        const float d = std::max(kT, px * (truck ? 5.f : 3.f));
        if (truck)  // framed in the colour of whoever works it
            canvas_.fill(batch, {tileCenter(m.pos) - sf::Vector2f{d / 2.f + 2.f * px, d / 2.f + 2.f * px}, {d + 4.f * px, d + 4.f * px}}, ownerColor(truck->owner()));
        const sf::Color kDots[] = {{255, 206, 40}, {30, 30, 34}, {128, 78, 36}};
        canvas_.fill(batch, {tileCenter(m.pos) - sf::Vector2f{d / 2.f, d / 2.f}, {d, d}}, kDots[static_cast<int>(m.kind)]);
    }
}

void MapView::drawCities(Batch& batch) const {
    const float px = canvas_.pixel();
    for (const City& c : game().cities) {
        if (!screen_.camera().inView(c.pos())) continue;
        const int owner = screen_.animations().ownerOf(c);
        if (!canvas_.showsDetail()) {
            // A dot, larger for the player's own and for capitals.
            const float d = std::max(kT, px * (owner < 0 ? 3.f : c.isCapital() ? 9.f : owner == viewer() ? 7.f : 5.f));
            const sf::Vector2f m = tileCenter(c.pos());
            if (owner >= 0)
                canvas_.fill(batch, {m - sf::Vector2f{d / 2.f + px, d / 2.f + px}, {d + 2.f * px, d + 2.f * px}}, owner == viewer() ? sf::Color::White : sf::Color::Black);
            canvas_.fill(batch, {m - sf::Vector2f{d / 2.f, d / 2.f}, {d, d}}, owner < 0 ? kNeutralColor : ownerColor(owner));
            continue;
        }
        const int color = owner < 0 ? -1 : game().player(owner).color;
        addCity(batch, art_, game().map, c.pos(), c.size(), color, at(c.pos()), kT / static_cast<float>(kTile));
        if (c.has(B_Bunker)) addQuad(batch, at(c.pos()), {kT, kT}, art_.bunker());
        if (c.isCapital() && !art_.hasSet()) addQuad(batch, at(c.pos()) + sf::Vector2f{1.f, 1.f}, {10.f, 10.f}, art_.icon(Icon::Star));
    }
}

void MapView::drawRanges(Batch& below, Batch& above) {
    MapMode& mode = screen_.mode();
    if (selected() && canCommand()) mode.drawRanges(canvas_, below, above);
    if (screen_.hover() != kNoPos && !screen_.dialogOpen() && mode.framesHoveredTile())
        canvas_.frameTile(below, screen_.hover(), sf::Color(255, 255, 255, 190), 1.f);
    if (screen_.pingTile() != kNoPos && std::fmod(screen_.pingTime(), 0.4f) < 0.25f)
        canvas_.frameTile(below, screen_.pingTile(), sf::Color(255, 240, 80), 2.f);
}

// ---------------------------------------------------------------- units

void MapView::collectUnits(Units& units, const Live& live) const {
    const Game& g = game();
    const AnimationPlayer& anims = screen_.animations();
    const MapCamera& cam = screen_.camera();
    // Units sharing a tile (a city garrison) are drawn as one piece with a count badge.
    std::map<int, std::vector<const Unit*>> stacks;
    std::vector<const Unit*> moving;
    // (Some way beyond the edges too: units may be walking in or out.)
    for (const Unit* u : g.units.inBox(cam.firstTile() - P{16, 16}, cam.lastTile() + P{16, 16})) {
        if (anims.isGhost(u->id()) || !g.canSee(viewer(), *u)) continue;
        P tile = u->pos();
        sf::Vector2f pos;
        bool playing = false;
        if (anims.isUnderWay(u->id(), pos, tile, playing) && playing) {
            moving.push_back(u);
            continue;
        }
        // Aircraft over a tile are a piece of their own, drawn above whoever is on the ground,
        // except inside their own city.
        const City* c = g.cityAt(tile);
        if (!canvas_.showsDetail() && c) continue;  // the overview shows the city
        const bool flying = u->isAir() && !(c && c->owner() == u->owner());
        stacks[g.map.index(tile) * 2 + (flying ? 1 : 0)].push_back(u);
    }
    // Who is on top: the selected unit, then one in a fight, then whoever holds the tile.
    const auto rank = [&](const Unit* u) {
        if (u->id() == screen_.selectedId() && selected()) return 1 << 30;
        for (const Animation* a : live)
            if (a->isFight(u->id())) return 1 << 29;
        return u->holdStrength() + (u->isAir() ? 0 : 1000);  // ground units hold the tile
    };
    for (const auto& [slot, list] : stacks) {
        const Unit* top = list.front();
        for (const Unit* u : list)
            if (rank(u) > rank(top)) top = u;
        const float lift = slot % 2 && stacks.count(slot - 1) ? 9.f : 0.f;
        if (list.size() == 1 && isAtWork(*top, live)) addTruckBadge(units, *top);
        else addUnit(units, *top, live, lift);
        if (list.size() > 1 && canvas_.showsDetail())
            units.stacks.push_back({at(g.map.pos(slot / 2)) - sf::Vector2f{0.f, lift}, static_cast<int>(list.size())});
    }
    for (const Unit* u : moving) addUnit(units, *u, live);
    for (const Unit* u : anims.ghosts()) addUnit(units, *u, live);
}

void MapView::addUnitDot(Batch& batch, const Unit& u) const {
    // The overview: a dot in the owner's colour, framed when selected.
    const float px = canvas_.pixel();
    const float d = std::max(kT * 0.7f, 4.f * px);
    const sf::Vector2f m = tileCenter(u.pos());
    canvas_.fill(batch, {m - sf::Vector2f{d / 2.f + px, d / 2.f + px}, {d + 2.f * px, d + 2.f * px}}, sf::Color(0, 0, 0, 170));
    canvas_.fill(batch, {m - sf::Vector2f{d / 2.f, d / 2.f}, {d, d}}, ownerColor(u.owner()));
    if (selected() && u.id() == screen_.selectedId()) canvas_.frameTile(batch, u.pos(), sf::Color(255, 230, 60), 2.f);
}

void MapView::addUnit(Units& units, const Unit& u, const Live& live, float lift) const {
    if (!canvas_.showsDetail()) {
        addUnitDot(units.pictures, u);
        return;
    }
    const AnimationPlayer& anims = screen_.animations();
    sf::Vector2f pos = at(u.pos());
    P tile;
    bool playing = false;
    anims.isUnderWay(u.id(), pos, tile, playing);
    for (const Animation* a : live) a->nudge(u.id(), pos);
    pos.y -= lift;
    if (selected() && u.id() == screen_.selectedId()) {
        pos.y -= std::abs(std::sin(time() * 6.f)) * 2.f;  // it hops
        units.selectedPos = pos;
        units.hasSelected = true;
    }
    sf::Color tint = sf::Color::White;
    if (u.owner() == game().current && humanTurn() && u.isDone()) tint = sf::Color(120, 120, 120);
    if (u.isStealth()) tint.a = 190;  // your own stealth aircraft look faint
    const sf::Color team = ownerColor(u.owner());
    const auto shade = [&](uint8_t a, uint8_t b) { return static_cast<uint8_t>(a * b / 255); };
    const sf::Color bar(shade(team.r, tint.r), shade(team.g, tint.g), shade(team.b, tint.b), team.a);
    canvas_.fill(units.pictures, {pos + sf::Vector2f{3.f, 26.f}, {26.f, 6.f}}, sf::Color(0, 0, 0, 200));
    canvas_.fill(units.pictures, {pos + sf::Vector2f{4.f, 27.f}, {24.f, 4.f}}, bar);
    const sf::IntRect src = art_.unit(u.type(), game().player(u.owner()).color);
    if (anims.facesLeft(u)) addQuad(units.pictures, pos + sf::Vector2f{kT, 0.f}, {-kT, kT}, src, tint);
    else addQuad(units.pictures, pos, {kT, kT}, src, tint);
    if (const int hp = anims.hpOf(u); hp < kMaxHp) units.hurt.push_back({pos, hp});
}

void MapView::addSelectionCorners(Units& units) const {
    const sf::Vector2f* pos = units.selected();
    if (!pos) return;
    const float pulse = 0.5f + 0.5f * std::sin(time() * 7.f);
    const sf::Color c(255, 230, 60, static_cast<uint8_t>(150 + 105 * pulse));
    constexpr float kLength = 8.f;
    // Two short bars at each corner, one pixel outside the unit's tile.
    for (int right = 0; right < 2; ++right)
        for (int bottom = 0; bottom < 2; ++bottom) {
            const sf::Vector2f out{right ? 1.f : -1.f, bottom ? 1.f : -1.f};
            const sf::Vector2f across{right ? kT - kLength : 0.f, bottom ? kT - 2.f : 0.f};
            const sf::Vector2f down{right ? kT - 2.f : 0.f, bottom ? kT - kLength : 0.f};
            canvas_.fill(units.pictures, {*pos + across + out, {kLength, 2.f}}, c);
            canvas_.fill(units.pictures, {*pos + down + out, {2.f, kLength}}, c);
        }
}

bool MapView::isAtWork(const Unit& u, const Live& live) const {
    if (!game().workedMine(u) || (selected() && u.id() == screen_.selectedId())) return false;
    return std::none_of(live.begin(), live.end(), [&](const Animation* a) { return a->isFight(u.id()); });
}

void MapView::addTruckBadge(Units& units, const Unit& u) const {
    if (!canvas_.showsDetail()) return;  // the mine's dot has its owner's colour
    constexpr float kSide = 18.f;
    // Over the edge a little, as the other icons are: the less of the mine they hide the better.
    const sf::Vector2f pos = at(u.pos()) + sf::Vector2f{kT - kSide + 6.f, kT - kSide + 5.f};
    canvas_.fill(units.pictures, {pos, {kSide, kSide}}, sf::Color(0, 0, 0, 230));
    canvas_.fill(units.pictures, {pos + sf::Vector2f{1.f, 1.f}, {kSide - 2.f, kSide - 2.f}}, ownerColor(u.owner()));
    canvas_.fill(units.pictures, {pos + sf::Vector2f{2.f, 2.f}, {kSide - 4.f, kSide - 4.f}}, sf::Color(222, 216, 190));
    addQuad(units.pictures, pos + sf::Vector2f{1.f, 0.f}, {kSide - 2.f, kSide - 2.f}, art_.unit(u.type(), game().player(u.owner()).color));
    if (const int hp = screen_.animations().hpOf(u); hp < kMaxHp) units.hurt.push_back({at(u.pos()) - sf::Vector2f{0.f, kSide - 12.f}, hp});
}

void MapView::addMineIcons(Batch& batch) const {
    for (const Mine& m : game().mines) {
        if (!m.open || !screen_.camera().inView(m.pos)) continue;
        if (m.factory) addQuad(batch, at(m.pos) + sf::Vector2f{kT - 8.f, -5.f}, {13.f, 13.f}, art_.icon(Icon::Factory));
        if (game().truckAt(m)) addQuad(batch, at(m.pos) - sf::Vector2f{5.f, 5.f}, {12.f, 12.f}, art_.icon(Icon::Money));
    }
}

void MapView::addBadges(Units& units) const {
    for (const auto& u : units.hurt) canvas_.fill(units.pictures, {{u.pos.x + kT - 11.f, u.pos.y + kT - 12.f}, {11.f, 11.f}}, sf::Color(0, 0, 0, 210));
    for (const auto& s : units.stacks) {
        canvas_.fill(units.pictures, {{s.pos.x + kT - 15.f, s.pos.y}, {15.f, 12.f}}, sf::Color(255, 240, 160, 240));
        canvas_.fill(units.pictures, {{s.pos.x + kT - 14.f, s.pos.y + 1.f}, {13.f, 10.f}}, sf::Color(20, 20, 20, 240));
    }
}

void MapView::drawLabels(const Units& units) {
    if (canvas_.showsDetail())
        for (const City& c : game().cities) {
            if (!screen_.camera().inView(c.pos(), 2)) continue;
            const int owner = screen_.animations().ownerOf(c);
            canvas_.text(c.name(), at(c.pos()) + sf::Vector2f{kT / 2.f, kT - 3.f}, 9, owner < 0 ? sf::Color(235, 235, 235) : ownerColor(owner), true, 1.6f);
        }
    for (const auto& u : units.hurt) canvas_.text(std::to_string(u.hp), u.pos + sf::Vector2f{kT - 5.5f, kT - 13.f}, 9, sf::Color::White, true);
    for (const auto& s : units.stacks) canvas_.text("x" + std::to_string(s.n), s.pos + sf::Vector2f{kT - 7.5f, -1.f}, 9, sf::Color(255, 240, 160), true);
    screen_.mode().drawLabels(canvas_);
    screen_.animations().drawFloaters(canvas_);
}

// ---------------------------------------------------------------- the mouse

void MapView::drawZoomButtons(sf::FloatRect area) {
    MapCamera& cam = screen_.camera();
    constexpr float s = 18.f;
    const float w = cam.isZoomedIn() ? 2.f * s + 30.f : 2.f * s;
    zoomBox_ = {{area.position.x + area.size.x - w - 3.f, area.position.y + area.size.y - s - 3.f}, {w, s}};
    sf::Vector2f p = zoomBox_.position;
    if (cam.isZoomedIn()) {
        if (ui_.button({p, {30.f, s}}, "Fit")) cam.fit();
        p.x += 30.f;
    }
    if (ui_.button({p, {s, s}}, "-", cam.isZoomedIn())) cam.zoomBy(1.f / 1.25f);
    if (ui_.button({{p.x + s, p.y}, {s, s}}, "+", cam.canZoomIn())) cam.zoomBy(1.25f);
    if (ui_.hover(zoomBox_)) ui_.tooltip("Zoom the map: mouse wheel, or the + and - keys (0 shows it all). Drag the map with the mouse, or scroll with WASD or the arrow keys (Shift: faster).");
}

void MapView::updateHint() {
    const Game& g = game();
    hint_.clear();
    if (g.placing || canCommand()) {
        hint_ = screen_.mode().hint(screen_.hover());
    } else if (g.over) {
        hint_ = "The game is over.";
    } else if (!humanTurn()) {
        const std::string& news = screen_.animations().caption();
        hint_ = news.empty() ? "The " + g.player(g.current).empire + " is moving." : news;
        hint_ += "   (Hold Space to speed up.)";
    }
}

bool MapView::isOnMap(sf::Vector2f mouse) const { return screen_.camera().area().contains(mouse) && !zoomBox_.contains(mouse); }

void MapView::handleClicks(sf::FloatRect area) {
    if (ui_.clicked(area, 0) && !screen_.camera().isDragged() && !zoomBox_.contains(input().pressPos[0])) {
        const P tile = screen_.hover();
        if (!game().placing) screen_.inspect(tile);
        if (game().placing || canCommand()) screen_.mode().click(tile);
    }
    if (ui_.clicked(area, 1) && !screen_.mode().cancel()) {
        screen_.deselect();
        screen_.inspect(screen_.hover());
    }
}

}  // namespace im
