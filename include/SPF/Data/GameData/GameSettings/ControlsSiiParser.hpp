#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace SPF::Data::GameData::GameSettings {

enum class ControlKind { Device, Input, Constant, Mix };

/** @brief One line of the profile's controls.sii. */
struct ControlEntry {
  std::string name;
  std::string value;  ///< Raw game expression, without the surrounding backticks.
  ControlKind kind = ControlKind::Mix;
};

/**
 * @brief Parses a plain-text controls.sii.
 * @return nullopt when the text is not a complete SiiNunit document
 *         (binary, encrypted or only partly written).
 */
std::optional<std::vector<ControlEntry>> ParseControlsSii(std::string_view text);

}  // namespace SPF::Data::GameData::GameSettings
