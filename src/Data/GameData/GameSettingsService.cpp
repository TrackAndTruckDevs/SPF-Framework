#include "SPF/Data/GameData/GameSettingsService.hpp"

#include "SPF/Config/IConfigService.hpp"
#include "SPF/Data/GameData/Finders/GameSettingsDataFinder.hpp"
#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"
#include "SPF/Data/GameData/GameSettings/SettingCategories.hpp"
#include "SPF/Data/GameData/GameSettings/SettingList.hpp"
#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"
#include "SPF/Logging/Logger.hpp"
#include "SPF/Logging/LoggerFactory.hpp"
#include "SPF/SPF_API/SPF_GameSettings_API.h"
#include "SPF/System/PathManager.hpp"
#include "SPF/Utils/Windows.hpp"  // IWYU pragma: keep

#include "nlohmann/json_fwd.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <MinHook.h>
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

constexpr const char* kPinnedKey = "settings.game_overrides";

std::shared_ptr<Logging::Logger> Log() { return Logging::LoggerFactory::GetInstance().GetLogger("GameSettingsService"); }

std::string Describe(std::string_view owner) { return owner == GameSettingsService::kPlayer ? "the player" : "plugin '" + std::string(owner) + "'"; }

bool IsReadable(const void* ptr, size_t size) { return ptr != nullptr && !IsBadReadPtr(ptr, size); }

}  // namespace

GameSettingsService& GameSettingsService::GetInstance() {
  static GameSettingsService instance;
  return instance;
}

void GameSettingsService::Initialize(Config::IConfigService& configService) {
  std::scoped_lock lock(m_mutex);
  m_configService = &configService;
  m_active = true;
}

void GameSettingsService::Locate() {
  // The search takes a while: settings stay readable by others in the meantime.
  Finders::GameSettingsDataFinder finder;
  const bool needed = !IsReady();
  const bool found = needed && finder.TryFind();

  std::scoped_lock lock(m_mutex);
  if (found && !m_memory) {
    m_memory.emplace(finder.GetListHeadAddr(), finder.GetLayout(), &IsReadable);
    m_saveAddr = finder.GetSaveAddr();
    m_saveGlobalAddr = finder.GetSaveGlobalAddr();
    if (m_memory->CanWrite()) m_overrides.emplace(*m_memory);
  }
  if (!m_memory || !m_active) return;

  if (m_overrides && InstallSaveHook()) {
    ApplyPins();
  } else {
    Log()->Warn("Settings can be read but not changed with this game version.");
  }
}

void GameSettingsService::OnWorldReady() {
  std::scoped_lock lock(m_mutex);
  if (!CanWrite()) return;

  FollowProfile();
  ApplyPins();
}

void GameSettingsService::FollowProfile() {
  const std::filesystem::path profileDir = System::PathManager::GetCurrentProfilePath();
  if (profileDir == m_profileDir) return;
  m_overrides->ForgetProfile();
  m_profileDir = profileDir;
}

void GameSettingsService::Shutdown() {
  std::scoped_lock lock(m_mutex);
  if (CanWrite()) {
    const int restored = m_overrides->RestoreAll();
    if (restored > 0) Log()->Info("{} setting(s) put back to the player's value.", restored);
  }
  RemoveSaveHook();
  m_savedBy.clear();
  m_savedPrev.clear();
  m_pluginChangeNotices.clear();
  m_profileDir.clear();
  m_configService = nullptr;
  m_active = false;
}

bool GameSettingsService::IsReady() {
  std::scoped_lock lock(m_mutex);
  return m_memory.has_value();
}

std::optional<std::string> GameSettingsService::Get(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  if (auto value = ReadMemory(name)) return value;
  const ControlEntry* control = FindControl(name);
  return control ? std::optional(control->value) : std::nullopt;
}

bool GameSettingsService::IsLive(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return ReadMemory(name).has_value();
}

SPF_GSet_Category GameSettingsService::CategoryOf(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  if (ReadMemory(name)) return CategoryOfSetting(name);
  const ControlEntry* control = FindControl(name);
  return control ? CategoryOfControl(control->kind, control->name) : SPF_GSET_CATEGORY_UNKNOWN;
}

int GameSettingsService::Count(SPF_GSet_Category category) {
  std::scoped_lock lock(m_mutex);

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
  std::scoped_lock lock(m_mutex);
  const auto names = m_namesByCategory.find(category);
  if (names == m_namesByCategory.end() || index < 0 || static_cast<size_t>(index) >= names->second.size()) return std::nullopt;
  return names->second[static_cast<size_t>(index)];
}

std::vector<std::string> GameSettingsService::List() {
  std::scoped_lock lock(m_mutex);
  std::vector<std::string> names = m_memory ? m_memory->Names() : std::vector<std::string>{};
  std::sort(names.begin(), names.end());
  names.erase(std::unique(names.begin(), names.end()), names.end());
  return names;
}

std::optional<std::string> GameSettingsService::GetDefault(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return m_memory ? m_memory->ReadDefault(name) : std::nullopt;
}

bool GameSettingsService::IsReadOnly(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return m_memory && m_memory->IsReadOnly(name);
}

bool GameSettingsService::CanSet(std::string_view name, std::string_view owner) {
  std::scoped_lock lock(m_mutex);
  return CanWrite() && ReadMemory(name) && !m_memory->IsReadOnly(name) && m_overrides->IsAllowed(name, owner);
}

bool GameSettingsService::Set(std::string_view name, const std::string& value, bool permanent, std::string_view owner) {
  std::scoped_lock lock(m_mutex);
  if (!CanWrite()) return false;
  FollowProfile();

  const auto file = m_memory->FileOf(name);
  if (permanent && !file) {
    Log()->Warn("'{}' was not changed for {}: the game does not save this setting.", name, Describe(owner));
    return false;
  }

  const std::string before = ReadMemory(name).value_or("");
  const std::vector<std::string> owners = m_overrides->OwnersOf(name);
  if (!m_overrides->Set(name, value, owner)) {
    Log()->Warn("'{}' = \"{}\" from {} was refused.", name, value, Describe(owner));
    return false;
  }

  const bool isConflict = owner != kPlayer && std::any_of(owners.begin(), owners.end(), [&](const std::string& other) { return other != owner; });
  if (isConflict && before != value) Log()->Warn("Several plugins change '{}': {} replaced the value of {}.", name, Describe(owner), Describe(owners.back()));

  if (permanent) {
    m_overrides->Keep(name);
    m_savedBy.insert_or_assign(std::string(ClampName(name)), std::string(owner));
    m_savedPrev.insert_or_assign(std::string(ClampName(name)), before);
    if (*file == SettingFile::Global) SaveGlobalConfig();
  }
  if (owner != kPlayer && before != value) {
    m_pluginChangeNotices.push_back({std::string(owner), std::string(name), before, value});
  }
  if (before != value || permanent) Log()->Info("'{}' = \"{}\" (was \"{}\") from {}, {}.", name, value, before, Describe(owner), permanent ? "saved" : "for this session");
  return true;
}

int GameSettingsService::SaveAll() {
  std::scoped_lock lock(m_mutex);
  if (!CanWrite()) return 0;

  int saved = 0;
  bool saveGlobal = false;
  for (const std::string& name : m_overrides->Names()) {
    const auto file = m_memory->FileOf(name);
    const auto owners = m_overrides->OwnersOf(name);
    if (!file || owners.empty() || owners.back() != kPlayer) continue;
    const std::string previous = m_overrides->OriginalOf(name).value_or("");
    m_overrides->Keep(name);
    m_savedPrev.insert_or_assign(name, previous);
    m_savedBy.insert_or_assign(name, std::string(kPlayer));
    saveGlobal |= *file == SettingFile::Global;
    ++saved;
  }
  if (saveGlobal) SaveGlobalConfig();
  return saved;
}

bool GameSettingsService::Restore(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return CanWrite() && m_overrides->Restore(name);
}

int GameSettingsService::RestoreAll() {
  std::scoped_lock lock(m_mutex);
  int restored = 0;
  if (CanWrite()) {
    for (const std::string& name : m_overrides->Names()) restored += m_overrides->Restore(name) ? 1 : 0;
  }
  return restored;
}

bool GameSettingsService::Release(std::string_view name, std::string_view plugin) {
  std::scoped_lock lock(m_mutex);
  return CanWrite() && m_overrides->Release(name, plugin);
}

void GameSettingsService::ReleaseAll(std::string_view plugin) {
  std::scoped_lock lock(m_mutex);
  if (CanWrite()) m_overrides->ReleaseAll(plugin);
}

bool GameSettingsService::SetFrameworkOverride(std::string_view name, const std::string& value) {
  std::scoped_lock lock(m_mutex);
  if (CanWrite()) FollowProfile();
  if (!CanWrite() || !m_configService || !m_overrides->Pin(name, value)) {
    Log()->Warn("'{}' = \"{}\" could not be pinned.", name, value);
    return false;
  }
  const std::string key(ClampName(name));
  m_configService->SetValue("framework", std::string(kPinnedKey) + "." + key, nlohmann::ordered_json(value));
  m_configService->SaveComponentConfig("framework");
  m_savedBy.erase(key);
  m_savedPrev.erase(key);
  Log()->Info("'{}' = \"{}\" is pinned in framework_settings.json.", key, value);
  return true;
}

bool GameSettingsService::IsFrameworkLocked(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return m_overrides && m_overrides->IsPinned(name);
}

bool GameSettingsService::ClearFrameworkOverride(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  if (!m_configService) return false;

  const std::string key(ClampName(name));
  const std::string path = std::string(kPinnedKey) + "." + key;
  if (m_overrides && m_overrides->IsPinned(name)) {
    if (!m_overrides->Unpin(name)) {
      Log()->Warn("'{}' could not be unpinned.", name);
      return false;
    }
  } else if (!m_configService->HasKey("framework", path)) {
    return false;
  }
  m_configService->RemoveKey("framework", path);
  m_configService->SaveComponentConfig("framework");
  Log()->Info("'{}' was removed from framework_settings.json.", key);
  return true;
}

std::vector<std::string> GameSettingsService::GetOverrideNames() {
  std::scoped_lock lock(m_mutex);
  return m_overrides ? m_overrides->Names() : std::vector<std::string>{};
}

std::vector<std::string> GameSettingsService::GetOverrideOwners(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  return m_overrides ? m_overrides->OwnersOf(name) : std::vector<std::string>{};
}

std::optional<std::string> GameSettingsService::SavedBy(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  const auto found = m_savedBy.find(ClampName(name));
  return found != m_savedBy.end() ? std::optional(found->second) : std::nullopt;
}

std::optional<std::string> GameSettingsService::SavedPrevious(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  const auto found = m_savedPrev.find(ClampName(name));
  return found != m_savedPrev.end() ? std::optional(found->second) : std::nullopt;
}

std::optional<std::string> GameSettingsService::OriginalValueOf(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  if (!m_overrides) return std::nullopt;
  return m_overrides->OriginalOf(name);
}

bool GameSettingsService::IsProfileSetting(std::string_view name) {
  std::scoped_lock lock(m_mutex);
  const auto file = m_memory ? m_memory->FileOf(name) : std::nullopt;
  return file && *file != SettingFile::Global;
}

void GameSettingsService::LogAllSettings() {
  std::scoped_lock lock(m_mutex);
  if (!m_memory) return;

  const auto typeName = [](SettingType type) {
    switch (type) {
      case SettingType::Int:
        return "int";
      case SettingType::Float:
        return "float";
      case SettingType::String:
        return "string";
      default:
        return "unknown type";
    }
  };
  const std::vector<std::string> names = List();
  std::map<std::string, int> countByPrefix;
  for (const std::string& name : names) ++countByPrefix[name.substr(0, name.find('_'))];

  const auto logger = Log();
  logger->Info("<<<---------- GAME SETTINGS REPORT ({} settings) ---------->>>", names.size());
  for (const auto& [prefix, count] : countByPrefix) logger->Info("  {:<8} {:>4}", prefix + "_*", count);
  for (const std::string& name : names) {
    logger->Debug("  {} = \"{}\" [default \"{}\"] [{}]{}", name, ReadMemory(name).value_or(""), m_memory->ReadDefault(name).value_or(""), typeName(m_memory->TypeOf(name)), m_memory->IsReadOnly(name) ? " (read-only)" : "");
  }
  logger->Info("<<<--------------------------------------------------->>>");
}

std::vector<GameSettingsService::PluginChangeNotice> GameSettingsService::DrainPluginChangeNotices() {
  std::scoped_lock lock(m_mutex);
  std::vector<PluginChangeNotice> notices;
  notices.swap(m_pluginChangeNotices);
  return notices;
}

bool GameSettingsService::HookedSave(void* stream, int32_t file) {
  auto& self = GetInstance();
  std::scoped_lock lock(self.m_mutex);
  const auto save = [&] { return self.m_originalSave(stream, file); };
  return self.m_overrides->SaveWithPlayerValues(save);
}

bool GameSettingsService::InstallSaveHook() {
  if (m_originalSave) return true;

  const MH_STATUS initialized = MH_Initialize();
  if (initialized != MH_OK && initialized != MH_ERROR_ALREADY_INITIALIZED) return false;

  void* target = reinterpret_cast<void*>(m_saveAddr);
  void* original = nullptr;
  if (MH_CreateHook(target, reinterpret_cast<void*>(&GameSettingsService::HookedSave), &original) != MH_OK) return false;
  m_originalSave = reinterpret_cast<bool (*)(void*, int32_t)>(original);
  if (MH_EnableHook(target) == MH_OK) return true;

  RemoveSaveHook();
  return false;
}

void GameSettingsService::RemoveSaveHook() {
  if (!m_originalSave) return;
  MH_DisableHook(reinterpret_cast<void*>(m_saveAddr));
  MH_RemoveHook(reinterpret_cast<void*>(m_saveAddr));
  m_originalSave = nullptr;
}

void GameSettingsService::SaveGlobalConfig() { reinterpret_cast<void (*)()>(m_saveGlobalAddr)(); }

void GameSettingsService::ApplyPins() {
  if (!m_configService) return;
  const auto pins = m_configService->GetValue("framework", kPinnedKey, nlohmann::ordered_json::object());
  if (!pins.is_object()) return;

  for (const auto& [name, stored] : pins.items()) {
    const auto& value = stored.is_object() && stored.contains("_value") ? stored["_value"] : stored;
    if (!value.is_string() || !m_overrides->Pin(name, value.get<std::string>())) Log()->Warn("The pinned value of '{}' in framework_settings.json could not be applied.", name);
  }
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
