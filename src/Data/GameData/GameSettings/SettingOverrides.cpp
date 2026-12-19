#include "SPF/Data/GameData/GameSettings/SettingOverrides.hpp"

#include "SPF/Data/GameData/GameSettings/SettingList.hpp"
#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"

#include <algorithm>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

SettingOverrides::Override* SettingOverrides::Find(std::string_view name) {
  const auto found = m_entries.find(ClampName(name));
  if (found == m_entries.end()) return nullptr;

  const auto current = m_settings.Read(found->first);
  if (!current || *current == found->second.applied) return &found->second;

  // Changed from outside: by the player in the Options menu, or by a profile load.
  if (!found->second.pinned) {
    m_entries.erase(found);
    return nullptr;
  }
  found->second.original = *current;
  found->second.applied = *current;
  return &found->second;
}

bool SettingOverrides::Apply(std::string_view name, const std::string& value, Override& entry) {
  if (!m_settings.Write(name, value)) return false;
  entry.applied = m_settings.Read(name).value_or(value);
  return true;
}

bool SettingOverrides::IsAllowed(std::string_view name, std::string_view owner) {
  const Override* entry = Find(name);
  if (!entry) return true;
  if (entry->pinned) return false;
  const auto isPlayer = [](const auto& value) { return value.first == kPlayer; };
  return owner == kPlayer || std::none_of(entry->values.begin(), entry->values.end(), isPlayer);
}

bool SettingOverrides::Set(std::string_view name, const std::string& value, std::string_view owner) {
  const auto current = m_settings.Read(name);
  if (!current || !IsAllowed(name, owner)) return false;

  Override entry{.original = *current};
  if (const Override* existing = Find(name)) entry = *existing;
  if (!Apply(name, value, entry)) return false;

  std::erase_if(entry.values, [&](const auto& other) { return other.first == owner; });
  entry.values.emplace_back(owner, value);
  m_entries.insert_or_assign(std::string(ClampName(name)), std::move(entry));
  return true;
}

void SettingOverrides::Keep(std::string_view name) {
  const auto found = m_entries.find(ClampName(name));
  if (found != m_entries.end() && !found->second.pinned) m_entries.erase(found);
}

bool SettingOverrides::Restore(std::string_view name) {
  Override* entry = Find(name);
  if (!entry || entry->pinned) return false;
  if (!Apply(name, entry->original, *entry)) return false;
  Keep(name);
  return true;
}

bool SettingOverrides::Release(std::string_view name, std::string_view owner) {
  Override* entry = Find(name);
  if (!entry || entry->pinned) return false;

  const bool wasInEffect = !entry->values.empty() && entry->values.back().first == owner;
  if (std::erase_if(entry->values, [&](const auto& value) { return value.first == owner; }) == 0) return false;
  if (entry->values.empty()) return Restore(name);
  return !wasInEffect || Apply(name, entry->values.back().second, *entry);
}

void SettingOverrides::ReleaseAll(std::string_view owner) {
  for (const std::string& name : Names()) Release(name, owner);
}

int SettingOverrides::RestoreAll() {
  Map entries;
  entries.swap(m_entries);

  int restored = 0;
  for (auto& [name, entry] : entries) {
    if (m_settings.Read(name) == entry.applied && Apply(name, entry.original, entry)) ++restored;
  }
  return restored;
}

bool SettingOverrides::Pin(std::string_view name, const std::string& value) {
  const auto current = m_settings.Read(name);
  if (!current) return false;

  Override entry{.original = *current};
  if (const Override* existing = Find(name)) entry = *existing;
  if (!Apply(name, value, entry)) return false;

  entry.values.clear();
  entry.pinned = true;
  m_entries.insert_or_assign(std::string(ClampName(name)), std::move(entry));
  return true;
}

bool SettingOverrides::IsPinned(std::string_view name) const {
  const auto found = m_entries.find(ClampName(name));
  return found != m_entries.end() && found->second.pinned;
}

bool SettingOverrides::Unpin(std::string_view name) {
  Override* entry = Find(name);
  if (!entry || !entry->pinned) return false;
  if (!Apply(name, entry->original, *entry)) return false;
  entry->pinned = false;
  Keep(name);
  return true;
}

void SettingOverrides::ForgetProfile() {
  std::erase_if(m_entries, [&](auto& item) {
    const auto file = m_settings.FileOf(item.first);
    if (!file || *file == SettingFile::Global) return false;
    // Same value as before: it is the one the new profile holds.
    item.second.original = m_settings.Read(item.first).value_or(item.second.original);
    item.second.applied = item.second.original;
    return !item.second.pinned;
  });
}

bool SettingOverrides::SaveWithPlayerValues(const std::function<bool()>& save) {
  std::vector<std::string> names;
  for (const auto& [name, entry] : m_entries) names.push_back(name);
  std::erase_if(names, [&](const std::string& name) { return Find(name) == nullptr; });

  const Map entries = m_entries;
  for (const std::string& name : names) {
    const Override& entry = entries.at(name);
    m_settings.SwapText(name, entry.applied, entry.original);
  }
  const bool saved = save();
  for (const std::string& name : names) {
    const Override& entry = entries.at(name);
    if (entry.applied != entry.original) m_settings.SwapText(name, entry.original, entry.applied);
  }
  return saved;
}

std::vector<std::string> SettingOverrides::Names() {
  std::vector<std::string> names;
  for (const auto& [name, entry] : m_entries) {
    if (!entry.pinned) names.push_back(name);
  }
  std::erase_if(names, [&](const std::string& name) { return Find(name) == nullptr; });
  return names;
}

std::optional<std::string> SettingOverrides::OriginalOf(std::string_view name) {
  Override* entry = Find(name);
  return entry ? std::optional(entry->original) : std::nullopt;
}

std::vector<std::string> SettingOverrides::OwnersOf(std::string_view name) const {
  std::vector<std::string> owners;
  const auto found = m_entries.find(ClampName(name));
  if (found == m_entries.end()) return owners;
  for (const auto& [owner, value] : found->second.values) owners.push_back(owner);
  return owners;
}

}  // namespace SPF::Data::GameData::GameSettings
