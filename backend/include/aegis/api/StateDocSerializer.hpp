#ifndef AEGIS_API_STATEDOCSERIALIZER_HPP_
#define AEGIS_API_STATEDOCSERIALIZER_HPP_

#include <string>

#include "aegis/core/JsonWriter.hpp"
#include "aegis/state/MonitorSnapshot.hpp"

namespace aegis::api {

//! \brief Writes the low-rate state keys (objective, objectives, features,
//! payloads) into an open object. Shared by the SSE `state` event and the
//! snapshot document so the two can never disagree.
void writeStateContent(core::JsonWriter* writer, const state::MonitorSnapshot& snapshot,
                       const state::VehicleView& view);

//! \brief One SSE `state` payload -- emitted when the vehicle's stateSeq
//! moves, carrying the full low-rate document (no delta encoding on purpose:
//! the content is a handful of zones, one route and a couple of payloads).
std::string serializeStateDoc(const state::MonitorSnapshot& snapshot, const state::VehicleId& vehicle);

}  // namespace aegis::api

#endif  // AEGIS_API_STATEDOCSERIALIZER_HPP_
