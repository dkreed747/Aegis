#ifndef AEGIS_CORE_IDRAINABLE_HPP_
#define AEGIS_CORE_IDRAINABLE_HPP_

#include <cstddef>

namespace aegis::core {

//! \brief Something the dispatch thread can pull buffered samples out of.
//!
//! This is where type erasure happens -- after the templated part, not before.
//! ListeningReader<T>::drain() pops envelopes of the concrete T and calls its
//! decoder directly, so there is no std::any, no void*, and no per-sample
//! virtual dispatch on the payload.
class IDrainable {
 public:
  virtual ~IDrainable() = default;

  //! \brief Called only on the dispatch thread. Returns samples processed.
  virtual std::size_t drain() = 0;
};

}  // namespace aegis::core

#endif  // AEGIS_CORE_IDRAINABLE_HPP_
