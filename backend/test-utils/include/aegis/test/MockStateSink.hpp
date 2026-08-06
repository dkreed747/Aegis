#ifndef AEGIS_TEST_MOCKSTATESINK_HPP_
#define AEGIS_TEST_MOCKSTATESINK_HPP_

#include <gmock/gmock.h>

#include <vector>

#include "aegis/state/IStateSink.hpp"

namespace aegis::test {

//! \brief The seam every decoder is tested against.
//!
//! Decoders take (UmaaType, SampleMeta, IStateSink*), so a decoder test builds
//! a UMAA sample by hand and asserts on this -- no participant, no discovery,
//! no network, no sleeps.
class MockStateSink : public ::aegis::state::IStateSink {
 public:
  MOCK_METHOD(void, applyPose, (const ::aegis::state::VehicleId& vehicle, const ::aegis::state::PoseSample& pose),
              (override));
  MOCK_METHOD(void, applySpeed, (const ::aegis::state::VehicleId& vehicle, const ::aegis::state::SpeedSample& speed),
              (override));
  MOCK_METHOD(void, applyVelocity,
              (const ::aegis::state::VehicleId& vehicle, const ::aegis::state::VelocitySample& velocity), (override));
  MOCK_METHOD(void, applySasStatus,
              (const ::aegis::state::VehicleId& vehicle, const ::aegis::core::Guid& payloadId,
               const ::aegis::state::SasStatusSample& status),
              (override));
  MOCK_METHOD(void, applySasConfig,
              (const ::aegis::state::VehicleId& vehicle, const ::aegis::core::Guid& payloadId,
               const ::aegis::state::SasConfigSample& config),
              (override));
  MOCK_METHOD(void, applyFeatures,
              (const ::aegis::state::VehicleId& vehicle, std::vector<::aegis::state::RenderableFeature> features),
              (override));
  MOCK_METHOD(void, applyObjectives,
              (const ::aegis::state::VehicleId& vehicle, std::vector<::aegis::state::ObjectiveState> objectives),
              (override));
};

}  // namespace aegis::test

#endif  // AEGIS_TEST_MOCKSTATESINK_HPP_
