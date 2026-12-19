#pragma once

#include <cstddef>
#include <string_view>

namespace SPF::Data::GameData::GameSettings {

/** @brief Longest setting name the game stores (32-byte buffer including the NUL). */
inline constexpr size_t kMaxSettingNameLength = 31;

/** @brief Cuts a name to the length the game stores. */
std::string_view ClampName(std::string_view name);

/**
 * @brief Converts setting text to a number.
 * @details The whole text must be a number; otherwise returns false and leaves
 *          out untouched. Independent of the process locale.
 */
bool ParseInt(std::string_view text, int& out);
bool ParseFloat(std::string_view text, float& out);

}  // namespace SPF::Data::GameData::GameSettings
