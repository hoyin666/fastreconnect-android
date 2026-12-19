#include "mod/ReconnectHooks.h"

#include <cstdint>
#include <string>

#include <pl/memory/Signature.hpp>

#include "mod/McString.h"
#include "mod/ReconnectManager.h"
#include "mod/Signatures.h"

namespace fastreconnect {

ReconnectHooks& ReconnectHooks::getInstance() {
    static ReconnectHooks instance;
    return instance;
}

void* ReconnectHooks::getLocalPlayer(void* clientInstance) const {
    if (clientInstance == nullptr || mGetLocalPlayer == nullptr) {
        return nullptr;
    }
    return mGetLocalPlayer(clientInstance);
}

std::string ReconnectHooks::getTopScreenName(void* clientInstance) const {
    // 淨係要求 getTopScreenName 自己嗰個地址有效，唔要求成組 connect
    // anchors 齊晒——畫面名係用嚟分辨，唔係用嚟連線。
    if (clientInstance == nullptr || mAnchors == nullptr || !mAnchors->loaded() ||
        mAnchors->resolved().getTopScreenName == 0) {
        return {};
    }
    auto fn = mAnchors->getTopScreenNameFn();
    if (fn == nullptr) {
        return {};
    }
    // getTopScreenName 以值回傳一個 libc++ std::string（McLibcxxString）。
    // 讀法對返 BeDD android/BeddGameOps.cpp 嘅 callGetTopScreenName。
    McLibcxxString raw = fn(clientInstance);
    return readReturnedMcString(raw, mAnchors->mcDeleteFn());
}

bool ReconnectHooks::install() {
    if (mInstalled) {
        return true;
    }
    auto& manager = ReconnectManager::getInstance();

    // 1. ClientInstance::update：matchStart 返嚟，再 -36 先係 function 入口。
    //    （見 Signatures.h 嘅來源註解。）
    const auto updateMatch = pl::memory::resolveSignature(
        signatures::kClientInstanceUpdatePattern, signatures::kModuleName
    );
    if (updateMatch == 0) {
        manager.log("FastReconnect: ClientInstanceUpdate signature not found in "
                    "libminecraftpe.so, hooks disabled (mod still loaded)");
        return false;
    }
    const auto updateEntry = static_cast<std::uintptr_t>(
        static_cast<std::ptrdiff_t>(updateMatch) + signatures::kClientInstanceUpdateAdjustment
    );
    // BedrockTools 自己嘅 scanner 要求 (start + target) % 4 == 0，照跟。
    // 如果對唔齊，好大機會係 pattern 喺呢個遊戲版本 match 錯咗位，唔好硬裝。
    if (updateEntry == 0 || updateEntry % 4 != 0) {
        manager.log("FastReconnect: ClientInstanceUpdate entry is not 4-byte aligned, "
                    "hooks disabled (mod still loaded)");
        mGetLocalPlayer = nullptr;
        return false;
    }

    // 2. ClientInstance::getLocalPlayer：adjustment 係 0，matchStart 就係入口。
    const auto localPlayerMatch = pl::memory::resolveSignature(
        signatures::kClientInstanceGetLocalPlayerPattern, signatures::kModuleName
    );
    if (localPlayerMatch == 0) {
        manager.log("FastReconnect: ClientInstanceGetLocalPlayer signature not found, "
                    "hooks disabled (mod still loaded)");
        return false;
    }

    mGetLocalPlayer = reinterpret_cast<GetLocalPlayerFn>(localPlayerMatch);

    // 3. Cross-check：BeDD 嗰份 anchors 入面嘅 ciUpdate / getLocalPlayer
    //    地址，應該同上面 pattern 解出嚟嘅一模一樣。如果唔一樣，即係份
    //    anchors.json 唔係呢個二進制嘅——成份唔用（fail closed），
    //    連線功能停用，但係 update hook 照裝，偵測功能唔受影響。
    if (mAnchors != nullptr && mAnchors->loaded()) {
        std::string error;
        if (!mAnchors->crossCheckUpdateAndLocalPlayer(updateEntry, localPlayerMatch, error)) {
            manager.log("FastReconnect: " + error);
            manager.log("FastReconnect: anchors disabled, running in v2.1 mode "
                        "(detection only, no auto-connect)");
            // mAnchors 喺 Anchors 入面已經被打返落唔用，呢度唔使再做嘢；
            // setAnchors 嗰個指標本身唔使清，因為 connectAvailable() 會返 false。
        } else if (mAnchors->connectAvailable()) {
            manager.log("FastReconnect: anchors cross-check passed "
                        "(BeDD ciUpdate/getLocalPlayer match the pattern-resolved "
                        "addresses for 1.26.60.4)");
        }
    }

    // 4. 裝 update Hook。HookHandle 構造函數即刻裝，installed() 話你知裝唔裝到。
    //    注意：一定要將 original 傳入去，detour 入面叫 original，唔好叫 target。
    mUpdateHook = pl::memory::HookHandle(
        reinterpret_cast<void*>(updateEntry),
        reinterpret_cast<void*>(&ReconnectHooks::clientUpdateDetour),
        reinterpret_cast<void**>(&mOriginalUpdate),
        pl::memory::HookPriority::Normal
    );
    if (!mUpdateHook.installed()) {
        manager.log("FastReconnect: pl::memory::hook failed for ClientInstanceUpdate, "
                    "hooks disabled (mod still loaded)");
        mGetLocalPlayer = nullptr;
        mOriginalUpdate = nullptr;
        return false;
    }

    mInstalled = true;
    manager.log("FastReconnect: ClientInstanceUpdate hook installed");

    // 5. requestLeaveGame hook（log-only，v3.0 唔用嚟做決定）。
    //    只係喺有有效 anchors 嗰陣先裝；裝唔到都唔影響上面嘅 update hook。
    if (mAnchors != nullptr && mAnchors->leaveGameHookAvailable()) {
        mLeaveGameHook = pl::memory::HookHandle(
            reinterpret_cast<void*>(mAnchors->resolved().requestLeaveGame),
            reinterpret_cast<void*>(&ReconnectHooks::requestLeaveGameDetour),
            reinterpret_cast<void**>(&mOriginalLeaveGame),
            pl::memory::HookPriority::Normal
        );
        if (mLeaveGameHook.installed()) {
            manager.log("FastReconnect: requestLeaveGame hook installed (log-only)");
        } else {
            manager.log("FastReconnect: requestLeaveGame hook failed to install "
                        "(continuing without it; connect is unaffected)");
            mOriginalLeaveGame = nullptr;
        }
    }
    return true;
}

void ReconnectHooks::uninstall() {
    // 先 unhook，之後先清狀態，避免 detour 喺拆緊嗰陣仲用緊舊 pointer。
    mLeaveGameHook.reset();
    mOriginalLeaveGame = nullptr;
    mUpdateHook.reset();
    mOriginalUpdate = nullptr;
    mGetLocalPlayer = nullptr;
    mInstalled = false;
}

// Detour 簽名必須同目標一模一樣：bool (void*, bool, bool)。
// 流程跟足兩邊已驗證嘅做法：
// - BedrockTools clientUpdateDetour（src/core/GameHooks.cpp）：
//   先記低 clientInstance，再叫 original，再發佈事件。
// - Windows FastReconnect ClientUpdateHook：叫 origin 先，再 onClientUpdate。
// 我哋：叫 original 先，之後用 getLocalPlayer 判斷係咪喺世界入面，
// 再將結果交俾 ReconnectManager::onClientUpdate。
bool ReconnectHooks::clientUpdateDetour(void* clientInstance, bool first, bool second) {
    auto& hooks = ReconnectHooks::getInstance();
    bool result = false;
    if (hooks.mOriginalUpdate != nullptr) {
        result = hooks.mOriginalUpdate(clientInstance, first, second);
    }
    const bool inWorld = hooks.getLocalPlayer(clientInstance) != nullptr;
    ReconnectManager::getInstance().onClientUpdate(clientInstance, inWorld);
    return result;
}

// requestLeaveGame detour：淨係 log，唔改行為。
// 簽名對返 BeDD android/BeddGameOps.cpp：
//   using CiRequestLeaveGameFn = void (*)(void* ci, bool switchScreen, bool b2);
// BeDD 嘅 leave op 係咁叫：(ci, true, false)。
// v3.0 唔用呢個訊號嚟決定重唔重連（見 ReconnectManager.h 嘅註解），
// 只係記錄低，等實測嗰陣對比「手動離開」同「伺服器斷線」兩種情況。
void ReconnectHooks::requestLeaveGameDetour(void* clientInstance, bool switchScreen, bool second) {
    auto& hooks = ReconnectHooks::getInstance();
    if (hooks.mOriginalLeaveGame != nullptr) {
        hooks.mOriginalLeaveGame(clientInstance, switchScreen, second);
    }
    ReconnectManager::getInstance().onRequestLeaveGameCalled(switchScreen, second);
}

} // namespace fastreconnect
