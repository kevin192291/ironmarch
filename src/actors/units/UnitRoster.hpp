#pragma once
// UnitRoster: owns every unit in a game, in the order they joined it. The order is part of the
// rules (it breaks ties), so units keep it: removing one never reorders the rest. Copying a
// roster copies every unit (each as its own class), so a copied Game is a separate board.
//
// Games can have tens of thousands of units, so nothing should look through all of them to find a
// few: ask the roster by id, owner or place. Every answer is in the roster's order.

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <memory>
#include <unordered_map>
#include <vector>

#include "actors/units/Unit.hpp"

namespace im {

// Finds units by id, owner and place. Belongs to a roster; units report their moves to it.
class UnitIndex {
public:
    using List = std::vector<Unit*>;  // in roster order

    void add(Unit& u);
    void remove(Unit& u);
    void enter(Unit& u);  // it now stands at its position
    void leave(Unit& u);  // it is about to stand somewhere else
    Unit* find(int id) const;
    const List& ownedBy(int player) const;
    const List& cellOf(P p) const;  // everyone in the same 16x16 block of tiles as p
    List inBox(P lo, P hi) const;
    static bool before(const Unit* a, const Unit* b) { return a->seq_ < b->seq_; }

private:
    static uint64_t key(P p) { return static_cast<uint64_t>(static_cast<uint32_t>(p.y >> 4)) << 32 | static_cast<uint32_t>(p.x >> 4); }
    static void insert(List& l, Unit* u);
    static void erase(List& l, Unit* u);

    std::unordered_map<int, Unit*> ids_;
    std::unordered_map<uint64_t, List> cells_;
    std::vector<List> owned_;
    long long nextSeq_ = 0;
};

class UnitRoster {
    using Store = std::vector<std::unique_ptr<Unit>>;

public:
    // Iterates as Unit& (or const Unit&), not as pointers.
    template <class Base, class Ref>
    class Iter {
    public:
        using iterator_category = std::forward_iterator_tag;
        using value_type = Unit;
        using difference_type = std::ptrdiff_t;
        using pointer = std::remove_reference_t<Ref>*;
        using reference = Ref;

        Iter() = default;
        explicit Iter(Base it) : it_(it) {}
        Ref operator*() const { return **it_; }
        pointer operator->() const { return it_->get(); }
        Iter& operator++() {
            ++it_;
            return *this;
        }
        Iter operator++(int) {
            Iter old = *this;
            ++it_;
            return old;
        }
        bool operator==(const Iter& o) const { return it_ == o.it_; }

    private:
        Base it_{};
    };
    using iterator = Iter<Store::iterator, Unit&>;
    using const_iterator = Iter<Store::const_iterator, const Unit&>;

    UnitRoster() = default;
    UnitRoster(const UnitRoster& other);
    UnitRoster& operator=(const UnitRoster& other);
    UnitRoster(UnitRoster&& other) : UnitRoster() { *this = std::move(other); }
    UnitRoster& operator=(UnitRoster&& other) noexcept {
        std::swap(units_, other.units_);
        std::swap(index_, other.index_);
        return *this;
    }
    ~UnitRoster() = default;

    // Takes the unit and returns it, now owned by the roster.
    Unit& add(std::unique_ptr<Unit> unit);
    Unit* find(int id);
    const Unit* find(int id) const;
    // Removes the unit with this id (nothing happens if there is none).
    void remove(int id);
    // Takes the unit off the map and hands it over (null if there is none): it boards a transport.
    std::unique_ptr<Unit> take(int id);
    // Removes every unit `pred` picks.
    template <class Pred>
    void removeIf(Pred pred) {
        for (const auto& u : units_)
            if (pred(*u)) index_->remove(*u);
        std::erase_if(units_, [&](const std::unique_ptr<Unit>& u) { return pred(*u); });
    }
    void clear() {
        units_.clear();
        index_ = std::make_unique<UnitIndex>();
    }

    // ---- lookups, all in roster order
    const UnitIndex::List& ownedBy(int player) const { return index_->ownedBy(player); }
    // Everyone from lo to hi, both included; and everyone within r tiles of p (a square).
    UnitIndex::List inBox(P lo, P hi) const { return index_->inBox(lo, hi); }
    UnitIndex::List near(P p, int r) const { return index_->inBox({p.x - r, p.y - r}, {p.x + r, p.y + r}); }
    // Calls f(unit) for each unit on the tile. (f must not add, move or remove units.)
    template <class F>
    void eachAt(P p, F f) const {
        for (Unit* u : index_->cellOf(p))
            if (u->pos() == p) f(*u);
    }

    std::size_t size() const { return units_.size(); }
    bool empty() const { return units_.empty(); }
    Unit& operator[](std::size_t i) { return *units_[i]; }
    const Unit& operator[](std::size_t i) const { return *units_[i]; }
    Unit& back() { return *units_.back(); }
    const Unit& back() const { return *units_.back(); }

    iterator begin() { return iterator(units_.begin()); }
    iterator end() { return iterator(units_.end()); }
    const_iterator begin() const { return const_iterator(units_.begin()); }
    const_iterator end() const { return const_iterator(units_.end()); }

private:
    Store::iterator locate(int id);

    std::unique_ptr<UnitIndex> index_ = std::make_unique<UnitIndex>();  // (its address must not change: units point to it)
    Store units_;
};

}  // namespace im
