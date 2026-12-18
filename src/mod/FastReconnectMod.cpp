#include "mod/FastReconnectMod.h"

#include <filesystem>

#include "mod/ReconnectHooks.h"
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

    auto& manager = ReconnectManager::getInstance();
    manager.setConfig(mConfig);
    // 將 Manager 嘅 log 接去 NativeMod logger，等 logcat 睇到成條 pipeline。
    // （FastReconnectMod 係 static singleton，呢個 lambda 嘅 this 唔會懸空。）
    manager.setLogCallback([this](std::string const& message) {
        getSelf().getLogger().info("{}", message);
    });
    if (!mConfig.lastServerHost.empty()) {
        manager.setLastServer(ServerInfo{mConfig.lastServerHost, mConfig.lastServerPort, ""});
    }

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
        "Auto-reconnect: delay={}s maxAttempts={} reconnectOnKick={} "
        "target={}:{} (v2: update hook + disconnect detection, connect TODO)",
        mConfig.delaySeconds,
        mConfig.maxAttempts,
        mConfig.reconnectOnKick,
        mConfig.lastServerHost.empty() ? std::string("<not configured>") : mConfig.lastServerHost,
        mConfig.lastServerPort
    );

    // disable() 嗰陣 reset() 會清咗 mLastServer，enable() 要由 Config 還原返，
    // 否則 disable / enable 循環一次就會唔見咗目標伺服器。
    if (!mConfig.lastServerHost.empty()) {
        ReconnectManager::getInstance().setLastServer(
            ServerInfo{mConfig.lastServerHost, mConfig.lastServerPort, ""}
        );
    }

    // 裝 ClientInstance::update Hook。裝唔到（搵唔到 signature、對唔齊、
    // pl::memory::hook 失敗）都唔會令 enable() 失敗：個 Mod 照樣載入，
    // 只係冇咗 tick / 斷線偵測，log 會講明原因。
    // 呢個係刻意嘅安全降級，唔係 bug。
    if (!ReconnectHooks::getInstance().install()) {
        self.getLogger().warn("FastReconnect Android running without hooks");
    }

    return true;
}

bool FastReconnectMod::disable() {
    getSelf().getLogger().debug("Disabling FastReconnect Android...");
    // 先 unhook，之後先 reset Manager，避免 detour 喺拆緊嗰陣仲用緊舊狀態。
    ReconnectHooks::getInstance().uninstall();
    ReconnectManager::getInstance().reset();
    return true;
}

bool FastReconnectMod::unload() {
    getSelf().getLogger().debug("Unloading FastReconnect Android...");
    mConfigFile.reset();
    return true;
}

} // namespace fastreconnect
