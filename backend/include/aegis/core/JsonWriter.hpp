#ifndef AEGIS_CORE_JSONWRITER_HPP_
#define AEGIS_CORE_JSONWRITER_HPP_

#include <cstdint>
#include <string>

#include "aegis/core/Types.hpp"

namespace aegis::core {

//! \brief Append-only JSON serializer with per-field decimal precision.
//!
//! Aegis serialises far more JSON than it parses, and the two directions use
//! different tools. This is the outbound half. Per-field precision matters:
//! latitude needs 7 decimals and roll needs 2, in the same object, and a
//! shortest-round-trip formatter roughly doubles the size of a 24 Hz tick
//! frame. No DOM library exposes that control.
//!
//! The API is closed on purpose. A caller cannot emit an unescaped string
//! except through writeRawJson, which exists only for splicing a
//! previously-serialized sub-document.
class JsonWriter {
 public:
  explicit JsonWriter(std::string* out);

  void beginObject();
  void endObject();
  void beginArray();
  void endArray();

  void key(const char* name);

  void writeNull();
  void writeBool(bool value);
  void writeInt(int64_t value);
  void writeUInt(uint64_t value);

  //! \brief Fixed-point with \p decimals places, trailing zeros trimmed.
  //! Non-finite input is emitted as null and counted.
  void writeNumber(flt64_t value, uint8_t decimals);

  void writeString(const std::string& value);

  //! \brief Splices an already-serialized fragment verbatim. The caller owns
  //! its validity; used to avoid re-serializing sections that rarely change.
  void writeRawJson(const std::string& json);

  //! \brief Count of non-finite values coerced to null. A nonzero value means
  //! a sensor is producing garbage, so this is surfaced as a health metric.
  uint32_t nonFiniteCount() const;

 private:
  void separate();

  std::string* out_;
  bool needComma_ = false;
  uint32_t nonFiniteCount_ = 0U;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_JSONWRITER_HPP_
