#ifndef AEGIS_UMAA_TASKSTATETABLE_HPP_
#define AEGIS_UMAA_TASKSTATETABLE_HPP_

#include <string>

#include "UMAA/Common/MaritimeEnumeration/MaritimeEnumerationSets.hpp"

namespace aegis::umaa {

//! \brief TaskStateEnumType -> stable wire word. UMAA has no dedicated
//! objective-execution enum; execution state IS task state (17 values).
//! Unknown values become "UNKNOWN" -- a newer robot must never crash or
//! blank the console.
std::string taskStateWord(::UMAA::Common::MaritimeEnumeration::TaskStateEnumModule::TaskStateEnumType state);

}  // namespace aegis::umaa

#endif  // AEGIS_UMAA_TASKSTATETABLE_HPP_
