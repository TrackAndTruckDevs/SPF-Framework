/**
 * @file GameSettingsDataFinder.hpp
 * @brief Dynamic pattern searcher for the game's setting list.
 */

#pragma once

#include "SPF/Data/GameData/GameSettings/SettingListReader.hpp"

#include <cstdint>

namespace SPF::Data::GameData::Finders {

/**
 * @class GameSettingsDataFinder
 * @brief Resolves the setting list head and the layout of a setting object.
 *
 * The list is the "script command list" already resolved by ConsoleDataFinder.
 * The value fields are read from the game's own integer getter (GetAndCacheValue).
 */
class GameSettingsDataFinder {
 public:
  /** @brief Returns true if the list and every layout field were resolved. */
  bool TryFind();

  /** @brief Returns the internal name of the finder for logging purposes. */
  const char* GetName() const { return "GameSettingsDataFinder"; }

  /** @brief Global holding the first setting of the list. */
  uintptr_t GetListHeadAddr() const { return m_listHeadAddr; }
  /** @brief Field offsets of a setting object. */
  const GameSettings::SettingLayout& GetLayout() const { return m_layout; }

 private:
  uintptr_t m_listHeadAddr = 0;
  GameSettings::SettingLayout m_layout;
  bool m_isReady = false;
};

}  // namespace SPF::Data::GameData::Finders
