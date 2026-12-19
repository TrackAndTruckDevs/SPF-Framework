#include "SPF/Data/GameData/GameSettings/ControlsSiiParser.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

namespace {

constexpr std::string_view kBlank = " \t\r\n";

std::string_view Trim(std::string_view text) {
  const size_t first = text.find_first_not_of(kBlank);
  if (first == std::string_view::npos) return {};
  return text.substr(first, text.find_last_not_of(kBlank) - first + 1);
}

/** @brief Removes and returns the text before the first space. */
std::string_view TakeWord(std::string_view& text) {
  const size_t space = text.find(' ');
  const std::string_view word = text.substr(0, space);
  text = space == std::string_view::npos ? std::string_view{} : Trim(text.substr(space));
  return word;
}

std::optional<ControlKind> KindOf(std::string_view word) {
  if (word == "device") return ControlKind::Device;
  if (word == "input") return ControlKind::Input;
  if (word == "constant") return ControlKind::Constant;
  if (word == "mix") return ControlKind::Mix;
  return std::nullopt;
}

/** @brief Parses: config_lines[N]: "<kind> <name> <value>" */
std::optional<ControlEntry> ParseLine(std::string_view line) {
  line = Trim(line);
  if (!line.starts_with("config_lines[")) return std::nullopt;

  const size_t open = line.find("]: \"");
  if (open == std::string_view::npos) return std::nullopt;
  std::string_view content = line.substr(open + 4);
  if (!content.ends_with('"')) return std::nullopt;
  content.remove_suffix(1);

  const auto kind = KindOf(TakeWord(content));
  const std::string_view name = TakeWord(content);
  if (!kind || name.empty() || content.empty()) return std::nullopt;

  if (content.size() >= 2 && content.front() == '`' && content.back() == '`') {
    content = content.substr(1, content.size() - 2);
  }
  return ControlEntry{std::string(name), std::string(content), *kind};
}

/** @brief True when every block opened on its own line is closed. */
bool IsComplete(std::string_view text) {
  int depth = 0;
  bool opened = false;
  while (!text.empty()) {
    const size_t end = text.find('\n');
    const std::string_view line = Trim(text.substr(0, end));
    if (line.ends_with('{')) {
      ++depth;
      opened = true;
    } else if (line == "}") {
      --depth;
    }
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
  }
  return opened && depth == 0;
}

}  // namespace

std::optional<std::vector<ControlEntry>> ParseControlsSii(std::string_view text) {
  if (text.starts_with("\xEF\xBB\xBF")) text.remove_prefix(3);
  if (!text.starts_with("SiiNunit") || !IsComplete(text)) return std::nullopt;

  std::vector<ControlEntry> entries;
  while (!text.empty()) {
    const size_t end = text.find('\n');
    if (auto entry = ParseLine(text.substr(0, end))) entries.push_back(std::move(*entry));
    text = end == std::string_view::npos ? std::string_view{} : text.substr(end + 1);
  }
  return entries;
}

}  // namespace SPF::Data::GameData::GameSettings
