#include "mod/ReconnectManager.h"

#include <algorithm>
#include <cctype>

namespace fastreconnect {

ReconnectManager& ReconnectManager::getInstance() {
    static ReconnectManager instance;
    return instance;
}

void ReconnectManager::setLastServer(ServerInfo info) {
    if (info.isValid()) {
        mLastServer = info;
    }
}

void ReconnectManager::onRequestLeaveGameCalled(bool switchScreen, bool second) {
    // v3.0 只記錄 + log，唔用嚟做決定。原因：未驗證伺服器斷線嗰陣
    // 遊戲內部會唔會都行經 requestLeaveGame——如果會，呢個訊號就分唔到
    // 「自己離開」同「伺服器斷連」，用咗佢反而會漏咗應該重連嘅情況。
    // 實測方法見 README「點樣測試」第 4 步：對比手動離開同伺服器斷線
    // 兩種情況嘅 log。
    mLastLeaveGameCall = std::chrono::steady_clock::now();
    log("FastReconnect: requestLeaveGame called (switchScreen=" +
        std::string(switchScreen ? "true" : "false") +
        ", second=" + std::string(second ? "true" : "false") + ")");
}

bool ReconnectManager::isDisconnectScreen(std::string const& screenName) {
    std::string lower = screenName;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return lower.find("disconnect") != std::string::npos;
}

bool ReconnectManager::isLoadingScreen(std::string const& screenName) {
    if (screenName.empty()) {
        return true;
    }
    std::string lower = screenName;
    std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    // 對返 BeDD BeddGameOps.cpp 嘅 isLoadingScreenName 嘅 token 清單。
    static constexpr char const* kLoadingTokens[] = {
        "loading", "splash", "cubemap", "progress_screen", "screen_loading", "world_loading",
    };
    for (char const* token : kLoadingTokens) {
        if (lower.find(token) != std::string::npos) {
            return true;
        }
    }
    return false;
}

void ReconnectManager::onClientUpdate(void* clientInstance, bool inWorld) {
    mClient = clientInstance;
    auto const now = std::chrono::steady_clock::now();

    if (inWorld) {
        if (!mWasInWorld) {
            // 啱啱入到世界：Attempts 歸零，取消任何排緊嘅重試。
            // （對應 Windows 版嘅 ClientJoinLevelEvent -> onJoinedLevel()，
            // Android 冇呢個 event，用 localPlayer 由 null 變 non-null 嚟代替。）
            // 呢個亦都係 Connecting 階段嘅成功訊號。
            if (mReconnectActive && mAttempts > 0) {
                log("FastReconnect: reconnected to " + mLastServer->host + ":" +
                    std::to_string(mLastServer->port) + " (attempt " +
                    std::to_string(mAttempts) + ")");
            }
            onJoinedLevel();
            mHandlingDisconnect = false;
            mReconnectActive = false;
            mNextActionAt.reset();
            mPhase = Phase::Idle;
            mDecideDeadline.reset();
            mConnectDeadline.reset();
        }
        mWasInWorld = true;
        return;
    }

    // 唔喺世界入面。
    if (mWasInWorld) {
        // 由「喺世界」變「唔喺世界」：即係斷線 / 離開咗世界。
        // v3 唔會即刻決定重唔重連：先入 Deciding 階段，用畫面名去分
        // 「伺服器斷連」（disconnect 畫面）同「自己離開 / 玩完本地世界」
        // （start_screen / play_screen 等）。分錯嘅後果好嚴重：
        // 自己撳離開之後自動連返去伺服器，係 v3 最要避免嘅誤連。
        mWasInWorld = false;
        mPhase = Phase::Deciding;
        mDecideDeadline = now + kDecideTimeout;
        mLoggedScreenDuringDecide = false;
        log("FastReconnect: left world, checking screen to decide whether to reconnect...");
    }

    if (mPhase == Phase::Deciding) {
        std::string screen;
        if (mScreenNameProvider) {
            screen = mScreenNameProvider(clientInstance);
        }
        if (!screen.empty() && !mLoggedScreenDuringDecide) {
            log("FastReconnect: top screen after leaving world: \"" + screen + "\"");
            mLoggedScreenDuringDecide = true;
        }
        if (isDisconnectScreen(screen)) {
            // 伺服器斷連（被 kick / timeout / 伺服器重開）：可以重連。
            mPhase = Phase::Idle; // onDisconnect 會再排程，唔好留喺 Deciding
            mDecideDeadline.reset();
            onDisconnect(DisconnectReason::Unknown, "");
            return;
        }
        if (!isLoadingScreen(screen)) {
            // 實畫面，但係唔係 disconnect 畫面：即係自己離開 / 玩完本地世界。
            // 唔重連，唔係錯誤，log 一次等用家知道點解唔連。
            log("FastReconnect: left to \"" + screen +
                "\" (not a disconnect screen), not reconnecting");
            mPhase = Phase::Idle;
            mDecideDeadline.reset();
            return;
        }
        // 仲係 loading 畫面 / 讀唔到畫面名：繼續等。
        if (mDecideDeadline.has_value() && now >= *mDecideDeadline) {
            log("FastReconnect: could not confirm a disconnect screen within 1s, "
                "not reconnecting (fail-closed)");
            mPhase = Phase::Idle;
            mDecideDeadline.reset();
            return;
        }
        return;
    }

    if (mPhase == Phase::Connecting) {
        // 已經叫咗 connect，等入返世界；入到會喺上面 inWorld 分支處理。
        // 超時就當呢次嘗試失敗。
        if (mConnectDeadline.has_value() && now >= *mConnectDeadline) {
            mConnectDeadline.reset();
            if (mAttempts < mConfig.maxAttempts) {
                log("FastReconnect: connect attempt " + std::to_string(mAttempts) +
                    " timed out, retrying in " + std::to_string(mConfig.delaySeconds) +
                    "s (attempt " + std::to_string(mAttempts + 1) + "/" +
                    std::to_string(mConfig.maxAttempts) + ")");
                scheduleAttempt();
            } else {
                giveUp("connect timed out");
            }
        }
        return;
    }

    if (!mNextActionAt.has_value()) {
        return;
    }
    if (now < *mNextActionAt) {
        return;
    }
    mNextActionAt.reset();
    tryConnect(mChecksLeft);
}

bool ReconnectManager::onDisconnect(DisconnectReason reason, std::string const& serverMessage) {
    if (!mConfig.enabled || mHandlingDisconnect) {
        return false;
    }
    if (!isReconnectableServer()) {
        // 未設定目標伺服器（Config 嘅 lastServerHost 係空），唔知連返邊度。
        // 唔係錯誤，係未設定——log 一次等用家知道要去 Mod 設定填。
        log("FastReconnect: disconnected, but no target server is configured "
            "(set lastServerHost in the mod config)");
        return false;
    }
    if (!shouldReconnect(reason)) {
        return false;
    }
    if (!connectAvailable()) {
        // v2.1 嘅行為：未有 BeDD anchors，唔知 connectToThirdPartyServer
        // 喺邊，唔會估地址 call 落去。log 返本來會連去邊，等用家知道
        // 仲差 anchors.json（見 README）。
        log("FastReconnect: disconnected (reason: unknown on Android), would reconnect to " +
            mLastServer->host + ":" + std::to_string(mLastServer->port) +
            " but connectToThirdPartyServer is not resolved yet "
            "(anchors.json missing or invalid, see README). Auto-reconnect stops here.");
        return false;
    }

    mHandlingDisconnect = true;
    mReconnectActive = true;
    mAttempts = 0;

    (void)serverMessage;
    log("FastReconnect: disconnected (reason: unknown on Android), reconnecting in " +
        std::to_string(mConfig.delaySeconds) + "s (attempt 1/" +
        std::to_string(mConfig.maxAttempts) + ")");
    scheduleAttempt();
    return true;
}

void ReconnectManager::forceReconnect() {
    if (!mConfig.enabled || !isReconnectableServer()) {
        return;
    }
    if (!connectAvailable()) {
        log("FastReconnect: forceReconnect requested but connect is not available "
            "(anchors.json missing or invalid)");
        return;
    }
    mReconnectActive = true;
    mHandlingDisconnect = true;
    mAttempts = 0;
    mPhase = Phase::WaitingDelay;
    mChecksLeft = kReadinessChecks;
    mNextActionAt = std::chrono::steady_clock::now();
}

void ReconnectManager::reset() {
    mNextActionAt.reset();
    mClient = nullptr;
    mLastServer.reset();
    mWasInWorld = false;
    mHandlingDisconnect = false;
    mReconnectActive = false;
    mChecksLeft = 0;
    mAttempts = 0;
    mPhase = Phase::Idle;
    mDecideDeadline.reset();
    mConnectDeadline.reset();
    mLastLeaveGameCall.reset();
    mLoggedScreenDuringDecide = false;
}

bool ReconnectManager::shouldReconnect(DisconnectReason reason) const {
    switch (reason) {
    case DisconnectReason::UserLeave:
    case DisconnectReason::VersionMismatch:
    case DisconnectReason::NotAllowed:
    case DisconnectReason::Banned:
        return false;
    case DisconnectReason::Kicked:
    case DisconnectReason::KickedIdle:
        return mConfig.reconnectOnKick;
    case DisconnectReason::Unknown:
    default:
        return true;
    }
}

bool ReconnectManager::isReconnectableServer() const {
    return mLastServer.has_value() && mLastServer->isValid();
}

void ReconnectManager::scheduleAttempt() {
    mPhase = Phase::WaitingDelay;
    mChecksLeft = kReadinessChecks;
    mNextActionAt = std::chrono::steady_clock::now() +
                    std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                        std::chrono::duration<double>(mConfig.delaySeconds));
}

void ReconnectManager::giveUp(char const* why) {
    log("FastReconnect: giving up after " + std::to_string(mAttempts) +
        " reconnect attempts (" + why + ")");
    mReconnectActive = false;
    mHandlingDisconnect = false;
    mPhase = Phase::Idle;
    mNextActionAt.reset();
    mConnectDeadline.reset();
}

void ReconnectManager::tryConnect(std::size_t readinessChecksLeft) {
    if (!mConfig.enabled || !mReconnectActive || mClient == nullptr ||
        !isReconnectableServer()) {
        return;
    }
    if (mWasInWorld) {
        // 已經返咗入世界（例如用家自己手動入返去），唔使再試。
        mReconnectActive = false;
        mHandlingDisconnect = false;
        mPhase = Phase::Idle;
        return;
    }
    if (!connectAvailable()) {
        // 理論上唔會發生（onDisconnect 已經檢查過），但係防禦性檢查：
        // anchors 唔見咗就唔好叫 connect。
        log("FastReconnect: connect no longer available, stopping reconnect attempts");
        mReconnectActive = false;
        mHandlingDisconnect = false;
        mPhase = Phase::Idle;
        return;
    }

    // 第一階段：等 client 完全離開舊世界。
    // 對返 Windows 版流程（tryConnect -> waitAndRetry）：
    // isLeaveGameDone() 未 true 就每 500ms 試一次，最多 40 次。
    // BeDD 嘅 join op 冇 isReadyToReconnect 呢個 anchor，
    // 所以 v3 只用 isLeaveGameDone 做 readiness 門檻（見 RESEARCH.md 第 9 節）。
    mPhase = Phase::Readiness;
    auto isLeaveGameDone = mAnchors->isLeaveGameDoneFn();
    if (isLeaveGameDone != nullptr && !isLeaveGameDone(mClient)) {
        if (readinessChecksLeft > 0) {
            mChecksLeft = readinessChecksLeft - 1;
            mNextActionAt = std::chrono::steady_clock::now() + kReadinessInterval;
            return;
        }
        log("FastReconnect: client is not done leaving the game after 40 readiness "
            "checks, counting this as a failed attempt");
        ++mAttempts;
        if (mAttempts < mConfig.maxAttempts) {
            scheduleAttempt();
        } else {
            giveUp("client never finished leaving the game");
        }
        return;
    }

    // 第二階段：真正連線。呢度先係叫
    // ClientInstance::connectToThirdPartyServer(host, port) 嘅地方。
    // 地址唔係估出嚟：係 BeDD 由 1.26.60.4 嘅 libminecraftpe.so
    // 結構分析解出嚟、寫入 anchors.json、再經 Anchors::loadFromFile
    // 驗證（版本、對齊、可執行映射、cross-check）先會用到。
    // 簽名對返 BeDD android/BeddGameOps.cpp：
    //   void (*)(void* ci, McLibcxxString const* host, int port)，
    //   host 傳指標（即係 std::string const&）。
    // 呢個 call 喺 ClientInstance::update 嘅 detour 入面發生，
    // 即係 game thread——BeDD 嘅 join op 都係用 runOnGameThread
    // 將同一個 call 排去 game thread 做。
    ++mAttempts;
    const std::string& host = mLastServer->host;
    const int port = mLastServer->port;
    McLibcxxString mcHost;
    buildConstMcString(host, mcHost);
    // 注意：mcHost 嘅長字串形式係借用 host.c_str()；host 係 mLastServer
    // 嘅成員，喺呢個 call 期間一定仲在生。短字串（<= 22 字元）行 SSO，
    // 唔關事。
    log("FastReconnect: calling connectToThirdPartyServer(" + host + ":" +
        std::to_string(port) + ") (attempt " + std::to_string(mAttempts) + "/" +
        std::to_string(mConfig.maxAttempts) + ")");
    mAnchors->connectFn()(mClient, &mcHost, port);

    // 第三階段：等入返世界。入到會喺 onClientUpdate 嘅 inWorld 分支處理；
    // 10 秒都未入到就當呢次失敗，再排下一次。
    mPhase = Phase::Connecting;
    mConnectDeadline = std::chrono::steady_clock::now() + kConnectTimeout;
    mNextActionAt.reset();
}

} // namespace fastreconnect
