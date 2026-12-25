#include "game/Player.hpp"

#include "actors/units/UnitCatalog.hpp"
#include "core/Constants.hpp"

namespace im {

namespace {

const char* kEmpireNames[kPickColors] = {"Azure Concord", "Crimson Dominion", "Gilded League",  "Violet Throne",
                                         "Ember Union",   "Tidewater Pact",   "Ivory Republic", "Rose Covenant"};
const char* kLeaders[kPickColors] = {"Chancellor Varn", "Marshal Okoye", "Doge Albrecht", "Regent Sura",
                                     "Prefect Tamsin",  "Warden Kesh",   "Archon Delia",  "General Ruiz"};

// Beyond those, names are put together. An empire is known by its first word in messages, so
// that word is the one that changes most.
const char* kFirst[] = {"Amber",   "Ashen",   "Basalt",  "Boreal",  "Brazen",  "Cedar",   "Cinder",  "Cobalt",  "Copper",  "Coral",
                        "Dawn",    "Dusk",    "Ebon",    "Emerald", "Fallow",  "Flint",   "Frost",   "Garnet",  "Granite", "Harvest",
                        "Hollow",  "Indigo",  "Iron",    "Jade",    "Juniper", "Lantern", "Laurel",  "Marble",  "Meadow",  "Midnight",
                        "Moss",    "Northern", "Obsidian", "Ochre", "Olive",   "Onyx",    "Opal",    "Pearl",   "Pine",    "Quartz",
                        "Raven",   "Russet",  "Sable",   "Saffron", "Salt",    "Sapphire", "Scarlet", "Silver", "Slate",   "Solar",
                        "Southern", "Steel",  "Stone",   "Storm",   "Summit",  "Teal",    "Thorn",   "Timber",  "Topaz",   "Umber",
                        "Verdant", "Western", "Willow",  "Winter"};
const char* kSecond[] = {"Accord", "Alliance", "Assembly", "Banner", "Charter", "Commune", "Compact", "Crown",  "Directorate",
                         "Federation", "Guard", "Host", "Mandate", "March", "Order", "Realm", "Senate", "Syndicate", "Tribune"};
const char* kTitles[] = {"Admiral", "Baron", "Captain", "Consul", "Duchess", "Governor", "Legate", "Margrave", "Premier", "Provost", "Steward"};
const char* kPeople[] = {"Adeyemi", "Brandt", "Castel", "Dorne", "Eriksen", "Falk", "Grau", "Hadley", "Ishida", "Jarrow", "Kovar", "Lindqvist",
                         "Moreau", "Nakata", "Oduya", "Petrov", "Quill", "Rosen", "Salazar", "Thorne", "Ursin", "Vasquez", "Weller", "Yilmaz", "Zoric"};

// The k-th combination of two lists; once all are used, they start again with a number.
template <size_t A, size_t B>
std::string combine(const char* (&first)[A], const char* (&second)[B], size_t k) {
    const size_t round = k / (A * B);
    const size_t a = k % A, b = (k / A + a) % B;
    return std::string(first[a]) + " " + second[b] + (round ? " " + std::to_string(round + 1) : "");
}

}  // namespace

std::string empireName(int color) {
    if (color < 0) color = 0;
    return color < kPickColors ? kEmpireNames[color] : combine(kFirst, kSecond, static_cast<size_t>(color - kPickColors));
}

std::string leaderName(int color) {
    if (color < 0) color = 0;
    return color < kPickColors ? kLeaders[color] : combine(kTitles, kPeople, static_cast<size_t>(color - kPickColors));
}

std::string Player::adjective() const {
    const auto sp = empire.find(' ');
    return sp == std::string::npos ? empire : empire.substr(0, sp);
}

bool Player::canResearch(int unitType) const {
    const Unit& kind = unitKind(unitType);
    if (knows(unitType) || kind.researchCost() <= 0) return false;
    return kind.prerequisite() < 0 || knows(kind.prerequisite());
}

void Player::pickResearch() {
    if (research >= 0 && canResearch(research)) return;
    // When the player has not chosen, research the most generally useful unit available.
    static const int kOrder[] = {U_LightTank, U_Bazooka, U_Artillery, U_BattleTank, U_RocketLauncher, U_HeavyTank,
                                 U_AATank,    U_Drone,   U_Helicopter, U_LightJet,  U_Warthog,        U_StrikeJet, U_StealthBomber,
                                 U_Galaxy};
    research = -1;
    for (int t : kOrder)
        if (research < 0 && canResearch(t)) research = t;
    for (int t = 0; t < U_Count; ++t)
        if (research < 0 && canResearch(t)) research = t;
}

void Player::learn(int unitType) {
    unlocked[static_cast<size_t>(unitType)] = true;
    research = -1;
}

}  // namespace im
