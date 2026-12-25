#include "actors/units/UnitRoster.hpp"

#include <algorithm>

namespace im {

// ---------------------------------------------------------------- the index

void UnitIndex::insert(List& l, Unit* u) {
    if (l.empty() || before(l.back(), u)) l.push_back(u);
    else l.insert(std::lower_bound(l.begin(), l.end(), u, before), u);
}

void UnitIndex::erase(List& l, Unit* u) {
    const auto it = std::lower_bound(l.begin(), l.end(), u, before);
    if (it != l.end() && *it == u) l.erase(it);
}

void UnitIndex::add(Unit& u) {
    u.index_ = this;
    u.seq_ = nextSeq_++;
    ids_.try_emplace(u.id(), &u);
    if (u.owner() >= 0) {
        if (owned_.size() <= static_cast<size_t>(u.owner())) owned_.resize(static_cast<size_t>(u.owner()) + 1);
        insert(owned_[static_cast<size_t>(u.owner())], &u);
    }
    enter(u);
}

void UnitIndex::remove(Unit& u) {
    leave(u);
    if (u.owner() >= 0) erase(owned_[static_cast<size_t>(u.owner())], &u);
    if (const auto it = ids_.find(u.id()); it != ids_.end() && it->second == &u) ids_.erase(it);
    u.index_ = nullptr;
}

void UnitIndex::enter(Unit& u) { insert(cells_[key(u.pos())], &u); }

void UnitIndex::leave(Unit& u) {
    const auto it = cells_.find(key(u.pos()));
    if (it == cells_.end()) return;
    erase(it->second, &u);
    if (it->second.empty()) cells_.erase(it);
}

Unit* UnitIndex::find(int id) const {
    const auto it = ids_.find(id);
    return it == ids_.end() ? nullptr : it->second;
}

const UnitIndex::List& UnitIndex::ownedBy(int player) const {
    static const List kNone;
    return player >= 0 && static_cast<size_t>(player) < owned_.size() ? owned_[static_cast<size_t>(player)] : kNone;
}

const UnitIndex::List& UnitIndex::cellOf(P p) const {
    static const List kNone;
    const auto it = cells_.find(key(p));
    return it == cells_.end() ? kNone : it->second;
}

UnitIndex::List UnitIndex::inBox(P lo, P hi) const {
    List out;
    const auto take = [&](const List& l) {
        for (Unit* u : l)
            if (u->pos().x >= lo.x && u->pos().x <= hi.x && u->pos().y >= lo.y && u->pos().y <= hi.y) out.push_back(u);
    };
    const long long blocks = static_cast<long long>((hi.x >> 4) - (lo.x >> 4) + 1) * ((hi.y >> 4) - (lo.y >> 4) + 1);
    if (blocks > static_cast<long long>(cells_.size())) {
        for (const auto& [k, l] : cells_) take(l);  // a box larger than the inhabited map
    } else {
        for (int y = lo.y >> 4; y <= hi.y >> 4; ++y)
            for (int x = lo.x >> 4; x <= hi.x >> 4; ++x) take(cellOf({x * 16, y * 16}));
    }
    std::sort(out.begin(), out.end(), before);
    return out;
}

// ---------------------------------------------------------------- the roster

UnitRoster::UnitRoster(const UnitRoster& other) : UnitRoster() {
    units_.reserve(other.units_.size());
    for (const auto& u : other.units_) add(u->clone());
}

UnitRoster& UnitRoster::operator=(const UnitRoster& other) {
    if (this != &other) *this = UnitRoster(other);
    return *this;
}

Unit& UnitRoster::add(std::unique_ptr<Unit> unit) {
    index_->add(*unit);
    units_.push_back(std::move(unit));
    return *units_.back();
}

Unit* UnitRoster::find(int id) { return index_->find(id); }
const Unit* UnitRoster::find(int id) const { return index_->find(id); }

UnitRoster::Store::iterator UnitRoster::locate(int id) {
    const Unit* u = index_->find(id);
    if (!u) return units_.end();
    // The store is in roster order, so the place can be found by halving.
    return std::lower_bound(units_.begin(), units_.end(), u, [](const std::unique_ptr<Unit>& a, const Unit* b) { return UnitIndex::before(a.get(), b); });
}

std::unique_ptr<Unit> UnitRoster::take(int id) {
    const auto it = locate(id);
    if (it == units_.end()) return nullptr;
    index_->remove(**it);
    std::unique_ptr<Unit> u = std::move(*it);
    units_.erase(it);
    return u;
}

void UnitRoster::remove(int id) { (void)take(id); }

}  // namespace im
