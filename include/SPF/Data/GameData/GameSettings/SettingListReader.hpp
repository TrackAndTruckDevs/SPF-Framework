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
  int32_t useDefaultFlag = 0;  ///< Non-zero byte: the game reads defaultText.
  int32_t textCapacity = 0;    ///< Size of each value buffer.
};

/** @brief Tells whether a memory range can be read. */
using ReadableFn = bool (*)(const void* ptr, size_t size);

/**
 * @class SettingListReader
 * @brief Reads values from the game's linked list of settings.
 * @details Read-only. Damaged data (unreadable node, cycle) reads as "absent".
 */
class SettingListReader {
 public:
  /** @param headAddr Address of the global that holds the first node. */
  SettingListReader(uintptr_t headAddr, SettingLayout layout, ReadableFn readable);

  /** @brief Current value text, or nullopt when the setting cannot be read. */
  std::optional<std::string> Read(std::string_view name);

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

  uintptr_t m_headAddr;
  SettingLayout m_layout;
  ReadableFn m_readable;

  // Name -> node, built in one walk so that missing names stay cheap to look up.
  std::map<std::string, uintptr_t, std::less<>> m_index;
  uintptr_t m_indexedHead = 0;
  std::optional<std::chrono::steady_clock::time_point> m_indexedAt;
};

}  // namespace SPF::Data::GameData::GameSettings
