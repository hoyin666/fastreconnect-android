#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <optional>
#include <string>

#include "mod/Anchors.h"
#include "mod/Config.h"
#include "mod/ServerInfo.h"

namespace fastreconnect {

// 斷線原因。Android 攞唔到真正嘅 DisconnectFailReason
// （ClientNetworkHandler::onDisconnect、ClientInstance::
// flagDisconnectionAndNotify 喺 BedrockTools 全部搜尋唔到，
// BeDD 嘅 anchors 亦冇呢兩個函數），
// 所以 Hook 嗰條路只可以傳 Unknown；Kicked / UserLeave 等分類留返俾
// 將來有真正 reason 來源嗰陣用，shouldReconnect() 嘅邏輯照跟 Windows 版。
// v3 用畫面名去分「自己離開」同「伺服器斷連」（見下面 Phase::Deciding），
// 唔係用呢個 enum。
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

    // v3 新增：由 FastReconnectMod 傳入嘅 anchors（BeDD 解出嚟嘅函數地址）。
    // 冇 anchors / anchors 無效嗰陣係 nullptr，connect 就唔會行，
    // 行返 v2.1 嘅行為（只偵測、只 log）。
    void setAnchors(Anchors const* anchors) { mAnchors = anchors; }
    // 讀畫面名嘅 callback（由 ReconnectHooks 用 anchors 嘅
    // getTopScreenName 地址提供）。冇嗰陣畫面名係空字串，分辨唔到就
    // 唔會重連（fail closed）。
    void setScreenNameProvider(std::function<std::string(void*)> provider) {
        mScreenNameProvider = std::move(provider);
    }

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

    // 記低目標伺服器。v3 仍然由 Config（lastServerHost / lastServerPort）填入，
    // 因為 Android 冇已驗證嘅方法自動記低（見 Signatures.h 嘅「搵唔到」註解）。
    void setLastServer(ServerInfo info);
    [[nodiscard]] std::optional<ServerInfo> const& getLastServer() const { return mLastServer; }

    // 成功入到世界，Attempts 歸零。
    void onJoinedLevel() { mAttempts = 0; }

    // 每個 ClientInstance::update 叫一次（game thread）。
    // inWorld = getLocalPlayer(client) != nullptr。
    void onClientUpdate(void* clientInstance, bool inWorld);

    // 斷線入口（已經由 Deciding 階段確認係伺服器斷連先會叫）。
    // 回傳 true = 會排程重試，false = 唔會試。
    bool onDisconnect(DisconnectReason reason, std::string const& serverMessage = "");

    // requestLeaveGame hook 嘅 log-only 訊號（v3.0 唔用嚟做決定，
    // 只係記錄低等測試嗰陣驗證：伺服器斷線會唔會都行經呢個函數。
    // 如果實測證明佢只會喺自己撳離開嗰陣叫，v3.1 可以用佢做第二重訊號）。
    void onRequestLeaveGameCalled(bool switchScreen, bool second);

    // 強制立即試一次（留俾將來嘅手動重連掣；v3 未有 UI 叫佢）。
    // 手動觸發等同用家已經確認要連，所以唔經畫面名分辨。
    void forceReconnect();

    void reset();

    [[nodiscard]] int getAttempts() const { return mAttempts; }
    [[nodiscard]] bool isReconnectActive() const { return mReconnectActive; }

private:
    ReconnectManager() = default;

    // v3 狀態機（全部轉換都喺 onClientUpdate 入面、game thread 發生）：
    // Idle ->（inWorld 由 true 變 false）-> Deciding（每 tick 讀畫面名，
    //   最多等 1 秒）-> 係 disconnect 畫面 -> WaitingDelay（等 delaySeconds）
    //   -> Readiness（每 500ms 檢查 isLeaveGameDone，最多 40 次）
    //   -> Connecting（已經叫咗 connectToThirdPartyServer，等入返世界，
    //   最多等 10 秒）-> 入到世界 -> Idle；超時 -> WaitingDelay（下一次嘗試）
    //   或放棄。Deciding 見到唔係 disconnect 嘅實畫面（例如 start_screen /
    //   play_screen）-> Idle（唔重連）；等極都等唔到實畫面 -> Idle（fail closed）。
    enum class Phase {
        Idle,
        Deciding,
        WaitingDelay,
        Readiness,
        Connecting,
    };

    [[nodiscard]] bool shouldReconnect(DisconnectReason reason) const;
    [[nodiscard]] bool isReconnectableServer() const;
    [[nodiscard]] bool connectAvailable() const {
        return mAnchors != nullptr && mAnchors->connectAvailable();
    }
    void scheduleAttempt();
    void tryConnect(std::size_t readinessChecksLeft);
    void giveUp(char const* why);

    // 畫面名分類（對返 BeDD BeddGameOps.cpp 嘅 isLoadingScreenName 做法，
    // 再加 "disconnect" 判斷）。全部轉小寫之後做 substring 比對。
    static bool isDisconnectScreen(std::string const& screenName);
    static bool isLoadingScreen(std::string const& screenName);

    // Windows 版 FastReconnect 用 40 次 x 500ms 等 client ready
    // （ReconnectManager.cpp：kReadinessChecks = 40，waitAndRetry +500ms）。
    static constexpr std::size_t kReadinessChecks = 40;
    static constexpr std::chrono::milliseconds kReadinessInterval{500};
    // 斷線之後等幾耐去確認畫面名。disconnect 畫面通常喺幾個 tick 之內出現；
    // 等 1 秒都未見到實畫面，就當分辨唔到，唔重連。
    static constexpr std::chrono::milliseconds kDecideTimeout{1000};
    // 叫咗 connectToThirdPartyServer 之後，等幾耐先當呢次嘗試失敗。
    static constexpr std::chrono::seconds kConnectTimeout{10};

    ModConfig mConfig{};
    std::function<void(std::string const&)> mLog;
    std::optional<ServerInfo> mLastServer;
    Anchors const* mAnchors = nullptr;
    std::function<std::string(void*)> mScreenNameProvider;
    void* mClient = nullptr;
    bool mWasInWorld = false;
    bool mHandlingDisconnect = false;
    bool mReconnectActive = false;
    int mAttempts = 0;
    std::size_t mChecksLeft = 0;
    std::optional<std::chrono::steady_clock::time_point> mNextActionAt;
    Phase mPhase = Phase::Idle;
    std::optional<std::chrono::steady_clock::time_point> mDecideDeadline;
    std::optional<std::chrono::steady_clock::time_point> mConnectDeadline;
    std::optional<std::chrono::steady_clock::time_point> mLastLeaveGameCall;
    bool mLoggedScreenDuringDecide = false;
};

} // namespace fastreconnect
