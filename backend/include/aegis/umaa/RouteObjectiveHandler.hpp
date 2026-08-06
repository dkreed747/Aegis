#ifndef AEGIS_UMAA_ROUTEOBJECTIVEHANDLER_HPP_
#define AEGIS_UMAA_ROUTEOBJECTIVEHANDLER_HPP_

#include <cstdint>
#include <map>
#include <memory>
#include <string>

#include "UMAA/MM/BaseType/RouteObjectiveType.hpp"
#include "aegis/core/SampleMeta.hpp"
#include "aegis/dds/ListeningReader.hpp"
#include "aegis/umaa/ISpecializationHandler.hpp"
#include "aegis/umaa/WaypointListAssembler.hpp"

namespace aegis::umaa {

//! \brief RouteObjectiveType + its waypoint linked list -> a route feature:
//! one polyline plus one labeled point per waypoint, in wire order.
//!
//! The second registered specialization -- and the shape of every future
//! one: this handler plus one registerHandler line is the entire backend
//! diff for a new specialization.
class RouteObjectiveHandler : public ISpecializationHandler {
 public:
  const std::string& specializationTopic() const override;
  void createReaders(const SpecializationContext& context) override;
  void stop() override;

  //! \brief DDS-free decode seams for unit tests.
  void onRoute(const ::UMAA::MM::BaseType::RouteObjectiveType& sample, const core::SampleMeta& meta,
               SpecializationIndex* index);
  void onWaypointElement(const ::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement& element,
                         const core::SampleMeta& meta, SpecializationIndex* index);

 private:
  struct PendingRoute {
    std::string referenceId;
    std::string routeDescription;
    ::UMAA::Common::LargeListMetadata metadata;
    int64_t referenceEpochNs = 0;
    uint64_t receptionMonotonicNs = 0U;
  };

  void tryComplete(const std::string& listId, SpecializationIndex* index);

  WaypointListAssembler assembler_;
  //! Routes whose report arrived; keyed by listID so a late element can
  //! complete them (element-after-report is as normal as the reverse).
  std::map<std::string, PendingRoute> routesByListId_;

  std::shared_ptr<health::TopicHealthRecorder> routeHealth_;
  std::shared_ptr<health::TopicHealthRecorder> elementHealth_;
  std::unique_ptr<dds::ListeningReader<::UMAA::MM::BaseType::RouteObjectiveType>> routeReader_;
  std::unique_ptr<dds::ListeningReader<::UMAA::MM::BaseType::RouteObjectiveTypeWaypointsListElement>> elementReader_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_ROUTEOBJECTIVEHANDLER_HPP_
