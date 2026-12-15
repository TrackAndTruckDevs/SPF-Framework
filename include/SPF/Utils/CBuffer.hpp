#pragma once

#include <algorithm>
#include <cstddef>
#include <string_view>

namespace SPF::Utils {

/**
 * @brief Copies text into a C buffer, cut if needed and always NUL-terminated.
 * @param out Destination; may be null.
 * @param size Size of out in bytes; nothing is written if it is not positive.
 * @return Full length of text, without the NUL.
 */
inline int CopyToBuffer(std::string_view text, char* out, int size) {
  if (out && size > 0) {
    const size_t length = std::min(text.size(), static_cast<size_t>(size) - 1);
    std::copy_n(text.data(), length, out);
    out[length] = '\0';
  }
  return static_cast<int>(text.size());
}

}  // namespace SPF::Utils
