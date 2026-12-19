#include "SPF/Data/GameData/GameSettings/ControlsCache.hpp"

#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <ios>
#include <iterator>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

namespace {

constexpr std::chrono::milliseconds kCheckInterval{250};

}  // namespace

const std::vector<ControlEntry>* ControlsCache::Get(const std::filesystem::path& profileDir, Clock::time_point now) {
  if (profileDir != m_profileDir) {
    m_profileDir = profileDir;
    m_entries.reset();
    m_upToDate = false;
    m_checkedAt.reset();
  }
  if (m_profileDir.empty()) return nullptr;
  if (m_checkedAt && now - *m_checkedAt < kCheckInterval) return m_entries ? &*m_entries : nullptr;
  m_checkedAt = now;

  const std::filesystem::path file = m_profileDir / "controls.sii";
  std::error_code error;
  const auto modified = std::filesystem::last_write_time(file, error);
  if (!error && (!m_upToDate || modified != m_modified)) {
    std::ifstream stream(file, std::ios::binary);
    const std::string text{std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
    auto entries = ParseControlsSii(text);
    m_upToDate = entries.has_value();
    if (entries) {
      m_entries = std::move(entries);
      m_modified = modified;
    }
  }
  return m_entries ? &*m_entries : nullptr;
}

}  // namespace SPF::Data::GameData::GameSettings
