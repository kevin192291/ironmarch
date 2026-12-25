#include "world/Mine.hpp"

namespace im {

const MineInfo& mineInfo(MineKind k) {
    static const MineInfo kInfo[] = {{"Gold mine", 20}, {"Coal mine", 14}, {"Wood mill", 10}};
    return kInfo[static_cast<int>(k)];
}

}  // namespace im
