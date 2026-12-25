#pragma once
// Every kind of building, as a number. Save files store which ones a city has in this order,
// so new kinds go at the end, before B_Count.

namespace im {

enum BuildingType : int { B_Factory, B_Bank, B_University, B_Bunker, B_Hospital, B_Radar, B_Count };

}  // namespace im
