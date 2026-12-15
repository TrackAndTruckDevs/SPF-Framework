#pragma once

#include "SPF/Data/GameData/GameSettings/ControlsCache.hpp"
#include "SPF/Data/GameData/GameSettings/SettingListReader.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"

#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SPF::Data::GameData {

/**
 * @class GameSettingsService
 * @brief Reads native game settings from game memory and from the profile's controls.sii.
 * @details When both sources hold the same name, game memory wins.
 */
class GameSettingsService {
 public:
  static GameSettingsService& GetInstance();

  GameSettingsService(const GameSettingsService&) = delete;
  void operator=(const GameSettingsService&) = delete;

  /** @brief Locates the settings in game memory. One attempt, at startup. */
  void Initialize();

  /** @brief True when settings in game memory can be read. */
  bool IsReady();

  /** @brief Raw text of a setting, or nullopt when absent. */
  std::optional<std::string> Get(std::string_view name);

  /** @brief True when the setting is read from game memory. */
  bool IsLive(std::string_view name);

  SPF_GSet_Category CategoryOf(std::string_view name);

  /** @brief Rebuilds the sorted name list of a category and returns its size. */
  int Count(SPF_GSet_Category category);

  /** @brief Name from the list built by the last Count(category). */
  std::optional<std::string> NameAt(SPF_GSet_Category category, int index);

 private:
  GameSettingsService() = default;

  std::optional<std::string> ReadMemory(std::string_view name);
  const std::vector<GameSettings::ControlEntry>* Controls();
  const GameSettings::ControlEntry* FindControl(std::string_view name);

  std::mutex m_mutex;
  std::optional<GameSettings::SettingListReader> m_memory;
  GameSettings::ControlsCache m_controls;
  std::filesystem::path m_unreadableProfileDir;  // Already reported in the log.
  std::map<SPF_GSet_Category, std::vector<std::string>> m_namesByCategory;
};

}  // namespace SPF::Data::GameData
