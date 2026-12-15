#include "SPF/Data/GameData/GameSettingsService.hpp"

#include "SPF/Data/GameData/Finders/GameSettingsDataFinder.hpp"
#include "SPF/Data/GameData/GameSettings/SettingCategories.hpp"
#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"
#include "SPF/Logging/LoggerFactory.hpp"
#include "SPF/System/PathManager.hpp"
#include "SPF/Utils/Windows.hpp"  // IWYU pragma: keep

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_set>
#include <utility>
#include <vector>

namespace SPF::Data::GameData {

using namespace GameSettings;

namespace {

bool IsReadable(const void* ptr, size_t size) { return ptr != nullptr && !IsBadReadPtr(ptr, size); }

}  // namespace

GameSettingsService& GameSettingsService::GetInstance() {
  static GameSettingsService instance;
  return instance;
}

void GameSettingsService::Initialize() {
  std::lock_guard lock(m_mutex);
  if (m_memory) return;

  Finders::GameSettingsDataFinder finder;
  if (finder.TryFind()) m_memory.emplace(finder.GetListHeadAddr(), finder.GetLayout(), &IsReadable);
}

bool GameSettingsService::IsReady() {
  std::lock_guard lock(m_mutex);
  return m_memory.has_value();
}

std::optional<std::string> GameSettingsService::Get(std::string_view name) {
  std::lock_guard lock(m_mutex);
  if (auto value = ReadMemory(name)) return value;
  const ControlEntry* control = FindControl(name);
  return control ? std::optional(control->value) : std::nullopt;
}

bool GameSettingsService::IsLive(std::string_view name) {
  std::lock_guard lock(m_mutex);
  return ReadMemory(name).has_value();
}

SPF_GSet_Category GameSettingsService::CategoryOf(std::string_view name) {
  std::lock_guard lock(m_mutex);
  if (ReadMemory(name)) return CategoryOfSetting(name);
  const ControlEntry* control = FindControl(name);
  return control ? CategoryOfControl(control->kind, control->name) : SPF_GSET_CATEGORY_UNKNOWN;
}

int GameSettingsService::Count(SPF_GSet_Category category) {
  std::lock_guard lock(m_mutex);

  const std::vector<std::string> memoryNames = m_memory ? m_memory->Names() : std::vector<std::string>{};
  const std::unordered_set<std::string_view> inMemory(memoryNames.begin(), memoryNames.end());

  std::vector<std::string> names;
  for (const std::string_view name : inMemory) {
    if (CategoryOfSetting(name) == category) names.emplace_back(name);
  }
  if (const auto* controls = Controls()) {
    for (const ControlEntry& control : *controls) {
      if (CategoryOfControl(control.kind, control.name) == category && !inMemory.contains(control.name)) names.push_back(control.name);
    }
  }
  std::sort(names.begin(), names.end());

  auto& stored = m_namesByCategory[category];
  stored = std::move(names);
  return static_cast<int>(stored.size());
}

std::optional<std::string> GameSettingsService::NameAt(SPF_GSet_Category category, int index) {
  std::lock_guard lock(m_mutex);
  const auto names = m_namesByCategory.find(category);
  if (names == m_namesByCategory.end() || index < 0 || static_cast<size_t>(index) >= names->second.size()) return std::nullopt;
  return names->second[static_cast<size_t>(index)];
}

std::optional<std::string> GameSettingsService::ReadMemory(std::string_view name) { return m_memory ? m_memory->Read(name) : std::nullopt; }

const std::vector<ControlEntry>* GameSettingsService::Controls() {
  const std::filesystem::path profileDir = System::PathManager::GetCurrentProfilePath();
  const auto* controls = m_controls.Get(profileDir);

  std::error_code error;
  if (!controls && !profileDir.empty() && profileDir != m_unreadableProfileDir && std::filesystem::exists(profileDir / "controls.sii", error)) {
    m_unreadableProfileDir = profileDir;
    Logging::LoggerFactory::GetInstance().GetLogger("GameSettingsService")->Warn("controls.sii of the active profile is not readable text; keys and control settings are unavailable.");
  }
  return controls;
}

const ControlEntry* GameSettingsService::FindControl(std::string_view name) {
  const auto* controls = name.empty() ? nullptr : Controls();
  if (!controls) return nullptr;
  const auto found = std::find_if(controls->begin(), controls->end(), [&](const ControlEntry& control) { return ClampName(control.name) == ClampName(name); });
  return found != controls->end() ? &*found : nullptr;
}

}  // namespace SPF::Data::GameData
