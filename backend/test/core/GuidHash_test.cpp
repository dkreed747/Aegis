#include "aegis/core/GuidHash.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <set>
#include <unordered_map>

static aegis::core::Guid guidFromByte(std::size_t index, uint8_t value) {
  aegis::core::Guid::Bytes bytes{};
  bytes[index] = value;
  return aegis::core::Guid(bytes);
}

TEST(GuidHashTest, EqualGuidsHashEqual) {
  // GIVEN: two identifiers built from the same bytes
  const aegis::core::Guid first = guidFromByte(3U, 0x42U);
  const aegis::core::Guid second = guidFromByte(3U, 0x42U);

  // WHEN: both are hashed
  // THEN: the hashes agree, as std::hash requires
  EXPECT_EQ(aegis::core::hashGuid(first), aegis::core::hashGuid(second));
}

TEST(GuidHashTest, DistinguishesEveryBytePosition) {
  // GIVEN: 16 identifiers differing only in which byte carries the value
  //
  // This is the regression guard for the umaa-cpp defect Aegis routes around:
  // hashNumericGuid shifts by `(8 * i) % sizeof(size_t)`, which is 0 for every
  // byte, so all 16 of these would collide there.
  std::set<std::size_t> hashes;

  // WHEN: each is hashed
  for (std::size_t i = 0U; i < aegis::core::Guid::kByteCount; ++i) {
    hashes.insert(aegis::core::hashGuid(guidFromByte(i, 0xABU)));
  }

  // THEN: every byte position produces a distinct hash
  EXPECT_EQ(hashes.size(), aegis::core::Guid::kByteCount);
}

TEST(GuidHashTest, SpreadsAcrossFarMoreThan256Buckets) {
  // GIVEN: 1024 identifiers varying across two byte positions
  std::set<std::size_t> hashes;

  // WHEN: each is hashed
  for (uint32_t high = 0U; high < 4U; ++high) {
    for (uint32_t low = 0U; low < 256U; ++low) {
      aegis::core::Guid::Bytes bytes{};
      bytes[0] = static_cast<uint8_t>(high);
      bytes[15] = static_cast<uint8_t>(low);
      hashes.insert(aegis::core::hashGuid(aegis::core::Guid(bytes)));
    }
  }

  // THEN: collisions are negligible, not capped at one byte of entropy
  EXPECT_GT(hashes.size(), 1000U);
}

TEST(GuidHashTest, WorksAsAnUnorderedMapKey) {
  // GIVEN: an unordered_map keyed by identifier
  std::unordered_map<aegis::core::Guid, int32_t> byGuid;
  const aegis::core::Guid key = guidFromByte(7U, 0x99U);

  // WHEN: a value is inserted and looked up
  byGuid[key] = 7;

  // THEN: the std::hash specialization resolves and the lookup succeeds
  ASSERT_EQ(byGuid.count(key), 1U);
  EXPECT_EQ(byGuid.at(key), 7);
}
