#pragma once

#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"

#include <string_view>

namespace SPF::Data::GameData::GameSettings {

/** @brief Options page of a setting held in game memory. */
SPF_GSet_Category CategoryOfSetting(std::string_view name);

/** @brief Options page of an entry from controls.sii. */
SPF_GSet_Category CategoryOfControl(ControlKind kind, std::string_view name);

}  // namespace SPF::Data::GameData::GameSettings
