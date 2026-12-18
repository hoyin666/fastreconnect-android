#pragma once

// v2 已驗證嘅 Signature（Minecraft 1.26.70，libminecraftpe.so，ARM64）。
//
// 來源（全部對返原檔，唔係估出嚟）：
// - BedrockTools v1.5.18，commit 590e49e76baca84b993c681a6ce2b55f7b777ed9
//   （QYCottage/BedrockTools，main 分支，2026-12-18）：
//   - include/bedrocktools/memory/Signatures.hpp — SignatureId::ClientInstanceUpdate、
//     ClientInstanceGetLocalPlayer 有定義；connectToThirdPartyServer、getScreenName、
//     DisconnectScreen、isLeaveGameDone、isReadyToReconnect、GameConnectionInfo
//     全部冇定義（用 GitHub code search 逐個查過，0 個結果）。
//   - src/sdk/memory/Signatures.cpp — 下面兩條 pattern 逐字抄自呢個檔案。
// - BedrockTools 1.5.15 / 1.5.16 係 26.70 版本（第三方發佈站 9minecraft /
//   for-minecraft.com 註明 "built for Minecraft Bedrock 26.70"）；
//   1.5.18 係同一條線之後嘅版本。但係：呢兩條 pattern 喺 1.26.70.3 嘅
//   libminecraftpe.so 入面係咪唯一匹配，呢度冇部機、冇 .so 檔，
//   驗證唔到——Push 上 GitHub 之後要睇 log（見 README「點樣測試」）。
//   如果 resolve 返 0 或者對唔齊，Hook 唔會裝，個 Mod 照樣載入，唔會閃退。
//
// 調整值（adjustment）點嚟：
// - BedrockTools 自己嘅 scanner 計 target = matchStart + adjustment，
//   ClientInstanceUpdate 係 -36（即係 function 入口喺 match 之前 36 bytes）。
// - pl::memory::resolveSignature（Preloader 0.2.2，
//   src/pl/memory/Signature.cpp）回傳嘅係 match 嘅第一個 byte
//   （scanCompiledPatterns：found = region.start + candidateOffset，
//   candidateOffset = anchorOffset - anchorIndex），
//   同 BedrockTools 嘅 matchStart 係同一個意思，所以 entry = match - 36。
//   另外 BedrockTools 要求 (start + target) % 4 == 0，我哋照跟。
// - ClientInstanceGetLocalPlayer 嘅 adjustment 係 0，matchStart 就係入口。

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace fastreconnect::signatures {

// 遊戲主 .so，Preloader 0.2.2 嘅 resolveSignature 就係用呢個名去 dlopen。
inline constexpr std::string_view kModuleName = "libminecraftpe.so";

// ClientInstance::update — BedrockTools 叫佢 ClientInstanceUpdate。
// 函數類型（BedrockTools src/core/GameHooks.cpp）：
//   using ClientInstanceUpdateFn = bool (*)(void*, bool, bool);
// 注意：Windows 版 FastReconnect 嘅 ClientInstance::$update 只得一個 bool
// 參數，Android 呢個有兩個 bool，唔可以直接照抄 Windows 嗰個簽名。
inline constexpr std::string_view kClientInstanceUpdatePattern =
    "59 D0 3B D5 ? ? ? 52 F5 03 02 2A 28 17 40 F9 F4 03 01 2A F3 03 00 AA";
inline constexpr std::ptrdiff_t kClientInstanceUpdateAdjustment = -36;

// ClientInstance::getLocalPlayer — BedrockTools 叫佢 ClientInstanceGetLocalPlayer。
// 函數類型（BedrockTools include/bedrocktools/sdk/client/ClientInstance.hpp）：
//   Player* (*)(ClientInstance*)；入咗世界就返 non-null，喺 Menu / 斷線畫面返 null。
// v2.1 修正（2026-12-19）：v2 抄呢條 pattern 嗰陣漏咗一個 "?"（BedrockTools
// 原檔第 65 個 token，52 後面嗰組本來有 8 個 "?"，v2 得 7 個），
// 成條 pattern 得 127 個 token，之後所有固定 byte 錯位一個 byte，
// resolveSignature 永遠返 0——唔係遊戲版本問題，係抄寫錯。
// v2.1 已用程式逐個 token 對返 BedrockTools 590e49e 原檔，
// 而家係 128 個 token，同原檔逐字相同（見 RESEARCH.md 第 7 節）。
// Update 嗰條 pattern 亦已同樣對過，v2 嗰陣已經係啱嘅。
inline constexpr std::string_view kClientInstanceGetLocalPlayerPattern =
    "? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? 91 53 D0 3B D5 E8 03 00 AA ? ? ? 91 ? ? ? "
    "F9 ? ? ? 91 ? ? ? F8 ? ? ? ? ? ? ? 91 ? ? ? ? ? ? ? 36 ? ? ? 91 ? ? ? 52 ? "
    "? ? ? ? ? ? ? E0 03 1F AA ? ? ? F9 ? ? ? F8 1F 01 09 EB ? ? ? 54 ? ? ? A9 ? ? "
    "? F9 ? ? ? 91 C0 03 5F D6 ? ? ? ? C0 03 5F D6 C0 03 5F D6 ? ? ? A9 ? ? ? F9";
inline constexpr std::ptrdiff_t kClientInstanceGetLocalPlayerAdjustment = 0;

// ---------------------------------------------------------------------------
// 搵唔到嘅嘢（唔好估，唔好硬寫）：
// - ClientInstance::connectToThirdPartyServer：BedrockTools 成個 repo 搜尋 0 結果；
//   LeviLamina Windows API 有呢個成員（$connectToThirdPartyServer(std::string const&,
//   int)，Windows mangled 名見 LiteLDev/mcapi-requests issue #394），但係 Android
//   冇已發佈嘅 signature / vtable slot。見 ReconnectManager.cpp 嘅 TODO-CONNECT。
// - ClientInstance::getScreenName、isLeaveGameDone、isReadyToReconnect、
//   setLeaveGameInProgressAsReadyToContinue、DisconnectScreenController::
//   _processLeaveScreen：BedrockTools 搜尋全部 0 結果。
// - Social::GameConnectionInfo / ClientInstance::setGameConnectionInfo：
//   BedrockTools 搜尋 0 結果，所以 Android 唔能夠自動記低最後伺服器嘅 host/port，
//   v2 改用 Config 手動填（見 Config.h 嘅 lastServerHost / lastServerPort）。
// - ClientNetworkHandler::onDisconnect、ClientInstance::flagDisconnectionAndNotify：
//   BedrockTools 搜尋 0 結果，所以 Android 攞唔到真正嘅 DisconnectFailReason，
//   v2 只可以話 Unknown。
// ---------------------------------------------------------------------------

} // namespace fastreconnect::signatures
