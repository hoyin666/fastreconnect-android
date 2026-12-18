#include "mod/FastReconnectMod.h"

#include <filesystem>

#include "mod/ReconnectManager.h"

namespace fastreconnect {

FastReconnectMod& FastReconnectMod::instance() {
    static FastReconnectMod instance;
    return instance;
}

FastReconnectMod::FastReconnectMod() : mSelf(*ll::mod::NativeMod::current()) {}

bool FastReconnectMod::load() {
    auto& self = getSelf();
    self.getLogger().debug("Loading FastReconnect Android...");

    std::error_code ec;
    std::filesystem::create_directories(self.getDataDir(), ec);
    if (ec) {
        self.getLogger().error("Failed to create data directory {}: {}", self.getDataDir().string(), ec.message());
        return false;
    }
    std::filesystem::create_directories(self.getConfigDir(), ec);
    if (ec) {
        self.getLogger().error("Failed to create config directory {}: {}", self.getConfigDir().string(), ec.message());
        return false;
    }

    mConfigFile.emplace();
    if (!mConfigFile->load()) {
        self.getLogger().warn("Failed to load typed config");
        return false;
    }
    mConfig = mConfigFile->value();
    ReconnectManager::getInstance().setConfig(mConfig);

    self.getLogger().info("Loaded {} from {}", self.getName(), self.getModDir().string());
    return true;
}

bool FastReconnectMod::enable() {
    auto& self = getSelf();
    self.getLogger().debug("Enabling FastReconnect Android...");

    if (!mConfig.enabled) {
        self.getLogger().info("FastReconnect Android is disabled by config");
        return true;
    }

    self.getLogger().info("Config message: {}", mConfig.message);
    self.getLogger().info(
        "Auto-reconnect: delay={}s maxAttempts={} reconnectOnKick={} (v1 skeleton, hook TODO)",
        mConfig.delaySeconds,
        mConfig.maxAttempts,
        mConfig.reconnectOnKick
    );

    // TODO(HOOK) v2:
    // 喺呢度安裝 Hook，例如 ClientInstanceUpdate，
    // 每次 Update 叫 ReconnectManager::getInstance().onTick()，
    // 同埋喺斷線嗰陣叫 onDisconnect().
    // 未有 1.26.70 Signature 之前，唔好喺度加 Hook。

    return true;
}

bool FastReconnectMod::disable() {
    getSelf().getLogger().debug("Disabling FastReconnect Android...");
    ReconnectManager::getInstance().reset();
    return true;
}

bool FastReconnectMod::unload() {
    getSelf().getLogger().debug("Unloading FastReconnect Android...");
    mConfigFile.reset();
    return true;
}

} // namespace fastreconnect
