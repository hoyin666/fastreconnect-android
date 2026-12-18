#pragma once

#include <pl/memory/Hook.hpp>

namespace fastreconnect {

// 裝 / 拆 ClientInstance::update 嘅 Hook，順便提供 getLocalPlayer 查詢。
//
// 做法（全部對返已驗證來源）：
// - 用 pl::memory::resolveSignature(pattern, "libminecraftpe.so") 搵地址
//   （Preloader SDK 0.2.2，include/pl/memory/Signature.hpp），
//   回傳 0 即係搵唔到，唔裝 Hook，個 Mod 照載入。
// - 用 pl::memory::HookHandle 裝 detour（Preloader SDK 0.2.2，
//   include/pl/memory/Hook.hpp；用法見 LeviMC 文件
//   https://levimc.org/LeviLamina/developer_guides/android/api/hook/ ）。
//   Detour 簽名必須同目標一模一樣：bool (void*, bool, bool)
//   （BedrockTools src/core/GameHooks.cpp：
//   using ClientInstanceUpdateFn = bool(*)(void*, bool, bool);）。
// - Detour 入面一定要叫 original，唔可以直接叫 target 地址，
//   否則會無限遞迴（LeviMC Hook API 文件「Common Mistakes」）。
// - 唔會喺 target 模組未載入之前裝 Hook：install() 喺 enable() 先叫，
//   而且 resolve 返 0 就直接放棄。
class ReconnectHooks {
public:
    static ReconnectHooks& getInstance();

    // 裝 Hook。成功返 true；搵唔到地址、對唔齊、裝唔到都返 false，
    // 但唔會令個 Mod 載入失敗（FastReconnectMod::enable 會繼續返 true）。
    bool install();
    void uninstall();

    [[nodiscard]] bool installed() const { return mInstalled; }

    // 用已驗證嘅 ClientInstanceGetLocalPlayer pattern 叫一次。
    // 返 non-null = 而家喺世界入面；返 null = 喺 Menu / 斷線畫面 / 未入世界。
    // 未 install 嗰陣返 null。
    [[nodiscard]] void* getLocalPlayer(void* clientInstance) const;

private:
    ReconnectHooks() = default;

    using ClientInstanceUpdateFn = bool (*)(void*, bool, bool);
    using GetLocalPlayerFn = void* (*)(void*);

    static bool clientUpdateDetour(void* clientInstance, bool first, bool second);

    bool mInstalled = false;
    ClientInstanceUpdateFn mOriginalUpdate = nullptr;
    GetLocalPlayerFn mGetLocalPlayer = nullptr;
    // RAII：destructor / reset() 會自動 unhook。
    pl::memory::HookHandle mUpdateHook;
};

} // namespace fastreconnect
