#include "SPF/Data/GameData/GameSettings/SettingValue.hpp"

#include <charconv>
#include <cmath>
#include <string_view>
#include <system_error>

namespace SPF::Data::GameData::GameSettings {

namespace {

template <typename T>
bool ParseWhole(std::string_view text, T& out) {
  T value{};
  const char* end = text.data() + text.size();
  const auto [parsedEnd, error] = std::from_chars(text.data(), end, value);
  if (error != std::errc{} || parsedEnd != end) return false;
  out = value;
  return true;
}

}  // namespace

std::string_view ClampName(std::string_view name) { return name.substr(0, kMaxSettingNameLength); }

bool ParseInt(std::string_view text, int& out) { return ParseWhole(text, out); }

bool ParseFloat(std::string_view text, float& out) {
  float value = 0.0f;
  if (!ParseWhole(text, value) || !std::isfinite(value)) return false;
  out = value;
  return true;
}

}  // namespace SPF::Data::GameData::GameSettings
