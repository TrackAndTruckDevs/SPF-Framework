#pragma once

#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"

#include <chrono>
#include <filesystem>
#include <optional>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

/**
 * @class ControlsCache
 * @brief Keeps the parsed controls.sii of one profile up to date.
 */
class ControlsCache {
 public:
  using Clock = std::chrono::steady_clock;

  /**
   * @brief Entries of profileDir/controls.sii, re-read when the file changes.
   * @details If the file becomes unreadable (being written), the last good entries of
   *          the same profile are kept and the read is retried on the next call.
   *          The file is checked at most every 250 ms, so lookups in bursts stay cheap.
   * @return nullptr when nothing could be read for this profile. The pointer is valid
   *         until the next call.
   */
  const std::vector<ControlEntry>* Get(const std::filesystem::path& profileDir, Clock::time_point now = Clock::now());

 private:
  std::filesystem::path m_profileDir;
  std::filesystem::file_time_type m_modified{};
  std::optional<std::vector<ControlEntry>> m_entries;
  bool m_upToDate = false;
  std::optional<Clock::time_point> m_checkedAt;
};

}  // namespace SPF::Data::GameData::GameSettings
