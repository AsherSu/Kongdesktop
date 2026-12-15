#pragma once

#include "core/glass/glass_types.h"

namespace kongdesktop::glass {

MaterialCoordinates ComputeMaterialCoordinates(const PhysicalRect& owner,
                                               const PhysicalRect& background,
                                               int padding);

}  // namespace kongdesktop::glass
