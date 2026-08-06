#ifndef AEGIS_UMAA_SPECIALIZATIONREGISTRY_HPP_
#define AEGIS_UMAA_SPECIALIZATIONREGISTRY_HPP_

#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "aegis/umaa/ISpecializationHandler.hpp"

namespace aegis::umaa {

//! \brief The spine of the design: specializations are discovered at RUNTIME
//! from the specializationTopic string on ObjectiveType/ConditionalType, so
//! the set of monitored specializations is a property of the bus, not a
//! compile-time table.
//!
//! Threading: requestSubscription() is called from drain handlers on the
//! dispatch thread, while the dispatcher HOLDS its drainables lock -- so it
//! only appends to a thread-confined pending list. processPending() runs from
//! the tick handler (same thread, lock released) and does the actual reader
//! creation. Creating a reader inside a drain would deadlock; this split is
//! the documented way around it.
class SpecializationRegistry {
 public:
  SpecializationRegistry(SpecializationContext context, bool autoSubscribe);

  //! \brief Startup only, before the dispatcher runs.
  void registerHandler(std::unique_ptr<ISpecializationHandler> handler);

  //! \brief Dispatch thread, drain-safe. Unknown topics are recorded and
  //! surfaced through /api/v1/config as seen-but-undecoded.
  void requestSubscription(const std::string& topic);

  //! \brief Dispatch thread, tick time. Activates pending handlers.
  void processPending();

  void stopAll();

  std::vector<std::string> registeredTopics() const;
  //! \brief Any thread (mutex-guarded): every topic ever requested.
  std::vector<std::string> seenTopics() const;
  bool isActivated(const std::string& topic) const;

 private:
  SpecializationContext context_;
  bool autoSubscribe_;
  std::map<std::string, std::unique_ptr<ISpecializationHandler>> handlers_;
  std::set<std::string> requested_;
  std::set<std::string> activated_;
  std::vector<std::string> pending_;

  mutable std::mutex seenMutex_;
  std::set<std::string> seen_;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_SPECIALIZATIONREGISTRY_HPP_
