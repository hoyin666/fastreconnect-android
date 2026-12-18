#include "mod/ReconnectManager.h"

#include "mod/FastReconnectMod.h"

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

bool ReconnectManager::onDisconnect(DisconnectReason reason, std::string const& serverMessage) {
    if (!mConfig.enabled || mHandlingDisconnect) {
        return false;
    }
    if (!mLastServer.has_value() || !mLastServer->isValid()) {
        // 未記低伺服器，唔知連返邊度。
        // Hook 補返之後，setLastServer() 會喺加入伺服器嗰陣叫。
        return false;
    }
    if (!shouldReconnect(reason)) {
        return false;
    }
    if (mAttempts >= mConfig.maxAttempts) {
        mReconnectActive = false;
        mHandlingDisconnect = false;
        return false;
    }

    mHandlingDisconnect = true;
    mReconnectActive = true;
    ++mAttempts;

    // Log 經 FastReconnectMod 嘅 logger 會喺 v2 先接駁，
    // v1 用呢個計數嚟話俾外面知發生咩事。
    (void)serverMessage;
    scheduleAttempt();
    return true;
}

bool ReconnectManager::onTick() {
    if (!mNextActionAt.has_value()) {
        return false;
    }
    if (std::chrono::steady_clock::now() < *mNextActionAt) {
        return false;
    }
    mNextActionAt.reset();
    return tryConnect();
}

void ReconnectManager::forceReconnect() {
    if (!mConfig.enabled || !mLastServer.has_value()) {
        return;
    }
    mReconnectActive = true;
    mHandlingDisconnect = true;
    mNextActionAt = std::chrono::steady_clock::now();
}

void ReconnectManager::reset() {
    mNextActionAt.reset();
    mLastServer.reset();
    mHandlingDisconnect = false;
    mReconnectActive = false;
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

void ReconnectManager::scheduleAttempt() {
    mNextActionAt = std::chrono::steady_clock::now()
        + std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<double>(mConfig.delaySeconds));
}

bool ReconnectManager::tryConnect() {
    if (!mConfig.enabled || !mReconnectActive || !mLastServer.has_value()) {
        return false;
    }

    // TODO(HOOK) — v2 先做，v1 唔真連：
    // 1. 喺 BedrockTools / preloader-android 搵 1.26.70 嘅 Signature：
    //    - ClientInstanceUpdate (攞 current ClientInstance*)
    //    - ClientInstance::getScreenName / isLeaveGameDone / isReadyToReconnect
    //    - ClientInstance::connectToThirdPartyServer(host, port)
    //    - DisconnectScreenController::_processLeaveScreen
    // 2. 用 pl::memory::Hook + Signature Scan 接駁，
    //    喺 onDisconnect() 嗰陣記低 mClient，喺 tryConnect() 嗰陣：
    //    - 如果仲喺 disconnect 畫面，先叫 _processLeaveScreen() 熄咗佢，等 500ms 再試
    //    - 如果 isLeaveGameDone() && isReadyToReconnect()，先叫 connectToThirdPartyServer()
    // 3. 成功入到世界，onJoinedLevel() 會將 mAttempts 歸零。
    //
    // 未有 Signature 就唔好亂 Call，否則 99% 閃退。
    // 所以 v1 呢度回傳 false，等 Hook 補返。
    mReconnectActive = false;
    mHandlingDisconnect = false;
    return false;
}

} // namespace fastreconnect
