#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "mod/Config.h"
#include "mod/ServerInfo.h"

namespace fastreconnect {

// 斷線原因。Android 攞唔到真正嘅 DisconnectFailReason
// （ClientNetworkHandler::onDisconnect、ClientInstance::
// flagDisconnectionAndNotify 喺 BedrockTools 全部搜尋唔到），
// 所以 Hook 嗰條路只可以傳 Unknown；Kicked / UserLeave 等分類留返俾
// 將來有真正 reason 來源嗰陣用，shouldReconnect() 嘅邏輯照跟 Windows 版。
enum class DisconnectReason {
    Unknown,         // 未知 / Timeout / 網絡錯 -> 可以試
    Kicked,          // 被 Kick -> 睇 reconnectOnKick
    KickedIdle,      // 掛機被 Kick -> 睇 reconnectOnKick
    UserLeave,       // 自己撳離開 -> 唔試
    VersionMismatch, // 版本唔啱 -> 唔試
    NotAllowed,      // 冇權限 / 未登入 -> 唔試
    Banned,          // 被 Ban -> 唔試
};

class ReconnectManager {
public:
    static ReconnectManager& getInstance();

    void setConfig(ModConfig const& config) { mConfig = config; }
    [[nodiscard]] ModConfig const& getConfig() const { return mConfig; }

    // Log callback，由 FastReconnectMod 接去 NativeMod logger。
    // 未 set 嗰陣 log() 係 no-op，唔會 crash。
    void setLogCallback(std::function<void(std::string const&)> callback) {
        mLog = std::move(callback);
    }
    void log(std::string const& message) const {
        if (mLog) {
            mLog(message);
        }
    }

    // 記低目標伺服器。v2 係由 Config（lastServerHost / lastServerPort）填入，
    // 因為 Android 冇已驗證嘅方法自動記低（見 Signatures.h 嘅「搵唔到」註解）。
    void setLastServer(ServerInfo info);
    [[nodiscard]] std::optional<ServerInfo> const& getLastServer() const { return mLastServer; }

    // 成功入到世界，Attempts 歸零。
    void onJoinedLevel() { mAttempts = 0; }

    // 每個 ClientInstance::update 叫一次（game thread）。
    // inWorld = getLocalPlayer(client) != nullptr。
    void onClientUpdate(void* clientInstance, bool inWorld);

    // 斷線入口。回傳 true = 會排程重試，false = 唔會試。
    bool onDisconnect(DisconnectReason reason, std::string const& serverMessage = "");

    // 強制立即試一次（留俾將來嘅手動重連掣；v2 未有 UI 叫佢）。
    void forceReconnect();

    void reset();

    [[nodiscard]] int getAttempts() const { return mAttempts; }
    [[nodiscard]] bool isReconnectActive() const { return mReconnectActive; }

private:
    ReconnectManager() = default;

    [[nodiscard]] bool shouldReconnect(DisconnectReason reason) const;
    [[nodiscard]] bool isReconnectableServer() const;
    void scheduleAttempt();
    void tryConnect(std::size_t readinessChecksLeft);

    // Windows 版 FastReconnect 用 40 次 x 500ms 等 client ready
    // （ReconnectManager.cpp：kReadinessChecks = 40，waitAndRetry +500ms）。
    static constexpr std::size_t kReadinessChecks = 40;
    static constexpr std::chrono::milliseconds kReadinessInterval{500};

    // TODO-CONNECT：ClientInstance::connectToThirdPartyServer 喺 Android
    // 1.26.70 搵唔到已驗證嘅 signature / vtable slot（見 Signatures.h），
    // 所以 v2 唔可以真係連線。呢個 flag 係刻意寫死做 false，等將來搵到
    // 先改。tryConnect() 會 log 返「本來會連去邊」，然後乾淨利落地停，
    // 唔會估一個地址出嚟 call，唔會無限 retry。
    static constexpr bool kConnectFunctionAvailable = false;

    ModConfig mConfig{};
    std::function<void(std::string const&)> mLog;
    std::optional<ServerInfo> mLastServer;
    void* mClient = nullptr;
    bool mWasInWorld = false;
    bool mHandlingDisconnect = false;
    bool mReconnectActive = false;
    int mAttempts = 0;
    std::size_t mChecksLeft = 0;
    std::optional<std::chrono::steady_clock::time_point> mNextActionAt;
};

} // namespace fastreconnect
