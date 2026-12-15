#include "SPF/Data/GameData/GameSettings/SettingListReader.hpp"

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

SettingListReader::SettingListReader(uintptr_t headAddr, SettingLayout layout, ReadableFn readable) : m_headAddr(headAddr), m_layout(layout), m_readable(readable) {}

std::optional<std::string> SettingListReader::Read(std::string_view name) {
  const uintptr_t node = FindNode(ClampName(name));
  const uintptr_t source = node != 0 ? ResolveParent(node) : 0;
  if (source == 0) return std::nullopt;

  const bool useDefault = *reinterpret_cast<const uint8_t*>(source + m_layout.useDefaultFlag) != 0;
  const int32_t textOffset = useDefault ? m_layout.defaultText : m_layout.currentText;
  return std::string(BoundedText(source + textOffset, static_cast<size_t>(m_layout.textCapacity)));
}

std::vector<std::string> SettingListReader::Names() const {
  std::vector<std::string> names;
  ForEachNode([&](uintptr_t node) {
    const std::string_view name = NameOf(node);
    if (!name.empty()) names.emplace_back(name);
    return true;
  });
  return names;
}

uintptr_t SettingListReader::ReadHead() const { return m_readable(reinterpret_cast<const void*>(m_headAddr), sizeof(uintptr_t)) ? ReadPointer(m_headAddr) : 0; }

void SettingListReader::ForEachNode(const std::function<bool(uintptr_t)>& visit) const {
  std::unordered_set<uintptr_t> visited;
  uintptr_t node = ReadHead();
  while (IsNodeReadable(node) && visited.size() < kMaxNodes && visited.insert(node).second) {
    if (!visit(node)) return;
    node = ReadPointer(node + m_layout.next);
  }
}

bool SettingListReader::IsNodeReadable(uintptr_t node) const {
  const int32_t lastPointer = std::max(m_layout.next, m_layout.parent);
  const size_t pointersEnd = static_cast<size_t>(lastPointer) + sizeof(uintptr_t);
  const size_t textEnd = static_cast<size_t>(std::max(m_layout.defaultText, m_layout.currentText) + m_layout.textCapacity);
  return node != 0 && m_readable(reinterpret_cast<const void*>(node), std::max(pointersEnd, textEnd));
}

std::string_view SettingListReader::NameOf(uintptr_t node) const { return BoundedText(node + m_layout.name, kMaxSettingNameLength); }

uintptr_t SettingListReader::FindNode(std::string_view name) {
  if (name.empty()) return 0;
  if (const uintptr_t node = FindIndexed(name)) return node;

  // Either unknown, or the indexed node no longer carries this name.
  if (!m_index.contains(name) && !IsIndexOutdated()) return 0;
  RebuildIndex();
  return FindIndexed(name);
}

uintptr_t SettingListReader::FindIndexed(std::string_view name) const {
  const auto found = m_index.find(name);
  if (found == m_index.end() || !IsNodeReadable(found->second) || NameOf(found->second) != name) return 0;
  return found->second;
}

void SettingListReader::RebuildIndex() {
  m_index.clear();
  ForEachNode([&](uintptr_t node) {
    m_index.emplace(NameOf(node), node);
    return true;
  });
  m_indexedHead = ReadHead();
  m_indexedAt = std::chrono::steady_clock::now();
}

bool SettingListReader::IsIndexOutdated() const {
  // The game adds settings at the head of the list. The delay is a safety net for
  // a walk that was cut short.
  return !m_indexedAt || ReadHead() != m_indexedHead || std::chrono::steady_clock::now() - *m_indexedAt >= kMaxIndexAge;
}

uintptr_t SettingListReader::ResolveParent(uintptr_t node) const {
  for (int depth = 0; depth <= kMaxParents; ++depth) {
    const uintptr_t parent = ReadPointer(node + m_layout.parent);
    if (parent == 0) return node;
    if (!IsNodeReadable(parent)) return 0;
    node = parent;
  }
  return 0;
}

}  // namespace SPF::Data::GameData::GameSettings
