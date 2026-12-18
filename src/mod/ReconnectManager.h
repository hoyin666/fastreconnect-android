#pragma once

#include <chrono>
#include <cstddef>
#include <optional>
#include <string>

#include "mod/Config.h"
#include "mod/ServerInfo.h"

namespace fastreconnect {

// 斷線原因 (簡化版，對應 Windows 版 FastReconnect 嘅 DisconnectFailReason)。
// v1 用 string 嚟分，唔依賴 LeviLamina 嘅 mc/* header，
// 等 Hook 補返之後先將真實嘅 reason 傳入嚟。
enum class DisconnectReason {
    Unknown,       // 未知 / Timeout / 網絡錯 -> 可以試
    Kicked,        // 被 Kick -> 睇 reconnectOnKick
    KickedIdle,    // 掛機被 Kick -> 睇 reconnectOnKick
    UserLeave,     // 自己撳離開 -> 唔試
    VersionMismatch, // 版本唔啱 -> 唔試
    NotAllowed,    // 冇權限 / 未登入 -> 唔試
    Banned,        // 被 Ban -> 唔試
};

class ReconnectManager {
public:
    static ReconnectManager& getInstance();

    void setConfig(ModConfig const& config) { mConfig = config; }
    [[nodiscard]] ModConfig const& getConfig() const { return mConfig; }

    // 記低最後一個伺服器。Hook 補返之後，由 onConnectionInfoSet() 叫。
    void setLastServer(ServerInfo info);
    [[nodiscard]] std::optional<ServerInfo> const& getLastServer() const { return mLastServer; }

    // 成功入到世界，Attempts 歸零。
    void onJoinedLevel() { mAttempts = 0; }

    // 斷線入口。回傳 true = 會排程重試，false = 唔會試。
    bool onDisconnect(DisconnectReason reason, std::string const& serverMessage = "");

    // 每個 Tick / ClientUpdate 叫一次，檢查係咪夠鐘試。
    // v1: 只做計時，真正連線要等 Hook 補返。
    // 回傳 true = 今次應該嘗試連線 (但 v1 嘅 tryConnect() 會 Log 住先唔真連)。
    bool onTick();

    // 強制立即試一次 (例如之後加個 Reconnect 掣)。
    void forceReconnect();

    void reset();

    [[nodiscard]] int getAttempts() const { return mAttempts; }
    [[nodiscard]] bool isReconnectActive() const { return mReconnectActive; }
    [[nodiscard]] bool isReadyToRetry() const {
        return mNextActionAt.has_value() && std::chrono::steady_clock::now() >= *mNextActionAt;
    }

private:
    ReconnectManager() = default;

    [[nodiscard]] bool shouldReconnect(DisconnectReason reason) const;
    void scheduleAttempt();
    // TODO(HOOK): 呢度先係真正叫 ClientInstance::connectToThirdPartyServer(host, port) 嘅地方。
    // v1 淨係 Log，唔真連，避免未有 Signature 就亂 Call 搞到閃退。
    bool tryConnect();

    ModConfig mConfig{};
    std::optional<ServerInfo> mLastServer;
    bool mHandlingDisconnect = false;
    bool mReconnectActive = false;
    int mAttempts = 0;
    std::optional<std::chrono::steady_clock::time_point> mNextActionAt;
};

} // namespace fastreconnect
