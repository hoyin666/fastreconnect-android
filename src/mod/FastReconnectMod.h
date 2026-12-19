#pragma once

#include <optional>

#include <pl/Config.hpp>
#include <pl/Mod.hpp>

#include "mod/Config.h"

#include "mod/Anchors.h"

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
    // v3：BeDD 解出嚟嘅連線地址。load() 嗰陣由 config 目錄嘅 anchors.json
    // 讀入；讀唔到 / 無效嗰陣 connect 就唔會行（行返 v2.1 模式）。
    Anchors mAnchors;
};

} // namespace fastreconnect
