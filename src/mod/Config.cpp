#include "mod/Config.h"

#include <pl/Config.hpp>

namespace fastreconnect {

nlohmann::json makeDefaultConfigJson() { return pl::config::defaultJson(ModConfig{}); }

nlohmann::json makeConfigSchemaJson() { return pl::config::schema(ModConfig{}); }

} // namespace fastreconnect
