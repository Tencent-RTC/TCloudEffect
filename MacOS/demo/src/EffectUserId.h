#pragma once

#include <string>

namespace effectid {

/** `ai_<roomId>_<4hex>` (or a shorter fallback), same rule as the Windows demo. */
std::string MakeEffectUserId(const std::string& roomId);

/** `view_<roomId>_<4hex>` for the audience sub-cloud. */
std::string MakeViewerUserId(const std::string& roomId);

}  // namespace effectid
