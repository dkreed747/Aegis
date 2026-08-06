#ifndef AEGIS_CORE_GUIDHASH_HPP_
#define AEGIS_CORE_GUIDHASH_HPP_

#include <cstddef>
#include <cstdint>
#include <functional>

#include "aegis/core/Guid.hpp"

namespace aegis::core {

//! \brief FNV-1a over all 16 bytes.
//!
//! Aegis does not use arlcore::umaa::hashNumericGuid. That function computes
//! `hash ^= byte << (8 * i % sizeof(size_t))`, and `%` binds tighter than `<<`,
//! so the shift is `(8 * i) % 8` -- zero for every byte. Every identifier
//! collapses into 256 buckets, which turns unordered_set insertion quadratic.
std::size_t hashGuid(const Guid& guid);

}  // namespace aegis::core

namespace std {

template <>
struct hash<::aegis::core::Guid> {
  std::size_t operator()(const ::aegis::core::Guid& guid) const {
    return ::aegis::core::hashGuid(guid);
  }
};

}  // namespace std

#endif  // AEGIS_CORE_GUIDHASH_HPP_
