#include "mod/Config.h"

#include <pl/Config.hpp>

namespace fastreconnect {

nlohmann::json makeDefaultConfigJson() {
    ModConfig defaults;
    return pl::config::toJson(defaults);
}

nlohmann::json makeConfigSchemaJson() {
    return pl::config::makeSchemaJson<ModConfig>();
}

} // namespace fastreconnect
