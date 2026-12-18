#pragma once

#include <optional>

#include <pl/Config.hpp>
#include <pl/Mod.hpp>

#include "mod/Config.h"

namespace fastreconnect {

class FastReconnectMod {
public:
    static FastReconnectMod& instance();

    FastReconnectMod();

    bool load();
    bool enable();
    bool disable();
    bool unload();

    [[nodiscard]] ll::mod::NativeMod& getSelf() const { return mSelf; }
    [[nodiscard]] ModConfig const& getConfig() const { return mConfig; }

private:
    ll::mod::NativeMod& mSelf;
    std::optional<pl::config::ConfigFile<ModConfig>> mConfigFile;
    ModConfig mConfig;
};

} // namespace fastreconnect
