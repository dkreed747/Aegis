#include "aegis/core/Guid.hpp"

#include <gtest/gtest.h>

TEST(GuidTest, DefaultConstructedIsNil) {
  // GIVEN: a default-constructed identifier
  aegis::core::Guid guid;

  // WHEN: it is inspected
  const bool nil = guid.isNil();

  // THEN: it is all zero and formats as the nil identifier
  EXPECT_TRUE(nil);
  EXPECT_EQ(guid.toString(), "00000000-0000-0000-0000-000000000000");
}

TEST(GuidTest, FormatsCanonicalDashedLowercaseHex) {
  // GIVEN: a known 16-byte identifier
  const aegis::core::Guid::Bytes bytes = {0x7fU, 0x3aU, 0x1cU, 0x02U, 0x9bU, 0x4eU, 0x4dU, 0x21U,
                                          0xa0U, 0xf5U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0xaaU};
  const aegis::core::Guid guid(bytes);

  // WHEN: it is formatted
  const std::string text = guid.toString();

  // THEN: dashes fall after bytes 4, 6, 8 and 10 and hex is lowercase
  EXPECT_EQ(text, "7f3a1c02-9b4e-4d21-a0f5-1122334455aa");
  EXPECT_EQ(guid.toShortString(), "7f3a55aa");
}

TEST(GuidTest, ShortStringKeepsTailEntropyForStructuredIdentifiers) {
  // GIVEN: an identifier whose entropy is entirely in the trailing bytes, as
  // autopilot's platform_id 00000000-0000-0000-0000-00000000c0fe is
  const aegis::core::Guid::Bytes bytes = {0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U,
                                          0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0x00U, 0xc0U, 0xfeU};
  const aegis::core::Guid guid(bytes);

  // WHEN: the short label is formed
  const std::string shortText = guid.toShortString();

  // THEN: it is distinguishable from the nil GUID rather than all zeros
  EXPECT_EQ(shortText, "0000c0fe");
  EXPECT_NE(shortText, aegis::core::Guid().toShortString());
}

TEST(GuidTest, PreservesHighBitBytesWithoutInterpretingRfc4122Bits) {
  // GIVEN: an identifier whose variant and version nibbles are not RFC-4122
  const aegis::core::Guid::Bytes bytes = {0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU,
                                          0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU, 0xffU};
  const aegis::core::Guid guid(bytes);

  // WHEN: it is formatted
  const std::string text = guid.toString();

  // THEN: every byte survives verbatim
  EXPECT_EQ(text, "ffffffff-ffff-ffff-ffff-ffffffffffff");
  EXPECT_FALSE(guid.isNil());
}

TEST(GuidTest, RoundTripsThroughCanonicalText) {
  // GIVEN: a canonical dashed identifier string
  const std::string text = "7f3a1c02-9b4e-4d21-a0f5-1122334455aa";

  // WHEN: it is parsed and reformatted
  aegis::core::Guid parsed;
  const bool ok = aegis::core::Guid::tryParse(text, &parsed);

  // THEN: the round trip is lossless
  ASSERT_TRUE(ok);
  EXPECT_EQ(parsed.toString(), text);
}

TEST(GuidTest, ParsesBareHexWithoutDashes) {
  // GIVEN: the same identifier with no dashes
  const std::string bare = "7f3a1c029b4e4d21a0f51122334455aa";

  // WHEN: it is parsed
  aegis::core::Guid parsed;
  const bool ok = aegis::core::Guid::tryParse(bare, &parsed);

  // THEN: it yields the canonical dashed form
  ASSERT_TRUE(ok);
  EXPECT_EQ(parsed.toString(), "7f3a1c02-9b4e-4d21-a0f5-1122334455aa");
}

TEST(GuidTest, ParsesUppercaseHex) {
  // GIVEN: an uppercase identifier string
  const std::string upper = "7F3A1C02-9B4E-4D21-A0F5-1122334455AA";

  // WHEN: it is parsed
  aegis::core::Guid parsed;
  const bool ok = aegis::core::Guid::tryParse(upper, &parsed);

  // THEN: it normalizes to lowercase
  ASSERT_TRUE(ok);
  EXPECT_EQ(parsed.toString(), "7f3a1c02-9b4e-4d21-a0f5-1122334455aa");
}

TEST(GuidTest, RejectsMalformedText) {
  // GIVEN: strings that are too short, too long, or not hex
  const std::string tooShort = "7f3a1c02";
  const std::string tooLong = "7f3a1c029b4e4d21a0f51122334455aabb";
  const std::string notHex = "7f3a1c02-9b4e-4d21-a0f5-11223344zzzz";

  // WHEN: each is parsed
  aegis::core::Guid parsed;

  // THEN: all are rejected and the output is untouched
  EXPECT_FALSE(aegis::core::Guid::tryParse(tooShort, &parsed));
  EXPECT_FALSE(aegis::core::Guid::tryParse(tooLong, &parsed));
  EXPECT_FALSE(aegis::core::Guid::tryParse(notHex, &parsed));
  EXPECT_TRUE(parsed.isNil());
}

TEST(GuidTest, RejectsNullOutputPointer) {
  // GIVEN: a well-formed identifier string
  const std::string text = "7f3a1c02-9b4e-4d21-a0f5-1122334455aa";

  // WHEN: it is parsed into a null destination
  const bool ok = aegis::core::Guid::tryParse(text, nullptr);

  // THEN: the call fails rather than dereferencing
  EXPECT_FALSE(ok);
}

TEST(GuidTest, OrdersByByteSequence) {
  // GIVEN: two identifiers differing in the first byte
  aegis::core::Guid::Bytes lowBytes{};
  aegis::core::Guid::Bytes highBytes{};
  lowBytes[0] = 0x01U;
  highBytes[0] = 0x02U;
  const aegis::core::Guid low(lowBytes);
  const aegis::core::Guid high(highBytes);

  // WHEN: they are compared
  // THEN: ordering follows the byte sequence and equality is by value
  EXPECT_TRUE(low < high);
  EXPECT_FALSE(high < low);
  EXPECT_NE(low, high);
  EXPECT_EQ(low, aegis::core::Guid(lowBytes));
}
