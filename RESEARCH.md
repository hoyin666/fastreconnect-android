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

## 7. v2.1：v2 實測失敗嘅根本原因（2026-12-19）

### 實測結果
用戶 Logcat（2026-12-19 07:30 HKT，Minecraft 1.26.70.3，Build #16 commit `3aad355`）：
- Mod 已載入，v2，`delay=5s maxAttempts=20 target=<not configured>:19132`
- `FastReconnect: ClientInstanceGetLocalPlayer signature not found, hooks disabled (mod still loaded)`
- `FastReconnect Android running without hooks`
- 冇出現 `ClientInstanceUpdate signature not found`——update 嗰條 resolve 到。

### 根本原因：抄漏一個 `?`，唔係遊戲版本問題
用程式逐個 token 對返 BedrockTools 原檔（`QYCottage/BedrockTools`，
`src/sdk/memory/Signatures.cpp`，commit `590e49e76baca84b993c681a6ce2b55f7b777ed9`）：
- v2 嘅 `ClientInstanceGetLocalPlayer` pattern 得 **127 個 token**，原檔係 **128 個**。
- 唯一差別：原檔第 65 個 token（index 64）係一個 `?`，喺 `52` 後面嗰組
  （原檔 8 個 `?` 先到 `E0 03 1F AA`，v2 得 7 個）。之後所有固定 byte
  全部錯位一個 byte，`resolveSignature` 永遠返 0，無論遊戲係邊個版本。
- `ClientInstanceUpdate` 嗰條對過係逐字相同（24 個 token），所以佢 resolve 到，
  同實測 log 一致。
- 驗證方法：將 v2.1 `Signatures.h` 入面兩條 pattern 用 C++ 字串串接規則
  還原，再同原檔逐個 token 比對，兩條都係逐字相同（GetLocalPlayer 128、
  Update 24，長度 % 4 == 0）。v2 舊檔做同一個檢查，GetLocalPlayer 係 127，
  唔 match——呢個就係 control，證明檢查方法本身有效。

### 逐版對照：條 pattern 喺 26.70 → 26.71 之間有冇改過
對返 `Signatures.cpp` 五個 commit（全部經 GitHub connector 唯讀工具讀返）：
- `6994a1f`「feat: add support for 26.70」（2026-12-09）
- `16c0191`（1.5.16，2026-12-09）
- `4e44324`（2026-12-11，26.71 之前）
- `80e0a57`「feat: add support for 26.71」（2026-12-18）
- `590e49e`（1.5.18，2026-12-18）
- `ClientInstanceGetLocalPlayer` 條 pattern 五個版本**完全一樣**。
  所以「1.5.18 轉咗去 26.71，pattern 唔啱 26.70.3」呢個假設係錯嘅，
  RESEARCH.md 第 6 節第 3 點嗰個擔心可以收回。
- `ClientInstanceUpdate` 嗰條喺 `4e44324` 嗰陣由長版
  （`"? ? ? FC ? ? ? A9 … ? ? ? D1 59 D0 3B D5 …"`）改做而家嘅短版
  （`"59 D0 3B D5 ? ? ? 52 …"`，adjustment -36）；v2 用嘅係改咗之後嘅短版，
  同實測「update resolve 到」一致。
- 截至 2026-12-19，BedrockTools main 嘅最新 commit 仍然係 `590e49e`，
  冇更新版 pattern 可以跟。

### 點解 Preloader 返 0，而唔係 match 錯位
- Preloader 0.2.2 `src/pl/memory/Signature.cpp`：`resolveSignature` 係
  anchor-based 全文掃描，`matchesPatternAt` 要所有固定 byte 逐個對上，
  有一個 byte 錯位就唔 match；搵唔到返 0，唔會返一個錯嘅地址。
  所以 v2 嗰陣返 0 係預期之內，唔係 Preloader bug。
- BedrockTools 自己嘅 scanner（`src/sdk/memory/Signatures.cpp` 嘅 `Scan`）
  做法唔同：只掃 PT_LOAD + PF_X|PF_R 段，用第一個完全固定嘅 4-byte word
  做 anchor，而且**一個 pattern match 多過一次就會當 duplicate、返 0**。
  呢個分別喺今次唔係原因，但係將來如果 Preloader 搵到、BedrockTools 搵唔到
  （或者相反），要先諗呢個分別。

### v2.1 改咗咩
- `src/mod/Signatures.h`：補返嗰個 `?`（淨係呢一個 token），加咗上面呢段註解。
- `CMakeLists.txt`：`MOD_VERSION` 0.2.0 → 0.2.1。
- `README.md` / `RESEARCH.md`：講清楚 v2.1 係乜、點解改、點樣測試。
- 其他檔案同 v2 逐字相同（`diff -r starter-v2 starter-v2.1` 只有
  `Signatures.h`、`CMakeLists.txt`、`README.md`、`RESEARCH.md` 四個檔唔同，
  其中 Code 層面只有 `Signatures.h` 一個 token）。

### 查過、但 v2.1 冇用嘅替代方法（留返做後備）
全部有來源，唔係估出嚟；唔用嘅原因係：而家已經搵到真正原因，唔需要
一次過加多幾個未測試嘅變數，否則下次測試結果會分唔清邊個方法生效。
1. **`ClientInstance::getRegion()`**（BedrockTools `Signatures.cpp`，590e49e，
   76 個 token）：同 GetLocalPlayer 頭 71 個 token 完全相同，第 72 個起
   分叉（`B4 ? ? ? F9` vs `E0 03 1F AA …`）。如果 GetLocalPlayer 喺
   1.26.70.3 嘅失敗位係喺第 72 個 token 之後，GetRegion 有機會 match 到；
   如果失敗位喺頭 71 個，佢都會失敗。`region()` 返 `BlockSource*`，
   BedrockTools `lightoverlay.cpp` 喺世界入面先會用佢，但係未有來源證明
   佢喺主畫面 / 斷線畫面一定返 null，所以唔可以直接當 in-world 判斷。
2. **`ClientInstance::mLevelRenderer` field，offset `0x1D0`**
   （BedrockTools `include/bedrocktools/sdk/offsets/Core.hpp`，590e49e；
   由 `6994a1f` 加 26.70 支援嗰陣到而家完全冇改過）。
   `ClientInstance.hpp`：`levelRenderer()` 就係直接讀呢個 offset 嘅指標，
   唔使任何 signature。LevelRenderer 係每個世界嘅渲染物件，主畫面
   理論上應該係 null，但係未有來源證明佢喺離開世界嗰刻即刻變 null
   （有機會滯留），所以用佢做唯一判斷有機會漏咗斷線（偵測唔到，
   唔係誤連，方向係安全嗰邊，但係會令測試唔準）。
3. **vtable patching `ClientInstance::update`**
   （BedrockTools `src/core/GameHooks.cpp` `hookClientUpdate()`，590e49e）：
   用 `ClientInstanceVtableAddress` pattern 搵 vtable，再用
   `UpdateSlot = 11`（`Core.hpp`，`4e44324` 之後先加，之前冇呢個常數）
   換走 slot。BedrockTools 對 update 偏好呢個做法，signature hook 係後備。
   v2 / v2.1 用 inline hook（Preloader `HookHandle`，文件標準做法）。
   如果 v2.1 出 `hook installed` 但係入世界之後完全冇斷線偵測 log，
   先至值得試轉 vtable——而家未有證據話 inline hook 唔得，唔好預先轉。
4. **GitHub 全站 code search `ClientInstanceGetLocalPlayer`**：85 個結果，
   全部都係 BedrockTools 本身同我哋自己個 Repo（fork / copy），
   冇第二個獨立來源有唔同嘅 pattern。所以「搵另一條已驗證 pattern」
   呢條路係死路——唯一已驗證嘅 pattern 就係 BedrockTools 呢條，
   而家 v2.1 已經係逐字相同。

### 如果 v2.1 仲係失敗，應該點做
- 如果仲係 `ClientInstanceGetLocalPlayer signature not found`：
  即係條 pattern 真係唔啱 1.26.70.3（例如 1.26.70.3 呢個 patch 版改咗
  呢個函數嘅中段）。下一步係上面第 1 / 2 項後備：先試 GetRegion
  （76 token，短啲，失敗位可能喺佢範圍之外），再試 mLevelRenderer field
  （0x1D0，唔使 signature），兩個都加埋詳細 log，睇邊個喺
  1.26.70.3 準。唔好估新 pattern。
- 如果出 `ClientInstanceUpdate hook installed` 但係入世界 / 斷線之後
  完全冇後續 log：即係 inline hook 截唔到經 vtable 叫嘅 update，
  試上面第 3 項 vtable patching。
- 如果出 `hook installed` 又出到 `would reconnect to … (TODO-CONNECT)`：
  v2.1 成功，成條 pipeline 通咗，剩低嘅就係 v3 嘅
  `connectToThirdPartyServer`（要用 Ghidra / IDA 對 `libminecraftpe.so`
  先搵到，手機做唔到）。

### Build 預期
- 應該過：Code 層面淨係改咗一個 pattern 字串入面一個 `?`，
  冇改任何 API 呼叫、冇改結構；CMake 淨係改版本號。
  唯一變數同 v2 一樣：`build.yml` 已經係 `setup-android@v4`，
  Push 嗰陣唔好經 API 改 workflow 檔（Repo 上面已經係 v4，唔使改）。
