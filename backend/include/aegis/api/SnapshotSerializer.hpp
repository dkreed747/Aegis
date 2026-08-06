#ifndef AEGIS_API_SNAPSHOTSERIALIZER_HPP_
#define AEGIS_API_SNAPSHOTSERIALIZER_HPP_

#include <string>
#include <vector>

#include "aegis/state/MonitorSnapshot.hpp"

namespace aegis::api {

//! \brief One configured topic as /api/v1/config reports it. A plain struct
//! rather than config::TopicSpec so aegis-model needs no aegis-config
//! dependency (which would be circular).
struct ApiTopicInfo {
  std::string id;
  std::string topic;
  std::string type;
  core::flt64_t staleAfterS = 2.0;
  bool lateJoin = false;
  bool configured = true;
  bool supported = true;
};

//! \brief Wire-format version. Every document and every SSE data object
//! carries it, so a mismatched client fails on the first frame rather than
//! silently mis-rendering.
extern const int32_t kApiVersion;

//! \brief The full document for GET /api/v1/vehicles/{id}/snapshot.
std::string serializeSnapshot(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle);

//! \brief GET /api/v1/vehicles.
std::string serializeVehicleList(const state::MonitorSnapshot& snapshot);

//! \brief One SSE `tick` payload: pose as a positional array.
//!
//! Positional rather than keyed saves roughly 120 bytes per frame, which at
//! 24 Hz is about 23 kbit/s per connected developer. The index meaning is
//! declared once in the `hello` frame's poseOrder and again in /config.
std::string serializeTick(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle);

//! \brief One SSE `health` payload: the topic table.
std::string serializeHealth(const state::MonitorSnapshot& snapshot);

//! \brief The `hello` frame sent once per stream.
std::string serializeHello(const state::MonitorSnapshot& snapshot, const std::string& sessionId, int32_t tickHz,
                           int32_t heartbeatMs);

//! \brief GET /api/v1/config -- the extension points the UI is driven by.
//! `registered` = specialization topics this build can decode; `seen` = every
//! specializationTopic string that has appeared on the bus, decodable or not.
std::string serializeConfig(int32_t tickHz, int32_t heartbeatMs, int32_t maxSessions,
                            const std::vector<ApiTopicInfo>& topics, const std::vector<std::string>& registered,
                            const std::vector<std::string>& seen);

}  // namespace aegis::api

#endif  // AEGIS_API_SNAPSHOTSERIALIZER_HPP_
