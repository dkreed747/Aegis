#ifndef AEGIS_UMAA_UMAATYPECATALOG_HPP_
#define AEGIS_UMAA_UMAATYPECATALOG_HPP_

#include <memory>
#include <string>

#include "aegis/config/AegisConfig.hpp"
#include "aegis/core/IMonotonicClock.hpp"
#include "aegis/core/SampleDispatcher.hpp"
#include "aegis/dds/DdsParticipant.hpp"
#include "aegis/health/HealthRegistry.hpp"
#include "aegis/state/IStateSink.hpp"
#include "aegis/umaa/ITopicRuntime.hpp"

namespace aegis::umaa {

class SpecializationRegistry;
class MissionComposer;
class ObjectiveTracker;
class ObjectivePool;

//! \brief Everything a topic runtime needs to come to life. Raw pointers are
//! non-owning; the daemon guarantees they outlive every runtime. The mission
//! pointers stay null in contexts (tests, tools) that only exercise the
//! simple source-keyed topics.
struct ReaderContext {
  dds::DdsParticipant* participant = nullptr;
  core::SampleDispatcher* dispatcher = nullptr;
  std::shared_ptr<core::IMonotonicClock> clock;
  std::shared_ptr<state::IStateSink> sink;
  health::HealthRegistry* healthRegistry = nullptr;
  SpecializationRegistry* specializationRegistry = nullptr;
  MissionComposer* missionComposer = nullptr;
  ObjectiveTracker* objectiveTracker = nullptr;
  ObjectivePool* objectivePool = nullptr;
};

//! \brief The compile-time table mapping UMAA type-name strings to typed
//! readers -- the one place a brand-new UMAA type needs a line (plus its
//! decoder file), exactly as config/aegis.yml promises.

bool isSupportedTopicType(const std::string& typeName);

//! \brief "UMAA::SA::SpeedStatus::SpeedReportType" -> "SpeedReportType".
std::string shortTypeName(const std::string& typeName);

//! \brief Nullptr when the type is not in the compiled catalog; the caller
//! then registers an UNSUPPORTED_TYPE health row so the topic is visibly
//! not-decoded rather than silently absent.
std::unique_ptr<ITopicRuntime> createTopicRuntime(const config::TopicSpec& spec, const ReaderContext& context);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_UMAATYPECATALOG_HPP_
