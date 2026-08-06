#include "aegis/umaa/UmaaIdentity.hpp"

#include <gtest/gtest.h>

#include <array>

static ::UMAA::Common::IdentifierType makeSource(uint8_t idLead, uint8_t parentLead) {
  ::UMAA::Common::IdentifierType source;
  std::array<uint8_t, 16> id{};
  id[0] = idLead;
  source.id(id);
  std::array<uint8_t, 16> parent{};
  if (parentLead != 0U) {
    parent[0] = parentLead;
  }
  source.parentID(parent);
  return source;
}

TEST(UmaaIdentityTest, ParentIdIsTheVehicleWhenSet) {
  // GIVEN: a subsystem-published report naming its platform in parentID
  const ::UMAA::Common::IdentifierType source = makeSource(0x66U, 0x7fU);

  // WHEN: the vehicle is resolved
  const aegis::state::VehicleId vehicle = aegis::umaa::vehicleFromSource(source);

  // THEN: the platform owns the sample, not the subsystem that published it
  EXPECT_EQ(vehicle.id().bytes()[0], 0x7fU);
}

//! The regression guard for aegis-#3. A publisher that never stamps parentID --
//! poseidon/platform/autopilot is one -- previously attributed every MM/SEM
//! report to a phantom all-zero vehicle, which sorted first in the selector and
//! held the zones while the real vehicle held none.
TEST(UmaaIdentityTest, FallsBackToIdWhenParentIdIsUnset) {
  // GIVEN: a report whose parentID was left at the default nil GUID
  const ::UMAA::Common::IdentifierType source = makeSource(0x55U, 0x00U);

  // WHEN: the vehicle is resolved
  const aegis::state::VehicleId vehicle = aegis::umaa::vehicleFromSource(source);

  // THEN: it attributes to the publisher, never to the nil GUID
  EXPECT_EQ(vehicle.id().bytes()[0], 0x55U);
  EXPECT_FALSE(vehicle.id().isNil());
}

TEST(UmaaIdentityTest, SaAndServiceReportsUnifyOntoOneVehicle) {
  // GIVEN: an SA report from the platform and a service report from a subsystem
  // running on it, as aegis-vehicle-sim publishes them
  const ::UMAA::Common::IdentifierType saSource = makeSource(0x7fU, 0x00U);
  const ::UMAA::Common::IdentifierType serviceSource = makeSource(0x66U, 0x7fU);

  // WHEN: both are resolved
  const aegis::state::VehicleId fromSa = aegis::umaa::vehicleFromSource(saSource);
  const aegis::state::VehicleId fromService = aegis::umaa::vehicleFromSource(serviceSource);

  // THEN: they are the same vehicle, so pose and zones land together
  EXPECT_EQ(fromSa, fromService);
}
