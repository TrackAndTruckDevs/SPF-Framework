#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

/** @brief Field offsets within a game setting object. */
struct SettingLayout {
  int32_t name = 0;            ///< Inline name.
  int32_t next = 0;            ///< Next setting in the global list.
  int32_t parent = 0;          ///< Setting this one forwards to (may be null).
  int32_t defaultText = 0;     ///< Inline default value text.
  int32_t currentText = 0;     ///< Inline current value text.
  int32_t readOnlyFlag = 0;    ///< Non-zero byte: the game reads defaultText and refuses writes.
  int32_t textCapacity = 0;    ///< Size of each value buffer. The "number cached" flag follows currentText.

  // Only needed to write. 0 = not found.
  int32_t setterSlot = 0;  ///< Offset in the virtual table of the setter used by the `uset` command.
  int32_t savedFlag = 0;   ///< Non-zero byte: the game saves this setting to a file.
  int32_t file = 0;        ///< int32: SettingFile the setting is saved to.
  int32_t type = 0;        ///< int32: SettingType. Optional.
};

/** @brief Configuration file a setting is saved to, as numbered by the game. */
enum class SettingFile : int32_t {
  Global = 0,        ///< config.cfg
  Profile = 1,       ///< config.cfg of the profile
  ProfileLocal = 2,  ///< config_local.cfg of the profile
};

/** @brief Value type of a setting, as numbered by the game. */
enum class SettingType : int32_t { Unknown = 0, Int = 1, Float = 2, String = 3 };

/** @brief Tells whether a memory range can be read. */
using ReadableFn = bool (*)(const void* ptr, size_t size);

/**
 * @class SettingList
 * @brief Reads and writes the game's linked list of settings.
 * @details Damaged data (unreadable node, cycle) reads as "absent".
 */
class SettingList {
 public:
  /** @param headAddr Address of the global that holds the first node. */
  SettingList(uintptr_t headAddr, SettingLayout layout, ReadableFn readable);

  /** @brief Current value text, or nullopt when the setting cannot be read. */
  std::optional<std::string> Read(std::string_view name);

  /** @brief Default value text, or nullopt when the setting cannot be read. */
  std::optional<std::string> ReadDefault(std::string_view name);

  /** @brief True when the setting exists and the game refuses to change it. */
  bool IsReadOnly(std::string_view name);

  /** @brief File the game saves the setting to, or nullopt when it is not saved. */
  std::optional<SettingFile> FileOf(std::string_view name);

  SettingType TypeOf(std::string_view name);

  /** @brief True when the layout holds what Write needs. */
  bool CanWrite() const { return m_layout.setterSlot != 0 && m_layout.savedFlag != 0; }

  /**
   * @brief Changes a setting through the game's own setter, so that it applies at once.
   * @return false when the setting is absent or read-only, the text does not suit its
   *         type or a configuration file, or the game refuses it.
   */
  bool Write(std::string_view name, const std::string& text);

  /**
   * @brief Replaces the stored text only: the game is not told and keeps its current behavior.
   * @details For the short time the game writes a configuration file.
   * @param expected Entries that hold another text are left alone.
   */
  void SwapText(std::string_view name, const std::string& expected, const std::string& text);

  /** @brief Names of all settings, in list order. */
  std::vector<std::string> Names() const;

 private:
  /** @brief Calls visit(node) for each readable node until it returns false. */
  void ForEachNode(const std::function<bool(uintptr_t)>& visit) const;
  uintptr_t ReadHead() const;
  bool IsNodeReadable(uintptr_t node) const;
  std::string_view NameOf(uintptr_t node) const;
  uintptr_t FindNode(std::string_view name);
  uintptr_t FindIndexed(std::string_view name) const;
  void RebuildIndex();
  bool IsIndexOutdated() const;
  uintptr_t ResolveParent(uintptr_t node) const;
  /** @brief Entry that holds the value of a setting, or 0. */
  uintptr_t FindSource(std::string_view name);
  bool IsAcceptable(std::string_view name, const std::string& text);

  uintptr_t m_headAddr;
  SettingLayout m_layout;
  ReadableFn m_readable;

  // Name -> node, built in one walk so that missing names stay cheap to look up.
  std::map<std::string, uintptr_t, std::less<>> m_index;
  uintptr_t m_indexedHead = 0;
  std::optional<std::chrono::steady_clock::time_point> m_indexedAt;
};

}  // namespace SPF::Data::GameData::GameSettings
