#pragma once

#include "SPF/Data/GameData/GameSettings/SettingList.hpp"

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

/**
 * @class SettingOverrides
 * @brief Keeps track of temporary setting values, so that the player's own value is never lost.
 * @details The player's value is the one found when a setting is first changed. If the setting
 *          later holds something else than what was applied here, the player or a profile
 *          load changed it: that becomes the player's value and the override ends.
 */
class SettingOverrides {
 public:
  /** @brief Owner of the changes the player makes in the framework's window. */
  static constexpr std::string_view kPlayer = "";

  explicit SettingOverrides(SettingList& settings) : m_settings(settings) {}

  /**
   * @brief Applies a temporary value.
   * @return false if the setting is pinned, if owner is a plugin and the player already chose a
   *         value in the window, or if the value cannot be written.
   */
  bool Set(std::string_view name, const std::string& value, std::string_view owner);

  /** @brief True when Set by this owner would not be refused in favor of the player. */
  bool IsAllowed(std::string_view name, std::string_view owner);

  /** @brief Makes the current value the player's own. */
  void Keep(std::string_view name);

  /** @brief Puts the player's value back. Pinned settings are left alone. */
  bool Restore(std::string_view name);

  /** @brief Ends the changes of one owner. A value set earlier by another owner applies again. */
  bool Release(std::string_view name, std::string_view owner);
  void ReleaseAll(std::string_view owner);

  /** @brief Puts every player's value back, pinned settings included. */
  int RestoreAll();

  /** @brief Applies a value that only another Pin can change. */
  bool Pin(std::string_view name, const std::string& value);
  bool IsPinned(std::string_view name) const;

  /** @brief Removes the pin and puts the player's value back. */
  bool Unpin(std::string_view name);

  /** @brief Ends the overrides of profile settings: they belonged to the previous profile. */
  void ForgetProfile();

  /** @brief Runs save with the player's values in place of the temporary ones. */
  bool SaveWithPlayerValues(const std::function<bool()>& save);

  /** @brief Names with a temporary value, pinned settings excluded. */
  std::vector<std::string> Names();

  /** @brief Owners of the temporary value, the one in effect last. */
  std::vector<std::string> OwnersOf(std::string_view name) const;

  /** @brief The player's value that the temporary value replaced, when one applies. */
  std::optional<std::string> OriginalOf(std::string_view name);

 private:
  struct Override {
    std::string original;                                     ///< The player's value.
    std::string applied;                                      ///< Text read back after the write.
    std::vector<std::pair<std::string, std::string>> values;  ///< Owner and value, the one in effect last.
    bool pinned = false;
  };
  using Map = std::map<std::string, Override, std::less<>>;

  /** @brief Entry that is still in effect. Takes over the player's value if it changed. */
  Override* Find(std::string_view name);
  bool Apply(std::string_view name, const std::string& value, Override& entry);

  SettingList& m_settings;
  Map m_entries;
};

}  // namespace SPF::Data::GameData::GameSettings
