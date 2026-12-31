#pragma once

// Where the gulls of the great bay live. Nothing here knows a place: it looks at the survey, at the plants and stones and
// at whatever is built on the map, and picks what suits a gull. The same map always gives the same homes.
#include "BayWoods.h"
#include "GullFlock.h"
#include "PerchModel.h"

#include <memory>
#include <span>
#include <string>
#include <vector>

namespace demo::bay {

using perch::Bulk;
using perch::Fixture;

struct Colony {
    glm::vec2 at;
    gulls::Home home;
    std::vector<std::uint32_t> stones; // of Flora::records, those with a perch
};

std::shared_ptr<const perch::Models> loadPerches();
// The best first.
std::vector<Colony> findColonies(const Survey& survey, const Flora* flora, const perch::Models& models,
                                 std::span<const Fixture> built, std::span<const Bulk> bulks);

} // namespace demo::bay
