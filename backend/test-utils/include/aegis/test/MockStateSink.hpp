#ifndef AEGIS_TEST_MOCKSTATESINK_HPP_
#define AEGIS_TEST_MOCKSTATESINK_HPP_

#include <gmock/gmock.h>

#include "aegis/state/IStateSink.hpp"

namespace aegis::test {

//! \brief The seam every decoder is tested against.
//!
//! Decoders take (UmaaType, SampleMeta, IStateSink*), so a decoder test builds
//! a UMAA sample by hand and asserts on this -- no participant, no discovery,
//! no network, no sleeps.
class MockStateSink : public ::aegis::state::IStateSink {
 public:
  MOCK_METHOD(void, applyPose,
              (const ::aegis::state::VehicleId& vehicle,
               const ::aegis::state::PoseSample& pose),
              (override));
};

}  // namespace aegis::test

#endif  // AEGIS_TEST_MOCKSTATESINK_HPP_
