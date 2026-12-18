#include "mod/ReconnectHooks.h"

#include <cstdint>
#include <string>

#include <pl/memory/Signature.hpp>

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

    // 3. 裝 Hook。HookHandle 構造函數即刻裝，installed() 話你知裝唔裝到。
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
    return true;
}

void ReconnectHooks::uninstall() {
    // 先 unhook，之後先清狀態，避免 detour 喺拆緊嗰陣仲用緊舊 pointer。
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

} // namespace fastreconnect
