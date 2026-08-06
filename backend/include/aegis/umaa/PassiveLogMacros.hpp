#ifndef AEGIS_UMAA_PASSIVELOGMACROS_HPP_
#define AEGIS_UMAA_PASSIVELOGMACROS_HPP_

// Forced into every aegis-ingest translation unit via -include, BEFORE any
// umaa-cpp header. umaa-cpp's Logger.h guards each macro with #ifndef, so
// these definitions win.
//
// Why this exists: the upstream UMAA_LOG_INFO/WARN/ERROR do not just log --
// they publish a LogReportType onto the DDS bus and lazily create a SECOND
// DomainParticipant (with a 10 ms usleep) to do it. LargeSet.h and
// LargeList.h call WARN on ROUTINE paths: a partially received set, a
// waypoint that has not arrived yet, out-of-order metadata. A view-only
// monitor must never write to the bus it observes, so all five macros are
// demoted to plain log4cxx TRACE -- silent by default, still enableable for
// debugging. PassiveLogGuard_dds_test proves no LogReport writer appears.

#define UMAA_LOG_TRACE(logger, message) \
  {                                     \
    LOG4CXX_TRACE(logger, message);     \
  }
#define UMAA_LOG_DEBUG(logger, message) \
  {                                     \
    LOG4CXX_TRACE(logger, message);     \
  }
#define UMAA_LOG_INFO(logger, message) \
  {                                    \
    LOG4CXX_TRACE(logger, message);    \
  }
#define UMAA_LOG_WARN(logger, message) \
  {                                    \
    LOG4CXX_TRACE(logger, message);    \
  }
#define UMAA_LOG_ERROR(logger, message) \
  {                                     \
    LOG4CXX_TRACE(logger, message);     \
  }

#endif  // AEGIS_UMAA_PASSIVELOGMACROS_HPP_
