# FastReconnect Android v2 — 研究筆記

寫 v2 嗰陣對返嘅每一個來源，同埋未解決嘅不確定位。
全部聲稱「已驗證」嘅嘢，下面都有檔案路徑 / commit / 行數級數嘅出處；
「搵唔到」嘅嘢都係用 GitHub code search 逐個查過 0 結果，唔係憑印象。

## 1. Windows 版 FastReconnect 點做（seetch/FastReconnect）

Repo：https://github.com/seetch/FastReconnect
Commit：`787dd0c7fc0ea5f70cf810811018076cc3c5a2df`（main，經 GitHub connector 讀返）

- `src/mod/Config.h`：預設 `delaySeconds 3.0`、`maxAttempts 5`、
  `reconnectOnKick true`（Android v1/v2 用 5.0 / 20，唔同，係刻意嘅）。
- `src/mod/ReconnectManager.cpp`：
  - `onConnectionInfoSet(GameConnectionInfo)` 記低最後連線；
    `onDisconnect` 嗰陣如果未記低，就用 `client.getGameConnectionInfo()` 補。
  - `onStartJoin(isJoiningLocalServer, serverName)`：唔係本地先記 server 名，
    同時清 `mHandlingDisconnect / mReconnectActive / mLeaveRequested`。
  - `onJoinedLevel()`：`mAttempts = 0`。
  - `shouldReconnect()`：冇 reason → true；
    `InternalUserLeaveGameAttempted`、`InternalNoFailOccurred`、
    `VersionMismatch`、`EditionVersionMismatch`、`EditionMismatch`、
    `OutdatedServer`、`OutdatedClient`、`NotAllowed`、`NotAuthenticated`、
    `MultiplayerDisabled`、`CrossPlatformDisabled`、`NoPremiumPlatform` → false；
    `Kicked`、`KickedForExploit`、`KickedForIdle` → 睇 `reconnectOnKick`；
    其他 → true。
  - `isReconnectableConnection()`：只接受 `ConnectionType::IPv4 / IPv6 / UnknownIP`。
  - `tryConnect()`：`kReadinessChecks = 40`，每次唔 ready 就 +500ms 再試。
    畫面名有 "disconnect" → 有 `mDisconnectScreen` 就叫
    `_processLeaveScreen()`，冇就叫 `setLeaveGameInProgressAsReadyToContinue()`，
    然後等下一次；`!isLeaveGameDone() || !isReadyToReconnect()` → 等下一次；
    ready 先叫 `mClient->connectToThirdPartyServer(host, port)`，
    host/port 嚟自 `mLastConnection->mHostIpAddress / mPort`。
  - Resource pack 偵測：`onDisconnectScreenOpened` 用
    `ScreenController::bindBool(StringHash("#fastreconnect_marker"), ...)`；
    偵測到就唔自動重連，等用家撳 resource pack 加嘅 Reconnect 掣
    （`onScreenButtonEvent` 檢查 `button.properties->has("#fastreconnect")`）。
- `src/mod/ClientInstanceHooks.cpp`（全部用 `LL_TYPE_INSTANCE_HOOK`）：
  - `ClientInstance::$setGameConnectionInfo` → `onConnectionInfoSet`
  - `ClientNetworkHandler::$onDisconnect(reason, stage, messageFromServer, ...)` → `onDisconnect`
  - `ClientInstance::$flagDisconnectionAndNotify(reason)` → `onDisconnect`
  - `ClientInstance::$flagDisconnectionAndNotifyWithParams(params)` → `onDisconnect`
  - `ClientInstance::$update(bool isInitFinished) -> bool` → `origin()` 先，再 `onClientUpdate`
  - `DisconnectScreenController::$onOpen` / `$dtor` → 記低 / 清除 disconnect screen
  - `ScreenController::_handleButtonEvent` → Reconnect 掣
- `src/mod/FastReconnectMod.cpp`：`enable()` 註冊 hooks + 兩個 LeviLamina event
  listener：`ClientStartJoinLevelEvent` → `onStartJoin`，
  `ClientJoinLevelEvent` → `onJoinedLevel`。

## 2. Android 1.26.70 搵到嘅嘢（BedrockTools 1.5.18）

Repo：https://github.com/QYCottage/BedrockTools
Commit：`590e49e76baca84b993c681a6ce2b55f7b777ed9`（main，2026-12-18，Version 1.5.18）
第三方發佈站註明 1.5.15 / 1.5.16 係為 Minecraft 26.70 而建
（9minecraft：「built for Minecraft Bedrock 26.70」；
for-minecraft.com：「Minecraft Bedrock 26.70 support」）；
1.5.18 係同一條線之後嘅版本，但係下面兩條 pattern 喺 1.5.15→1.5.18
之間有冇改過，冇逐個版本對過，係未驗證位。

- `include/bedrocktools/memory/Signatures.hpp`：`SignatureId` 有
  `ClientInstanceUpdate`、`ClientInstanceGetLocalPlayer`、
  `ClientInstanceGetPacketSender`、`ClientInstanceGetRegion`、
  `ClientInstanceGetMinecraftGame`、`ClientInstanceGetGuiScale`、
  `ClientInstanceVtableAddress`、`ScreenViewRender` 等。
- `src/sdk/memory/Signatures.cpp`（逐字抄入 `src/mod/Signatures.h`）：
  - `ClientInstanceUpdate`：
    `"59 D0 3B D5 ? ? ? 52 F5 03 02 2A 28 17 40 F9 F4 03 01 2A F3 03 00 AA"`，adjustment `-36`
  - `ClientInstanceGetLocalPlayer`：
    `"? ? ? D1 ? ? ? A9 ? ? ? F9 ? ? ? 91 53 D0 3B D5 E8 03 00 AA ? ? ? 91 ? ? ? F9 ? ? ? 91 ? ? ? F8 ? ? ? ? ? ? ? 91 ? ? ? ? ? ? ? 36 ? ? ? 91 ? ? ? 52 ? ? ? ? ? ? ? ? E0 03 1F AA ? ? ? F9 ? ? ? F8 1F 01 09 EB ? ? ? 54 ? ? ? A9 ? ? ? F9 ? ? ? 91 C0 03 5F D6 ? ? ? ? C0 03 5F D6 C0 03 5F D6 ? ? ? A9 ? ? ? F9"`，adjustment `0`
  - BedrockTools 自己嘅 scanner：`target = matchStart + adjustment`，
    並要求 `(start + target) % 4 == 0`。
- `src/core/GameHooks.cpp`：
  - `using ClientInstanceUpdateFn = bool(*)(void*, bool, bool);`
  - `clientUpdateDetour(void* clientInstance, bool first, bool second)`：
    先 `currentClientInstance.store(clientInstance)`，再叫 original，再發佈
    `ClientInstanceUpdateEvent`。
  - `hookSignature(id, detour, original)`：`resolve(id)` 返 0 就失敗；
    否則 `hooks::install(address, detour, original)`。
  - `hookClientUpdate()`：先試 vtable（`ClientInstanceVtableAddress`），
    唔得先試 signature hook——即係 BedrockTools 對 update 呢個函數
    偏好 vtable patching，v2 用 inline hook 係次選，係風險位（見下）。
- `src/core/memory/Hooks.hpp`：`install(target, detour, original, priority)` 就係
  `pl::memory::hook(target, detour, original, priority) != 0` 即失敗。
- `include/bedrocktools/sdk/client/ClientInstance.hpp`：個 wrapper 只有
  `region()`、`minecraftGame()`、`levelRenderer()`、`localPlayer()`、
  `packetSender()`——冇 connect、冇 getScreenName、冇 isLeaveGameDone。

## 3. BedrockTools 搵唔到嘅嘢（GitHub code search，全部 0 結果）

喺 `QYCottage/BedrockTools`（commit 590e49e）逐個查過：

| 搜尋字串 | 結果 |
|---|---|
| `connectToThirdPartyServer` | 0 |
| `getScreenName` | 0 |
| `isLeaveGameDone` | 0 |
| `isReadyToReconnect` | 0 |
| `DisconnectScreen` | 0 |
| `GameConnectionInfo` | 0 |
| `setGameConnectionInfo` | 0 |
| `ClientNetworkHandler` + `onDisconnect` | 0 |
| `flagDisconnectionAndNotify` | （未獨立查，見上：相關 disconnect hook 全部冇）|

另外，`connectToThirdPartyServer` 喺 Windows 嗰邊係存在嘅：
- LeviLamina API member list：
  https://levimc.org/LeviLamina/api/da/d66/classClientInstance-members.html
  有 `$connectToThirdPartyServer(::std::string const &ipAddress, int port)`。
- LiteLDev/mcapi-requests issue #394（BedLink 要求嘅 symbols，2026-12-06）：
  `?connectToThirdPartyServer@ClientInstance@@UEAAXAEBV?$basic_string@DU?$char_traits@D@std@@V?$allocator@D@2@@std@@H@Z`
  （Windows MSVC mangled 名，virtual function）。
  但係 Android 嘅 vtable slot 係幾多、pattern 係咩，冇已發佈來源。

## 4. Preloader SDK 0.2.2 嘅 Hook / Signature 用法

Repo：https://github.com/LiteLDev/preloader-android，ref `0.2.2`
（Header SHA：Signature.hpp `bbbfdc90`、Hook.hpp `1fb53020`；
Signature.cpp `22010e3c`）

- `include/pl/memory/Signature.hpp`：
  `PL_EXPORT uintptr_t resolveSignature(std::string_view signature, std::string_view moduleName);`
  `PL_EXPORT std::unordered_map<std::string, uintptr_t> resolveSignatures(std::span<const std::string> signatures, std::string_view moduleName);`
- `src/pl/memory/Signature.cpp`（0.2.2）：
  - pattern 格式：空白分隔嘅 token，`?` / `??` 係 wildcard，
    2 位 hex token，nibble wildcard 都得（例：`?F`）。
  - `scanCompiledPatterns`：`found = region.start + candidateOffset`，
    `candidateOffset = anchorOffset - anchorIndex`，即係回傳 match 嘅第一個 byte；
    第一個 match 就停，搵唔到返 0。
  - 如果個 string 本身係 exported symbol 名，會先試 `dlsym`——
    遊戲函數唔係 exported，呢條路幫唔到手。
  - 冇 4-byte 對齊檢查（BedrockTools 自己嘅 scanner 先有）。
- `include/pl/memory/Hook.hpp`：
  `PL_EXPORT int hook(FuncPtr target, FuncPtr detour, FuncPtr *originalFunc, HookPriority priority = Normal);`
  返 0 成功、-1 失敗；`unhook(target, detour)`；`HookHandle` RAII，
  構造函數即刻裝，`installed()` 檢查，`reset()` 拆。
  `HookPriority`：Highest 0 / High 100 / Normal 200 / Low 300 / Lowest 400，
  數字越細越早行。
- LeviMC 文件 https://levimc.org/LeviLamina/developer_guides/android/api/hook/ ：
  detour 簽名要同目標一模一樣；detour 入面唔可以直接叫 target 地址
  （會遞迴），要叫 original；唔好喺 target 模組未有地址之前裝 Hook。
  文件入面嘅 `HookHandle` 例子（`UpdateFn` + `reinterpret_cast<void**>(&mOriginalUpdate)`）
  就係 v2 `ReconnectHooks` 照跟嘅寫法。

## 5. v2 用咗咩、冇用咩（對照表）

| Windows 做法 | Android v2 | 依據 |
|---|---|---|
| `setGameConnectionInfo` 記伺服器 | ❌ 改用 Config 手動填 `lastServerHost/Port` | BedrockTools 搜尋 0 結果 |
| `ClientNetworkHandler::onDisconnect` 攞 reason | ❌ 用 `localPlayer` null 轉換當斷線，reason 永遠 Unknown | BedrockTools 搜尋 0 結果 |
| `ClientInstance::$update(bool) -> bool` | ✅ `bool (void*, bool, bool)`（兩個 bool，唔同 Windows） | BedrockTools GameHooks.cpp |
| `ClientJoinLevelEvent` 歸零 attempts | ✅ `localPlayer` 由 null 變 non-null 當入咗世界 | BedrockTools wrapper 用法 |
| 40 次 x 500ms readiness loop | ⚠️ 骨架留咗（`kReadinessChecks` / `kReadinessInterval`），但 v2 唔跑 40 次——因為終端 call 未有，跑 40 次只會洗 log | Windows ReconnectManager.cpp |
| 熄 disconnect 畫面 `_processLeaveScreen` | ❌ 未有 | BedrockTools 搜尋 0 結果 |
| `isLeaveGameDone / isReadyToReconnect` | ❌ 未有 | BedrockTools 搜尋 0 結果 |
| `connectToThirdPartyServer(host, port)` | ❌ `kConnectFunctionAvailable = false`，log 一次就停 | 見第 3 節 |
| Resource pack Reconnect 掣 | ❌ 未有（要 `ScreenController::_handleButtonEvent` hook，Android 未搵到） | BedrockTools 搜尋 0 結果 |

## 6. 未解決嘅不確定位（Push 之前一定要知）

1. **兩條 pattern 喺 1.26.70.3 係咪唯一匹配，未驗證。**
   我哋冇 `libminecraftpe.so` 喺手，冇跑過 scan。
   如果 `resolveSignature` 返 0 或者 match 錯位，Hook 唔會裝，
   log 會講明，個 Mod 照載入。唔好喺未睇 log 之前改 pattern。
2. **ClientInstanceUpdate 用 inline hook 定 vtable patching。**
   BedrockTools 對呢個函數偏好 vtable patching（`hookClientUpdate()`），
   signature hook 係後備。v2 用 inline hook（`pl::memory::hook`），
   係文件寫明嘅標準做法，但係如果喺 1.26.70.3 上面 inline hook 截唔到
   經 vtable 叫嘅 update，就要轉跟 BedrockTools 嘅 vtable 做法。
   驗證方法：睇 log 有冇 `hook installed`，再睇入世界之後有冇
   斷線偵測嘅 log。
3. **Pattern 喺 1.5.15→1.5.18 之間有冇改過，未逐版對。**
   1.5.15 / 1.5.16 先係註明 26.70 嘅版本；家下用嘅係 1.5.18 main 嘅 pattern。
   如果 1.5.18 已經轉去 1.26.71，條 pattern 有機會唔啱 1.26.70.3。
   驗證方法同第 1 點。
4. **自己離開 vs 被 kick、伺服器世界 vs 本地世界，分唔到。**
   v2 唔會誤連（因為冇連線 call），但係 v3 補連線之前一定要解決，
   否則會喺唔應該連嗰陣自動連。
5. **Build 預期**：CMake / C++ 層面應該過——全部 API 都對返 0.2.2
   嘅 header，冇估過名；`Config` 新加兩個 field 沿用 v1 已驗證嘅
   `pl::config::defaultJson / schema` 機制。
   唯一已知嘅 Build 變數：`src/config_generator.cpp` 係 Template 原本嘅檔，
   編 Config 嗰陣會編埋新加嘅 field——v1 嗰陣已經係咁行，唔係新風險。
   （`build.yml` 已經係 `setup-android@v4`，唔好倒退返 v3，否則重演 Build #11。）
