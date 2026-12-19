#pragma once

// v3 嘅 Signature（Minecraft 1.26.60.4，libminecraftpe.so，ARM64）。
//
// 來源（全部對返原檔，唔係估出嚟）：
// - BedrockTools v1.5.13，commit cc577aa0c1（QYCottage/BedrockTools，
//   2026-11-30），levimod.json 寫明 minecraft_versions ["1.26.6X.X"]，
//   即係 1.26.60 呢條線。同一版 pattern 喺 v1.5.14（4dfcc1aafc）
//   同 v1.5.15（6994a1f161，"feat: add support for 26.70"）入面
//   亦都一樣——下面兩條 pattern 就係逐字抄自呢個檔案
//   src/sdk/memory/Signatures.cpp。
// - 點解唔用 v1.5.18（590e49e）嗰兩條：嗰兩條係 1.26.70 / 1.26.71
//   嗰陣嘅版本，用程式逐個 token 對過，喺 1.26.60 嗰邊係唔同嘅：
//   - ClientInstanceUpdate：1.5.18 係 24 個 token 嘅短版，
//     頭 12 個 token（59 D0 3B D5 ? ? ? 52 F5 03 02 2A）係 1.26.60
//     長版嘅尾段，啱；但係尾 12 個 token
//    （28 17 40 F9 F4 03 01 2A F3 03 00 AA）喺 1.26.60 嗰邊
//     冇出現過，唔知 1.26.60.4 嗰 12 個 byte 係咩，唔可以用。
//   - ClientInstanceGetLocalPlayer：1.5.18 係 128 個 token，
//     頭 116 個 token 同 1.26.60 版逐字相同（0 個差異）；
//     尾 12 個 token（C0 03 5F D6 ? ? ? A9 ? ? ? F9）係
//     6994a1f161（加 26.70 支援）嗰陣先加嘅，1.26.60 嗰邊冇，
//     唔可以用。
//   所以 v3 用返 1.26.60 嗰陣嘅 pattern，先至係「驗證過」。
//   詳情見 RESEARCH.md 新加嗰節（2026-12-19，轉 1.26.60.4）。
//
// 調整值（adjustment）點嚟：
// - 1.5.13 嗰陣嘅 SignatureDefinition 得 {id, pattern}，冇 adjustment
//   呢個欄位；resolveAll() 直接將 pattern match 嘅第一個 byte 當做
//   地址，GameHooks.cpp 嘅 hookSignature() 就喺嗰個地址裝 hook——
//   即係話，1.26.60 嗰陣兩條 pattern 嘅 adjustment 都係 0，
//   matchStart 就係 function 入口。
// - 呢個同 1.5.18 嘅短版係一致嘅：1.5.18 嘅 Signatures.cpp 第 41 行
//   寫明 Update 短版嘅 adjustment 係 -36，而短版嘅第一個 token
//   "59" 喺長版入面係第 37 個 token（index 36），即係話
//   短版 matchStart = 長版 matchStart + 36，
//   入口 = 短版 matchStart - 36 = 長版 matchStart。兩邊計出嚟
//   係同一個入口，唔係兩套唔同嘅數字。
// - pl::memory::resolveSignature（Preloader 0.2.2，
//   src/pl/memory/Signature.cpp）回傳嘅係 match 嘅第一個 byte
//   （scanCompiledPatterns：found = region.start + candidateOffset，
//   candidateOffset = anchorOffset - anchorIndex），
//   同 BedrockTools 嘅 matchStart 係同一個意思。
//   另外 BedrockTools 要求 (start + target) % 4 == 0，我哋照跟。

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace fastreconnect::signatures {

// 遊戲主 .so，Preloader 0.2.2 嘅 resolveSignature 就係用呢個名去 dlopen。
inline constexpr std::string_view kModuleName = "libminecraftpe.so";

// ClientInstance::update — BedrockTools 叫佢 ClientInstanceUpdate。
// 函數類型（BedrockTools src/core/GameHooks.cpp，v1.5.13 / v1.5.18 都係）：
//   using ClientInstanceUpdateFn = bool (*)(void*, bool, bool);
// 注意：Windows 版 FastReconnect 嘅 ClientInstance::$update 只得一個 bool
// 參數，Android 呢個有兩個 bool，唔可以直接照抄 Windows 嗰個簽名。
// Pattern 係 1.26.60 版嘅 48 個 token 長版（見上面來源），
// adjustment 係 0——matchStart 就係 function 入口（1.5.13 嗰陣
// resolveAll() 冇 adjustment，直接用 matchStart 裝 hook）。
// 唔好用 1.5.18 嘅 24 個 token 短版：佢尾 12 個 token 喺 1.26.60
// 嗰邊冇出現過，喺 1.26.60.4 有機會 match 唔到。
inline constexpr std::string_view kClientInstanceUpdatePattern =
    "? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? 91 "
    "? ? ? D1 59 D0 3B D5 ? ? ? 52 F5 03 02 2A";
inline constexpr std::ptrdiff_t kClientInstanceUpdateAdjustment = 0;

// ClientInstance::getLocalPlayer — BedrockTools 叫佢 ClientInstanceGetLocalPlayer。
// 函數類型（BedrockTools include/bedrocktools/sdk/client/ClientInstance.hpp）：
//   Player* (*)(ClientInstance*)；入咗世界就返 non-null，喺 Menu / 斷線畫面返 null。
// Pattern 係 1.26.60 版嘅 116 個 token（BedrockTools v1.5.13，見上面來源），
// adjustment 係 0，matchStart 就係入口。
// 唔好用 1.5.18 嘅 128 個 token 版：頭 116 個 token 雖然同呢條逐字相同，
// 但係尾 12 個 token（C0 03 5F D6 ? ? ? A9 ? ? ? F9）係加 26.70 支援嗰陣
// 先加嘅，喺 1.26.60.4 有機會 match 唔到。
// （舊筆記：v2 抄 1.5.18 嗰條 pattern 嗰陣漏咗一個 "?"，令成條 pattern
// 錯位；v2.1 已用程式逐個 token 對返原檔修好。嗰次係抄寫錯，唔係版本問題。）
inline constexpr std::string_view kClientInstanceGetLocalPlayerPattern =
    "? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? 91 53 D0 3B D5 E8 03 00 AA ? ? ? 91 ? ? ? "
    "F9 ? ? ? 91 ? ? ? F8 ? ? ? ? ? ? ? 91 ? ? ? ? ? ? ? 36 ? ? ? 91 ? ? ? 52 ? "
    "? ? ? ? ? ? ? E0 03 1F AA ? ? ? F9 ? ? ? F8 1F 01 09 EB ? ? ? 54 ? ? ? A9 ? ? "
    "? F9 ? ? ? 91 C0 03 5F D6 ? ? ? ? C0 03 5F D6";
inline constexpr std::ptrdiff_t kClientInstanceGetLocalPlayerAdjustment = 0;

// ---------------------------------------------------------------------------
// v3 已經搵到嘅嘢（唔再係「搵唔到」，改由 BeDD anchors 提供，見 Anchors.h）：
// - ClientInstance::connectToThirdPartyServer：BeDD（LiteLDev/BeDD，
//   android/GameAnchors.cpp）由 1.26.60.4 嘅 libminecraftpe.so 結構分析解出嚟：
//   先搵 _startExternalNetworkWorld 嘅 vtable slot，再搵唯一一個用 BLR 經
//   嗰個 slot 間接呼叫嘅 ClientInstance 虛函數。地址經 anchors.json 傳入，
//   唔會寫死喺 code 入面。
// - ClientInstance::getTopScreenName、isLeaveGameDone、isInGame、
//   requestLeaveGame：同樣由 BeDD 解出嚟（分別用 "pause_screen" xref 鏈、
//   Level::isLeaveGameDone forwarder 結構、描述字串 xref 認出嚟）。
// - 呼叫方式對返 BeDD android/BeddGameOps.cpp 嘅 join op：
//   connectToThirdPartyServer(ci, &mcHost, port)，其中 mcHost 係 24-byte
//   libc++ std::string（見 McString.h）；requestLeaveGame(ci, true, false)。
//
// 仍然搵唔到嘅嘢（唔好估，唔好硬寫）：
// - ClientInstance::isReadyToReconnect、
//   setLeaveGameInProgressAsReadyToContinue、DisconnectScreenController::
//   _processLeaveScreen：BeDD 冇呢幾個嘅 anchor，BedrockTools 搜尋亦係 0 結果。
//   v3 唔用佢哋：readiness 只用 isLeaveGameDone 做門檻；disconnect 畫面唔使
//   特登熄咗先連（BeDD 嘅 join op 都係直接叫 connect，唔先熄畫面）。
// - Social::GameConnectionInfo / ClientInstance::setGameConnectionInfo：
//   BedrockTools 搜尋 0 結果，所以 Android 唔能夠自動記低最後伺服器嘅 host/port，
//   v3 繼續用 Config 手動填（見 Config.h 嘅 lastServerHost / lastServerPort）。
// - ClientNetworkHandler::onDisconnect、ClientInstance::flagDisconnectionAndNotify：
//   BedrockTools 搜尋 0 結果，BeDD 亦冇呢兩個嘅 anchor，所以 Android 攞唔到
//   真正嘅 DisconnectFailReason，v3 用畫面名去分「自己離開」同「伺服器斷連」
//   （見 ReconnectManager.h 嘅 Phase::Deciding）。
// ---------------------------------------------------------------------------

} // namespace fastreconnect::signatures
