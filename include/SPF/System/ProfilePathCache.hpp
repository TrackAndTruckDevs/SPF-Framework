#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

namespace SPF::System {

/**
 * @class ProfilePathCache
 * @brief Remembers the folder of one profile.
 * @details Keyed on what determines the folder (type and display name), not on the
 *          profile object address: the game can reuse an address for another profile.
 */
class ProfilePathCache {
 public:
  std::optional<std::filesystem::path> Find(int type, std::string_view displayName) const {
    if (m_path.empty() || type != m_type || displayName != m_displayName) return std::nullopt;
    return m_path;
  }

  void Store(int type, std::string displayName, std::filesystem::path path) {
    m_type = type;
    m_displayName = std::move(displayName);
    m_path = std::move(path);
  }

 private:
  int m_type = 0;
  std::string m_displayName;
  std::filesystem::path m_path;
};

}  // namespace SPF::System
