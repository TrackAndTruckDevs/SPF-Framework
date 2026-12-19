#pragma once

#include "SPF/Data/GameData/GameSettings/ControlsCache.hpp"
#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"
#include "SPF/Data/GameData/GameSettings/SettingList.hpp"
#include "SPF/Data/GameData/GameSettings/SettingOverrides.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SPF::Config {
struct IConfigService;
}

namespace SPF::Data::GameData {

/**
 * @class GameSettingsService
 * @brief Reads and changes native game settings.
 * @details Reads from game memory and from the profile's controls.sii; when both hold the same
 *          name, game memory wins. Only settings in game memory can be changed, in one of
 *          three ways:
 *          - session: applies at once, never reaches a configuration file, and the player's
 *            value comes back on exit;
 *          - config: applies at once and becomes the player's value in the game's own file;
 *          - framework: pinned in framework_settings.json for every profile. Plugins cannot
 *            change it, and it stays out of the game's files.
 */
class GameSettingsService {
 public:
  static GameSettingsService& GetInstance();

  GameSettingsService(const GameSettingsService&) = delete;
  void operator=(const GameSettingsService&) = delete;

  /** @brief Owner of the changes the player makes in the framework's window. */
  static constexpr std::string_view kPlayer = GameSettings::SettingOverrides::kPlayer;

  void Initialize(Config::IConfigService& configService);

  /** @brief Locates the settings in game memory. Slow: call it from a background thread. */
  void Locate();

  /** @brief Takes the loaded profile into account and applies the pinned values to it. */
  void OnWorldReady();

  /** @brief Puts the player's values back and stops any change. Safe to call twice. */
  void Shutdown();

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

  /** @brief Names of all settings in game memory, sorted. */
  std::vector<std::string> List();
  std::optional<std::string> GetDefault(std::string_view name);
  bool IsReadOnly(std::string_view name);

  /** @brief True when Set by this owner is possible. */
  bool CanSet(std::string_view name, std::string_view owner);

  /**
   * @brief Changes a setting.
   * @param permanent false: session. true: config. The global config.cfg is written right away,
   *        the files of the profile at the game's next save of the profile.
   * @param owner Plugin name, or kPlayer.
   */
  bool Set(std::string_view name, const std::string& value, bool permanent = false, std::string_view owner = kPlayer);

  /** @brief Writes the session values chosen by the player to the game's files. Returns how many. */
  int SaveAll();

  /** @brief Puts the player's value back. */
  bool Restore(std::string_view name);
  int RestoreAll();

  /** @brief Ends the session values of a plugin. */
  bool Release(std::string_view name, std::string_view plugin);
  void ReleaseAll(std::string_view plugin);

  /** @brief Pins a value in framework_settings.json. Not for plugins. */
  bool SetFrameworkOverride(std::string_view name, const std::string& value);
  bool IsFrameworkLocked(std::string_view name);

  /** @brief Removes the pin from framework_settings.json and puts the player's value back. */
  bool ClearFrameworkOverride(std::string_view name);

  /** @brief Names with a session value. */
  std::vector<std::string> GetOverrideNames();
  /** @brief Owners of the session value, the one in effect last. */
  std::vector<std::string> GetOverrideOwners(std::string_view name);
  /** @brief Who last saved this setting during this session, or nullopt. */
  std::optional<std::string> SavedBy(std::string_view name);
  /** @brief Value this setting had right before the last save of this session. */
  std::optional<std::string> SavedPrevious(std::string_view name);
  /** @brief The player's value that the current temporary override replaced. */
  std::optional<std::string> OriginalValueOf(std::string_view name);
  /** @brief True when the game saves this setting with the profile, not in the global config.cfg. */
  bool IsProfileSetting(std::string_view name);

  /** @brief Writes every setting to the framework log. */
  void LogAllSettings();

  /** @brief A change a plugin made to a game setting, buffered for the UI to report. */
  struct PluginChangeNotice {
    std::string plugin;
    std::string name;
    std::string oldValue;
    std::string newValue;
  };

  /**
   * @brief Returns (and clears) the plugin change notices recorded since the last call.
   * @details The UI drains this once per frame, so a burst of plugin writes becomes one notification.
   */
  std::vector<PluginChangeNotice> DrainPluginChangeNotices();

 private:
  GameSettingsService() = default;

  static bool HookedSave(void* stream, int32_t file);
  bool InstallSaveHook();
  void RemoveSaveHook();
  bool CanWrite() const { return m_active && m_overrides && m_originalSave != nullptr; }
  void SaveGlobalConfig();
  /** @brief Ends the changes made to the settings of another profile. */
  void FollowProfile();
  void ApplyPins();

  std::optional<std::string> ReadMemory(std::string_view name);
  const std::vector<GameSettings::ControlEntry>* Controls();
  const GameSettings::ControlEntry* FindControl(std::string_view name);

  // Recursive: changing a setting can make the game save its configuration, which comes back here.
  std::recursive_mutex m_mutex;
  Config::IConfigService* m_configService = nullptr;
  bool m_active = false;
  std::optional<GameSettings::SettingList> m_memory;
  std::optional<GameSettings::SettingOverrides> m_overrides;
  std::map<std::string, std::string, std::less<>> m_savedBy;
  std::map<std::string, std::string, std::less<>> m_savedPrev;  // name -> value before that save.
  std::vector<PluginChangeNotice> m_pluginChangeNotices;  // plugin overwrites waiting for the UI to report them.
  std::filesystem::path m_profileDir;

  uintptr_t m_saveAddr = 0;
  uintptr_t m_saveGlobalAddr = 0;
  bool (*m_originalSave)(void*, int32_t) = nullptr;

  GameSettings::ControlsCache m_controls;
  std::filesystem::path m_unreadableProfileDir;  // Already reported in the log.
  std::map<SPF_GSet_Category, std::vector<std::string>> m_namesByCategory;
};

}  // namespace SPF::Data::GameData
