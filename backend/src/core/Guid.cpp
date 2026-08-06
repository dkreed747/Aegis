#include "aegis/core/Guid.hpp"

#include <algorithm>

static const char kHexDigits[] = "0123456789abcdef";

// Byte offsets after which the canonical form inserts a dash.
static const std::size_t kDashAfter[] = {4U, 6U, 8U, 10U};

static bool isDashPosition(std::size_t byteIndex) {
  for (std::size_t i = 0U; i < (sizeof(kDashAfter) / sizeof(kDashAfter[0])); ++i) {
    if (kDashAfter[i] == byteIndex) {
      return true;
    }
  }
  return false;
}

static bool hexValue(char c, uint8_t* out) {
  if ((c >= '0') && (c <= '9')) {
    *out = static_cast<uint8_t>(c - '0');
    return true;
  }
  if ((c >= 'a') && (c <= 'f')) {
    *out = static_cast<uint8_t>((c - 'a') + 10);
    return true;
  }
  if ((c >= 'A') && (c <= 'F')) {
    *out = static_cast<uint8_t>((c - 'A') + 10);
    return true;
  }
  return false;
}

namespace aegis::core {

Guid::Guid(const Bytes& bytes) : bytes_(bytes) {}

const Guid::Bytes& Guid::bytes() const { return bytes_; }

bool Guid::isNil() const {
  return std::all_of(bytes_.begin(), bytes_.end(), [](uint8_t b) { return b == 0U; });
}

std::string Guid::toString() const {
  std::string out;
  out.reserve((kByteCount * 2U) + 4U);
  for (std::size_t i = 0U; i < kByteCount; ++i) {
    if (isDashPosition(i)) {
      out.push_back('-');
    }
    out.push_back(kHexDigits[(bytes_[i] >> 4U) & 0x0FU]);
    out.push_back(kHexDigits[bytes_[i] & 0x0FU]);
  }
  return out;
}

std::string Guid::toShortString() const {
  // Head AND tail. Taking only the head collapses structured identifiers whose
  // entropy sits at the end -- autopilot's platform_id is
  // 00000000-0000-0000-0000-00000000c0fe, which a head-only label renders as
  // "00000000", indistinguishable from the nil GUID.
  std::string out;
  out.reserve(8U);
  const std::size_t tailStart = kByteCount - 2U;
  for (std::size_t i = 0U; i < 2U; ++i) {
    out.push_back(kHexDigits[(bytes_[i] >> 4U) & 0x0FU]);
    out.push_back(kHexDigits[bytes_[i] & 0x0FU]);
  }
  for (std::size_t i = tailStart; i < kByteCount; ++i) {
    out.push_back(kHexDigits[(bytes_[i] >> 4U) & 0x0FU]);
    out.push_back(kHexDigits[bytes_[i] & 0x0FU]);
  }
  return out;
}

bool Guid::tryParse(const std::string& text, Guid* out) {
  if (out == nullptr) {
    return false;
  }
  Bytes parsed{};
  std::size_t byteIndex = 0U;
  std::size_t cursor = 0U;
  while (cursor < text.size()) {
    if (text[cursor] == '-') {
      ++cursor;
      continue;
    }
    if ((byteIndex >= kByteCount) || ((cursor + 1U) >= text.size())) {
      return false;
    }
    uint8_t high = 0U;
    uint8_t low = 0U;
    if (!hexValue(text[cursor], &high) || !hexValue(text[cursor + 1U], &low)) {
      return false;
    }
    parsed[byteIndex] = static_cast<uint8_t>((high << 4U) | low);
    ++byteIndex;
    cursor += 2U;
  }
  if (byteIndex != kByteCount) {
    return false;
  }
  *out = Guid(parsed);
  return true;
}

bool Guid::operator==(const Guid& other) const { return bytes_ == other.bytes_; }

bool Guid::operator!=(const Guid& other) const { return !(*this == other); }

bool Guid::operator<(const Guid& other) const { return bytes_ < other.bytes_; }

}  // namespace aegis::core
