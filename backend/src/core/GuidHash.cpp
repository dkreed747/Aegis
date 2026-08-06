#include "aegis/core/GuidHash.hpp"

static const uint64_t kFnvOffsetBasis = 14695981039346656037ULL;
static const uint64_t kFnvPrime = 1099511628211ULL;

namespace aegis::core {

std::size_t hashGuid(const Guid& guid) {
  uint64_t hash = kFnvOffsetBasis;
  const Guid::Bytes& bytes = guid.bytes();
  for (std::size_t i = 0U; i < Guid::kByteCount; ++i) {
    hash ^= static_cast<uint64_t>(bytes[i]);
    hash *= kFnvPrime;
  }
  return static_cast<std::size_t>(hash);
}

}  // namespace aegis::core
