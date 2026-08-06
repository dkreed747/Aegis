#include "aegis/core/JsonWriter.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>

TEST(JsonWriterTest, WritesFlatObject) {
  // GIVEN: a writer over an empty buffer
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: a flat object is written
  writer.beginObject();
  writer.key("v");
  writer.writeInt(1);
  writer.key("name");
  writer.writeString("UUV-01");
  writer.key("live");
  writer.writeBool(true);
  writer.endObject();

  // THEN: commas separate members and keys are quoted
  EXPECT_EQ(out, "{\"v\":1,\"name\":\"UUV-01\",\"live\":true}");
}

TEST(JsonWriterTest, WritesNestedObjectsAndArrays) {
  // GIVEN: a writer over an empty buffer
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: an array of objects is nested inside an object
  writer.beginObject();
  writer.key("topics");
  writer.beginArray();
  writer.beginObject();
  writer.key("id");
  writer.writeString("globalPose");
  writer.endObject();
  writer.beginObject();
  writer.key("id");
  writer.writeString("speed");
  writer.endObject();
  writer.endArray();
  writer.endObject();

  // THEN: nesting and separation are correct at every level
  EXPECT_EQ(out, "{\"topics\":[{\"id\":\"globalPose\"},{\"id\":\"speed\"}]}");
}

TEST(JsonWriterTest, AppliesPerFieldDecimalPrecision) {
  // GIVEN: a latitude needing 7 places and a roll needing 2
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: both are written in the same object
  writer.beginObject();
  writer.key("lat");
  writer.writeNumber(42.2185140123, 7U);
  writer.key("roll");
  writer.writeNumber(-0.0637, 2U);
  writer.endObject();

  // THEN: each field is truncated to its own precision
  EXPECT_EQ(out, "{\"lat\":42.218514,\"roll\":-0.06}");
}

TEST(JsonWriterTest, TrimsTrailingZerosButKeepsIntegralValues) {
  // GIVEN: values that would otherwise render with padding zeros
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: they are written at two decimals
  writer.beginArray();
  writer.writeNumber(7.5700, 2U);
  writer.writeNumber(10.0, 2U);
  writer.writeNumber(0.0, 2U);
  writer.endArray();

  // THEN: trailing zeros and a bare decimal point are trimmed
  EXPECT_EQ(out, "[7.57,10,0]");
}

TEST(JsonWriterTest, EmitsNullForNonFiniteAndCountsIt) {
  // GIVEN: a NaN and an infinity from a misbehaving sensor
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: they are written
  writer.beginArray();
  writer.writeNumber(std::numeric_limits<aegis::core::flt64_t>::quiet_NaN(),
                     2U);
  writer.writeNumber(std::numeric_limits<aegis::core::flt64_t>::infinity(), 2U);
  writer.writeNumber(1.25, 2U);
  writer.endArray();

  // THEN: the document stays valid JSON and the occurrences are counted
  EXPECT_EQ(out, "[null,null,1.25]");
  EXPECT_EQ(writer.nonFiniteCount(), 2U);
}

TEST(JsonWriterTest, EscapesQuotesBackslashesAndControlCharacters) {
  // GIVEN: a string containing characters that must be escaped
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: it is written
  writer.writeString(std::string("a\"b\\c\nd\te\x01"));

  // THEN: every one is escaped, control characters as \u00xx
  EXPECT_EQ(out, "\"a\\\"b\\\\c\\nd\\te\\u0001\"");
}

TEST(JsonWriterTest, PassesUtf8Through) {
  // GIVEN: a multi-byte UTF-8 string, as UMAA name fields may carry
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: it is written
  writer.writeString(std::string("UUV-01 \xc2\xb7 Ranger"));

  // THEN: the continuation bytes survive untouched
  EXPECT_EQ(out, "\"UUV-01 \xc2\xb7 Ranger\"");
}

TEST(JsonWriterTest, SplicesRawJsonFragment) {
  // GIVEN: a pre-serialized fragment, as the entity section is cached
  std::string out;
  aegis::core::JsonWriter writer(&out);
  const std::string cached = "[{\"id\":\"a1c9\"}]";

  // WHEN: it is spliced into an object
  writer.beginObject();
  writer.key("entities");
  writer.writeRawJson(cached);
  writer.key("seq");
  writer.writeUInt(992311U);
  writer.endObject();

  // THEN: the fragment appears verbatim and separation still works after it
  EXPECT_EQ(out, "{\"entities\":[{\"id\":\"a1c9\"}],\"seq\":992311}");
}

TEST(JsonWriterTest, WritesEmptyContainers) {
  // GIVEN: a writer over an empty buffer
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: empty containers are written
  writer.beginObject();
  writer.key("vehicles");
  writer.beginArray();
  writer.endArray();
  writer.key("meta");
  writer.beginObject();
  writer.endObject();
  writer.endObject();

  // THEN: no stray comma appears inside or after them
  EXPECT_EQ(out, "{\"vehicles\":[],\"meta\":{}}");
}

TEST(JsonWriterTest, WritesNullAndNegativeIntegers) {
  // GIVEN: an omitted-vs-cleared distinction expressed as an explicit null
  std::string out;
  aegis::core::JsonWriter writer(&out);

  // WHEN: null and a negative integer are written
  writer.beginObject();
  writer.key("depth");
  writer.writeNull();
  writer.key("skewNs");
  writer.writeInt(-1500000);
  writer.endObject();

  // THEN: both render correctly
  EXPECT_EQ(out, "{\"depth\":null,\"skewNs\":-1500000}");
}
