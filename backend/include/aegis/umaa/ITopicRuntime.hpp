#ifndef AEGIS_UMAA_ITOPICRUNTIME_HPP_
#define AEGIS_UMAA_ITOPICRUNTIME_HPP_

namespace aegis::umaa {

//! \brief The type-erased handle to one configured topic's machinery: its
//! reader(s), health recorder and decoder wiring. Created by the
//! UmaaTypeCatalog from a config::TopicSpec; owned by the daemon.
class ITopicRuntime {
 public:
  virtual ~ITopicRuntime() = default;

  virtual void start() = 0;
  virtual void stop() = 0;
};

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_ITOPICRUNTIME_HPP_
