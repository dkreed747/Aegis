#include "aegis/core/JsonWriter.hpp"

#include <cmath>
#include <cstdio>

static const uint8_t kMaxDecimals = 17U;
static const std::size_t kNumberBufferSize = 64U;

static void appendTrimmed(const char* text, std::size_t length,
                          std::string* out) {
  std::size_t end = length;
  bool hasPoint = false;
  for (std::size_t i = 0U; i < length; ++i) {
    if (text[i] == '.') {
      hasPoint = true;
      break;
    }
  }
  if (hasPoint) {
    while ((end > 0U) && (text[end - 1U] == '0')) {
      --end;
    }
    if ((end > 0U) && (text[end - 1U] == '.')) {
      --end;
    }
  }
  out->append(text, end);
}

namespace aegis::core {

JsonWriter::JsonWriter(std::string* out) : out_(out) {}

void JsonWriter::separate() {
  if (needComma_) {
    out_->push_back(',');
  }
  needComma_ = true;
}

void JsonWriter::beginObject() {
  separate();
  out_->push_back('{');
  needComma_ = false;
}

void JsonWriter::endObject() {
  out_->push_back('}');
  needComma_ = true;
}

void JsonWriter::beginArray() {
  separate();
  out_->push_back('[');
  needComma_ = false;
}

void JsonWriter::endArray() {
  out_->push_back(']');
  needComma_ = true;
}

void JsonWriter::key(const char* name) {
  separate();
  out_->push_back('"');
  out_->append(name);
  out_->append("\":");
  needComma_ = false;
}

void JsonWriter::writeNull() {
  separate();
  out_->append("null");
}

void JsonWriter::writeBool(bool value) {
  separate();
  out_->append(value ? "true" : "false");
}

void JsonWriter::writeInt(int64_t value) {
  separate();
  char buffer[kNumberBufferSize];
  const int written =
      std::snprintf(buffer, sizeof(buffer), "%lld",
                    static_cast<long long>(value));  // NOLINT(runtime/int)
  if (written > 0) {
    out_->append(buffer, static_cast<std::size_t>(written));
  }
}

void JsonWriter::writeUInt(uint64_t value) {
  separate();
  char buffer[kNumberBufferSize];
  const int written = std::snprintf(
      buffer, sizeof(buffer), "%llu",
      static_cast<unsigned long long>(value));  // NOLINT(runtime/int)
  if (written > 0) {
    out_->append(buffer, static_cast<std::size_t>(written));
  }
}

void JsonWriter::writeNumber(flt64_t value, uint8_t decimals) {
  separate();
  if (!std::isfinite(value)) {
    // JSON has no NaN or Infinity. Coerce and count so the caller can surface
    // it rather than silently shipping a malformed document.
    ++nonFiniteCount_;
    out_->append("null");
    return;
  }
  const uint8_t places = (decimals > kMaxDecimals) ? kMaxDecimals : decimals;
  char buffer[kNumberBufferSize];
  const int written = std::snprintf(buffer, sizeof(buffer), "%.*f",
                                    static_cast<int>(places), value);
  if (written <= 0) {
    out_->append("null");
    return;
  }
  appendTrimmed(buffer, static_cast<std::size_t>(written), out_);
}

void JsonWriter::writeString(const std::string& value) {
  separate();
  out_->push_back('"');
  for (std::size_t i = 0U; i < value.size(); ++i) {
    const char c = value[i];
    switch (c) {
      case '"':
        out_->append("\\\"");
        break;
      case '\\':
        out_->append("\\\\");
        break;
      case '\n':
        out_->append("\\n");
        break;
      case '\r':
        out_->append("\\r");
        break;
      case '\t':
        out_->append("\\t");
        break;
      case '\b':
        out_->append("\\b");
        break;
      case '\f':
        out_->append("\\f");
        break;
      default:
        if (static_cast<unsigned char>(c) < 0x20U) {
          char escape[8];
          const int written = std::snprintf(
              escape, sizeof(escape), "\\u%04x",
              static_cast<unsigned int>(static_cast<unsigned char>(c)));
          if (written > 0) {
            out_->append(escape, static_cast<std::size_t>(written));
          }
        } else {
          // UTF-8 continuation bytes pass through untouched.
          out_->push_back(c);
        }
        break;
    }
  }
  out_->push_back('"');
}

void JsonWriter::writeRawJson(const std::string& json) {
  separate();
  out_->append(json);
}

uint32_t JsonWriter::nonFiniteCount() const { return nonFiniteCount_; }

}  // namespace aegis::core
