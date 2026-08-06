#ifndef AEGIS_CORE_GUID_HPP_
#define AEGIS_CORE_GUID_HPP_

#include <array>
#include <cstdint>
#include <string>

namespace aegis::core {

//! \brief A UMAA 128-bit identifier as a comparable, hashable value type.
//!
//! Deliberately not arlcore::NumericGuid: that type has an implicit conversion
//! to std::array<uint8_t, 16>, which is a footgun in overload resolution, and
//! its stream operator emits decimal-with-dashes rather than canonical hex.
class Guid {
 public:
  static constexpr std::size_t kByteCount = 16U;
  using Bytes = std::array<uint8_t, kByteCount>;

  Guid() = default;
  explicit Guid(const Bytes& bytes);

  const Bytes& bytes() const;
  bool isNil() const;

  //! \brief Canonical dashed lowercase hex, e.g.
  //! "7f3a1c02-9b4e-4d21-a0f5-1122334455aa".
  //!
  //! Byte order is preserved as received. UMAA identifiers are not required to
  //! be RFC-4122, so the variant and version bits are never interpreted.
  std::string toString() const;

  //! \brief Short form for display fallbacks, e.g. "7f3a1c02".
  std::string toShortString() const;

  //! \brief Parses canonical dashed or bare 32-character hex. Returns false on
  //! any malformed input, leaving \p out untouched.
  static bool tryParse(const std::string& text, Guid* out);

  bool operator==(const Guid& other) const;
  bool operator!=(const Guid& other) const;
  bool operator<(const Guid& other) const;

 private:
  Bytes bytes_{};
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_GUID_HPP_
