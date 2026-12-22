#pragma once
// UnitRoster: owns every unit in a game, in the order they joined it. The order is part of the
// rules (it breaks ties), so units keep it: removing one never reorders the rest. Copying a
// roster copies every unit (each as its own class), so a copied Game is a separate board.

#include <cstddef>
#include <iterator>
#include <memory>
#include <vector>

#include "actors/units/Unit.hpp"

namespace im {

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
    UnitRoster(UnitRoster&&) noexcept = default;
    UnitRoster& operator=(UnitRoster&&) noexcept = default;
    ~UnitRoster() = default;

    // Takes the unit and returns it, now owned by the roster.
    Unit& add(std::unique_ptr<Unit> unit);
    Unit* find(int id);
    const Unit* find(int id) const;
    // Removes the unit with this id (nothing happens if there is none).
    void remove(int id);
    // Removes every unit `pred` picks.
    template <class Pred>
    void removeIf(Pred pred) {
        std::erase_if(units_, [&](const std::unique_ptr<Unit>& u) { return pred(*u); });
    }
    void clear() { units_.clear(); }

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
    Store units_;
};

}  // namespace im
