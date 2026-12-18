#include "mod/ReconnectManager.h"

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

void ReconnectManager::onClientUpdate(void* clientInstance, bool inWorld) {
    mClient = clientInstance;

    if (inWorld) {
        if (!mWasInWorld) {
            // 啱啱入到世界：Attempts 歸零，取消任何排緊嘅重試。
            // （對應 Windows 版嘅 ClientJoinLevelEvent -> onJoinedLevel()，
            // Android 冇呢個 event，用 localPlayer 由 null 變 non-null 嚟代替。）
            onJoinedLevel();
            mHandlingDisconnect = false;
            mReconnectActive = false;
            mNextActionAt.reset();
        }
        mWasInWorld = true;
        return;
    }

    // 唔喺世界入面。
    if (mWasInWorld) {
        // 由「喺世界」變「唔喺世界」：即係斷線 / 離開咗世界。
        // 注意：Android 呢度分唔到「被 kick / timeout」同「自己撳離開」
        // （冇 DisconnectFailReason 來源），亦分唔到伺服器世界同本地世界。
        // v2 唔會誤連去邊度，因為 tryConnect() 嘅終端 call 係 stub
        // （見 kConnectFunctionAvailable = false）；但係將來 v3
        // 補返真正連線之前，一定要先解決呢個分辨問題，唔可以直接開 auto-fire。
        mWasInWorld = false;
        onDisconnect(DisconnectReason::Unknown, "");
    }

    if (!mNextActionAt.has_value()) {
        return;
    }
    if (std::chrono::steady_clock::now() < *mNextActionAt) {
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
    if (mAttempts >= mConfig.maxAttempts) {
        log("FastReconnect: giving up after " + std::to_string(mAttempts) +
            " reconnect attempts");
        mReconnectActive = false;
        mHandlingDisconnect = false;
        return false;
    }

    mHandlingDisconnect = true;
    mReconnectActive = true;
    ++mAttempts;

    (void)serverMessage;
    log("FastReconnect: disconnected (reason: unknown on Android), reconnecting in " +
        std::to_string(mConfig.delaySeconds) + "s (attempt " +
        std::to_string(mAttempts) + "/" + std::to_string(mConfig.maxAttempts) + ")");
    scheduleAttempt();
    return true;
}

void ReconnectManager::forceReconnect() {
    if (!mConfig.enabled || !isReconnectableServer()) {
        return;
    }
    mReconnectActive = true;
    mHandlingDisconnect = true;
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
    mChecksLeft = kReadinessChecks;
    mNextActionAt = std::chrono::steady_clock::now()
        + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<double>(mConfig.delaySeconds));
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
        return;
    }

    // TODO-CONNECT (v3)：呢度先係真正叫
    // ClientInstance::connectToThirdPartyServer(host, port) 嘅地方。
    // 而家唔得，因為：
    // 1. BedrockTools 1.5.18 成個 repo 都冇呢個函數嘅 signature；
    // 2. 佢係 ClientInstance 嘅 virtual function，Android 嗰邊嘅 vtable slot
    //    係幾多，未驗證，唔可以估；
    // 3. libminecraftpe.so 係 stripped，dlsym 搵唔到佢。
    // 所以 v2 喺呢度只會 log 一次「本來會連去邊」，然後乾淨停低，
    // 唔會 retry 40 次造成 log 洗版，亦唔會估地址 call 落去搞到閃退。
    // 將來搵到之後，呢度要跟足 Windows 版嘅流程先：
    // - 先檢查係咪仲喺 disconnect 畫面（getScreenName 搵 "disconnect"），
    //   係就先 _processLeaveScreen() 熄咗佢，等 500ms 再試；
    // - 再檢查 isLeaveGameDone() && isReadyToReconnect()，未 ready 就
    //   waitAndRetry（readinessChecksLeft - 1，+500ms），最多 40 次；
    // - ready 先 call connectToThirdPartyServer(host, port)。
    //   上面三個函數喺 Android 全部未搵到，v3 要逐個搵返先。
    (void)readinessChecksLeft;
    const std::string& host = mLastServer->host;
    const int port = mLastServer->port;
    log("FastReconnect: would reconnect to " + host + ":" + std::to_string(port) +
        " (attempt " + std::to_string(mAttempts) + "/" +
        std::to_string(mConfig.maxAttempts) +
        ") but connectToThirdPartyServer is not resolved on Android yet "
        "(TODO-CONNECT). Auto-reconnect stops here.");
    mReconnectActive = false;
    mHandlingDisconnect = false;
}

} // namespace fastreconnect
