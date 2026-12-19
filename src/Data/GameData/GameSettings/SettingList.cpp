#include "SPF/Data/GameData/GameSettings/SettingList.hpp"

#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <utility>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

namespace {

constexpr size_t kMaxNodes = 16384;
constexpr int kMaxParents = 16;
constexpr std::chrono::seconds kMaxIndexAge{1};

std::string_view BoundedText(uintptr_t address, size_t capacity) {
  const char* text = reinterpret_cast<const char*>(address);
  return {text, static_cast<size_t>(std::find(text, text + capacity, '\0') - text)};
}

uintptr_t ReadPointer(uintptr_t address) { return *reinterpret_cast<const uintptr_t*>(address); }

}  // namespace

SettingList::SettingList(uintptr_t headAddr, SettingLayout layout, ReadableFn readable) : m_headAddr(headAddr), m_layout(layout), m_readable(readable) {}

uintptr_t SettingList::FindSource(std::string_view name) {
  const uintptr_t node = FindNode(ClampName(name));
  return node != 0 ? ResolveParent(node) : 0;
}

std::optional<std::string> SettingList::Read(std::string_view name) {
  const uintptr_t source = FindSource(name);
  if (source == 0) return std::nullopt;

  const bool readOnly = *reinterpret_cast<const uint8_t*>(source + m_layout.readOnlyFlag) != 0;
  const int32_t textOffset = readOnly ? m_layout.defaultText : m_layout.currentText;
  return std::string(BoundedText(source + textOffset, static_cast<size_t>(m_layout.textCapacity)));
}

std::optional<std::string> SettingList::ReadDefault(std::string_view name) {
  const uintptr_t source = FindSource(name);
  if (source == 0) return std::nullopt;
  return std::string(BoundedText(source + m_layout.defaultText, static_cast<size_t>(m_layout.textCapacity)));
}

bool SettingList::IsReadOnly(std::string_view name) {
  const uintptr_t source = FindSource(name);
  return source != 0 && *reinterpret_cast<const uint8_t*>(source + m_layout.readOnlyFlag) != 0;
}

std::optional<SettingFile> SettingList::FileOf(std::string_view name) {
  const uintptr_t node = CanWrite() ? FindNode(ClampName(name)) : 0;
  if (node == 0 || *reinterpret_cast<const uint8_t*>(node + m_layout.savedFlag) == 0) return std::nullopt;
  return static_cast<SettingFile>(*reinterpret_cast<const int32_t*>(node + m_layout.file));
}

SettingType SettingList::TypeOf(std::string_view name) {
  const uintptr_t node = m_layout.type != 0 ? FindNode(ClampName(name)) : 0;
  return node != 0 ? static_cast<SettingType>(*reinterpret_cast<const int32_t*>(node + m_layout.type)) : SettingType::Unknown;
}

bool SettingList::IsAcceptable(std::string_view name, const std::string& text) {
  if (text.size() >= static_cast<size_t>(m_layout.textCapacity)) return false;

  // The text ends up between quotes on one line of a configuration file.
  const auto breaksFile = [](char c) { return c == '"' || static_cast<unsigned char>(c) < 0x20; };
  if (std::any_of(text.begin(), text.end(), breaksFile)) return false;

  int asInt = 0;
  float asFloat = 0.0f;
  switch (TypeOf(name)) {
    case SettingType::Int:
      return ParseInt(text, asInt);
    case SettingType::Float:
      return ParseFloat(text, asFloat);
    default:
      return true;
  }
}

bool SettingList::Write(std::string_view name, const std::string& text) {
  if (!CanWrite() || !IsAcceptable(name, text) || IsReadOnly(name)) return false;
  const uintptr_t node = FindSource(name) != 0 ? FindNode(ClampName(name)) : 0;
  if (node == 0) return false;

  const uintptr_t slot = ReadPointer(node) + static_cast<uintptr_t>(m_layout.setterSlot);
  if (!m_readable(reinterpret_cast<const void*>(slot), sizeof(uintptr_t))) return false;

  // The setter returns a bool in AL only: reading more would turn a refusal into a success.
  using Setter = bool (*)(void* setting, const char* text);
  return reinterpret_cast<Setter>(ReadPointer(slot))(reinterpret_cast<void*>(node), text.c_str());
}

void SettingList::SwapText(std::string_view name, const std::string& expected, const std::string& text) {
  const size_t capacity = static_cast<size_t>(m_layout.textCapacity);
  if (text.size() >= capacity) return;

  uintptr_t node = FindNode(ClampName(name));
  for (int depth = 0; depth <= kMaxParents && IsNodeReadable(node); ++depth) {
    if (BoundedText(node + m_layout.currentText, capacity) == expected) {
      char* stored = reinterpret_cast<char*>(node + m_layout.currentText);
      std::copy_n(text.c_str(), text.size() + 1, stored);
      // Have the game read the number again, in case it did so between two swaps.
      stored[capacity] = 0;
    }
    node = ReadPointer(node + m_layout.parent);
  }
}

std::vector<std::string> SettingList::Names() const {
  std::vector<std::string> names;
  ForEachNode([&](uintptr_t node) {
    const std::string_view name = NameOf(node);
    if (!name.empty()) names.emplace_back(name);
    return true;
  });
  return names;
}

uintptr_t SettingList::ReadHead() const { return m_readable(reinterpret_cast<const void*>(m_headAddr), sizeof(uintptr_t)) ? ReadPointer(m_headAddr) : 0; }

void SettingList::ForEachNode(const std::function<bool(uintptr_t)>& visit) const {
  std::unordered_set<uintptr_t> visited;
  uintptr_t node = ReadHead();
  while (IsNodeReadable(node) && visited.size() < kMaxNodes && visited.insert(node).second) {
    if (!visit(node)) return;
    node = ReadPointer(node + m_layout.next);
  }
}

bool SettingList::IsNodeReadable(uintptr_t node) const {
  const int32_t lastPointer = std::max(m_layout.next, m_layout.parent);
  const size_t pointersEnd = static_cast<size_t>(lastPointer) + sizeof(uintptr_t);
  const size_t textEnd = static_cast<size_t>(std::max(m_layout.defaultText, m_layout.currentText) + m_layout.textCapacity);
  return node != 0 && m_readable(reinterpret_cast<const void*>(node), std::max(pointersEnd, textEnd));
}

std::string_view SettingList::NameOf(uintptr_t node) const { return BoundedText(node + m_layout.name, kMaxSettingNameLength); }

uintptr_t SettingList::FindNode(std::string_view name) {
  if (name.empty()) return 0;
  if (const uintptr_t node = FindIndexed(name)) return node;

  // Either unknown, or the indexed node no longer carries this name.
  if (!m_index.contains(name) && !IsIndexOutdated()) return 0;
  RebuildIndex();
  return FindIndexed(name);
}

uintptr_t SettingList::FindIndexed(std::string_view name) const {
  const auto found = m_index.find(name);
  if (found == m_index.end() || !IsNodeReadable(found->second) || NameOf(found->second) != name) return 0;
  return found->second;
}

void SettingList::RebuildIndex() {
  m_index.clear();
  ForEachNode([&](uintptr_t node) {
    m_index.emplace(NameOf(node), node);
    return true;
  });
  m_indexedHead = ReadHead();
  m_indexedAt = std::chrono::steady_clock::now();
}

bool SettingList::IsIndexOutdated() const {
  // The game adds settings at the head of the list. The delay is a safety net for
  // a walk that was cut short.
  return !m_indexedAt || ReadHead() != m_indexedHead || std::chrono::steady_clock::now() - *m_indexedAt >= kMaxIndexAge;
}

uintptr_t SettingList::ResolveParent(uintptr_t node) const {
  for (int depth = 0; depth <= kMaxParents; ++depth) {
    const uintptr_t parent = ReadPointer(node + m_layout.parent);
    if (parent == 0) return node;
    if (!IsNodeReadable(parent)) return 0;
    node = parent;
  }
  return 0;
}

}  // namespace SPF::Data::GameData::GameSettings
