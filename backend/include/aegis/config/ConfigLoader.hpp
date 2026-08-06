#ifndef AEGIS_CONFIG_CONFIGLOADER_HPP_
#define AEGIS_CONFIG_CONFIGLOADER_HPP_

#include <optional>
#include <string>
#include <vector>

#include "aegis/config/AegisConfig.hpp"

namespace aegis::config {

//! \brief Outcome of a load. `config` is engaged only when `errors` is empty;
//! a monitor running on half a config would lie, so every problem is
//! collected and reported in one pass rather than failing on the first.
struct LoadResult {
  std::optional<AegisConfig> config;
  std::vector<std::string> errors;
  std::vector<std::string> warnings;  // unknown keys, empty topic list, ...
};

LoadResult loadConfigFile(const std::string& path);

//! \brief Parse from an in-memory string. The seam unit tests use.
LoadResult parseConfigText(const std::string& yamlText);

//! \brief Resolve which config file to use: explicit flag value, then the
//! AEGIS_CONFIG environment variable, then ./config/aegis.yml, then the
//! installed share path next to the executable. Empty when none exists.
std::string resolveConfigPath(const std::string& flagValue);

}  // namespace aegis::config

#endif  // AEGIS_CONFIG_CONFIGLOADER_HPP_
