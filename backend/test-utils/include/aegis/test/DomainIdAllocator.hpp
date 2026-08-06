#ifndef AEGIS_TEST_DOMAINIDALLOCATOR_HPP_
#define AEGIS_TEST_DOMAINIDALLOCATOR_HPP_

#include <gtest/gtest.h>
#include <unistd.h>

#include <cstdint>
#include <random>
#include <string>

namespace aegis::test {

//! \brief Picks a DDS domain unlikely to collide with a concurrent run.
//!
//! umaa-cpp's DDS tests use `rand() % 100` with no srand, so every run picks
//! the SAME domain -- which means two CI jobs on one host collide, and when
//! they do it is not reproducible. Seeding from random_device mixed with the
//! pid fixes both halves of that.
inline int32_t allocateDomainId() {
  std::random_device device;
  const uint32_t mixed =
      device() ^ static_cast<uint32_t>(::getpid() * 2654435761U);
  return static_cast<int32_t>(1U + (mixed % 220U));
}

//! \brief A topic name unique to the running test.
//!
//! This is the real isolation guarantee, and it is stronger than domain
//! separation: even if two processes land on the same domain, they cannot see
//! each other's samples. Domain randomisation is then just belt and braces.
inline std::string uniqueTopicName(const std::string& base) {
  const ::testing::TestInfo* info =
      ::testing::UnitTest::GetInstance()->current_test_info();
  std::string suffix;
  if (info != nullptr) {
    suffix = std::string(info->test_suite_name()) + "_" + info->name();
  }
  return base + "_" + suffix + "_" + std::to_string(::getpid());
}

}  // namespace aegis::test

#endif  // AEGIS_TEST_DOMAINIDALLOCATOR_HPP_
