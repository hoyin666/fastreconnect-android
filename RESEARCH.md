# FastReconnect Android v3 — 研究筆記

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

---

# v3 新增（2026-12-19）

上面第 1–7 節係 v2 / v2.1 嘅研究，全部保留。下面係 v3 搵到嘅嘢。

## 8. 核心發現：BeDD 嘅 GameAnchors 可以解出全部 join 函數

Repo：https://github.com/LiteLDev/BeDD
（LiteLDev 官方測試工具，Bedrock Deep Dive；唔係第三方 mod）
檔案：`android/GameAnchors.cpp`、`android/GameAnchors.h`、
`android/BeddGameOps.cpp`、`android/BeddAndroidMod.cpp`、
`android/BeddRpc.cpp`（全部經 GitHub API 唯讀讀返，冇 clone 落嚟 build、
冇 copy 佢嘅 code 入 v3——v3 只係用佢公開咗嘅方法同函數簽名，
自己寫返個讀 JSON 嘅 loader）

### 8.1 方法：結構分析，唔係估數字

`resolveGameAnchors()`（`GameAnchors.cpp`）喺遊戲行緊嗰陣，
直接分析載入咗嘅 `libminecraftpe.so`：

1. **RTTI 主 vtable**：由 typeinfo 名（例如 `"14ClientInstance"`，
   即係 mangled 名 `14ClientInstance`）搵出每個類嘅主 vtable，
   再讀出成個 vtable 嘅 slot 清單。呢個係版本無關嘅做法——
   只要個二進制仲有 RTTI（Bedrock 一直都有），就搵得到。
2. **`connectToThirdPartyServer`**（第 3d 節）：先搵
   `_startExternalNetworkWorld` 嘅 slot（由 mangled 名
   `ZN14ClientInstance26_startExternalNetworkWorld` 喺 `.rodata`
   搵出嚟嘅 vtable 再 xref），再喺 ClientInstance vtable 入面
   搵**唯一一個**用 `LDR x?, [x0, #extVoff]; BLR` 經嗰個 slot
   間接呼叫嘅函數——嗰個就係 `connectToThirdPartyServer`。
   唔係數 header 嘅 virtual 函數次序，唔會受版本加減函數影響。
3. **`requestLeaveGame` / `requestLeaveGameAsync`**（第 3a / 3b 節）：
   由 `.rodata` 入面嘅描述字串搵 xref：
   `"requestLeaveGameAsync"`、
   `"virtual void ClientInstance::requestLeaveGame(bool, bool)"`。
   引用呢啲字串嘅函數，再對返佢喺 vtable 邊個 slot。
4. **`isLeaveGameDone`**（第 3c 節）：由 `Level::isLeaveGameDone`
   嘅 forwarder 結構認出嚟（一個 2 條指令嘅 forwarder，或者
   內聯咗、會 virtual-call `Level::isLeaveGameDone` 嘅細函數）。
5. **`getTopScreenName`**（第 4c 節）：由 `"pause_screen"` 字串嘅
   xref 鏈認出嚟（長、短兩個 caller，再抽出 `SceneStack` 嘅
   vtable offset，最後搵嗰個經 SceneStack 攞 top screen 名嘅函數）。
6. **`update`**（第 4a 節）：由 `"textures/ui/pointer"` 字串嘅 xref 認出嚟。
7. 全部結果都要**唯一**（expected 1 candidate / 1 slot），
   唔唯一就記入 `errors`，唔會估一個出嚟。

### 8.2 `canJoin` 嘅條件（`GameAnchors.cpp` 尾段）

```cpp
out.canJoin = out.canHookUpdate && out.isValidCodePtr(out.ciRequestLeaveGameVa)
           && out.isValidCodePtr(out.ciIsLeaveGameDoneVa)
           && out.isValidCodePtr(out.ciConnectToThirdPartyVa)
           && out.isValidCodePtr(out.ciGetTopScreenNameVa)
           && out.isValidCodePtr(out.ciIsInGameVa);
```

即係 BeDD 話 `canJoin=true` 嗰陣，上面五個函數嘅地址已經喺
真實二進制上面解咗出嚟、而且落喺 `.text` 範圍入面。
v3 嘅 `Anchors::loadFromFile` 要求 `canJoin=true`（如果份 JSON 有呢個欄位），
再加自己嘅檢查（版本、對齊、可執行映射、cross-check）。

### 8.3 數字點樣攞出嚟：`toJson()`（唔係 log）

- `GameAnchors::toJson()`（`GameAnchors.cpp` 第 6817 行起）輸出成份詳細 JSON，
  入面有（已逐個 key 核對）：
  - `join.connectToThirdPartyServer_slot` / `join.connectToThirdPartyServer_rva`
  - `join.requestLeaveGame_slot` / `join.requestLeaveGame_rva`
  - `join.isLeaveGameDone_slot` / `join.isLeaveGameDone_rva`
  - `join.startExternalNetWorld_slot` / `join.startExternalNetWorld_rva`
  - `world_slot.ciUpdate_slot` / `world_slot.ciUpdate_rva`
  - `world_slot.getLocalPlayer_slot` / `world_slot.getLocalPlayer_rva`
  - `world_slot.getTopScreenName_slot` / `world_slot.getTopScreenName_rva`
  - `world_slot.isInGame_slot` / `world_slot.isInGame_rva`
  - `world_slot.isShowingMenu_slot` / `world_slot.isShowingMenu_rva`
  - 仲有 `vtables.ClientInstance`（RVA）等。
  - RVA 係相對於 load bias 嘅 `"0x..."` 字串（`formatHexRva`）。
- `toSummaryJson()`（第 6793 行起）淨係得 boolean + errors，**冇數字**——
  所以齋睇 log 係攞唔到地址嘅。
- 攞詳細 JSON 嘅途徑：BeDD 嘅 WebSocket RPC
  （`BeddRpc.cpp` 第 801 行：`resp["anchors"] = state->callbacks.getAnchorsDetail()`，
  即係 `BeddGameOps::getAnchorsJson()` → `toJson()`；
  第 345 行嗰個係 summary，只有 boolean）。
  要有一個 WebSocket client 連去 BeDD 模組開嘅本地 port 先攞到。
- BeDD 模組開 Game 嗰陣 log 嗰行（`BeddAndroidMod.cpp` 第 1722 行起）
  淨係印 `join={}`、`errors={}` 等 boolean——用嚟確認 `canJoin` 係咪 true，
  唔係攞數字嘅途徑。
- 離線途徑：`GameAnchors.h` 有
  `resolveGameAnchorsFromFile(std::string const& elfPath)`
  （要定義 `BEDD_OFFLINE_ELF_LOADER` 先編譯到），
  可以喺電腦上面直接分析一個 `.so` 檔，唔使開 Game。
  但係 Repo 入面搵唔到現成嘅 CLI 會叫佢（GitHub code search
  `BEDD_OFFLINE_ELF_LOADER` 淨係得 `GameAnchors.h` / `.cpp` 兩個結果），
  要自己寫一個細嘅 host main 去叫佢先用得。

### 8.4 版本支援：1.26.70.3 係未測試範圍，唔係唔支援

- BeDD README 話支援 Minecraft Bedrock **1.26.10–1.26.60**，
  預設模組係 **1.26.60**。1.26.70.3 超出呢個範圍。
- 但係喺 `BeddAndroidMod.cpp` / `BeddGameOps.cpp` 入面搵唔到
  任何版本閘（搜尋 `26.60` / `26.70` / `mc_version` / `gameVersion` /
  `isSupported` 全部 0 結果）：個模組唔會因為版本唔啱而拒絕運行；
  anchor 解析器本身係結構分析，唔係寫死版本數字。
- 即係話：喺 1.26.70.3 上面跑 BeDD，結果只有兩個可能——
  `canJoin=true`（解得到，數字就係真憑實據）或者 `canJoin=false`
  加 `errors`（某個結構認唔到，唔會估）。兩個結果都係有用嘅答案，
  唔會靜靜哋俾錯數字。
- 風險位：如果 1.26.70 嘅某個結構改咗（例如
  `connectToThirdPartyServer` 唔再經 `_startExternalNetworkWorld`
  間接呼叫），第 3d 節會認唔到，`canJoin` 會係 false。
  呢個情況下一步係離線解析 + 手動對（見第 14 節），唔係估。

## 9. BeDD join op 嘅實際呼叫方式（v3 照跟）

檔案：`android/BeddGameOps.cpp`（經 GitHub API 唯讀讀返）

### 9.1 函數簽名（第 34–87 行）

```cpp
using CiBoolFn                    = bool (*)(void* ci);
using CiRequestLeaveGameFn        = void (*)(void* ci, bool switchScreen, bool b2);
using CiGetTopScreenNameFn        = McLibcxxString (*)(void* ci);
using CiConnectToThirdPartyServerFn = void (*)(void* ci, McLibcxxString const* host, int port);
```

- `connectToThirdPartyServer` 嘅 host 係**傳指標**（即係 `std::string const&`），
  唔係傳值。v3 嘅 `Anchors::ConnectToThirdPartyServerFn` 照跟呢個。
- `requestLeaveGame` 係 `(ci, bool, bool)`；BeDD 嘅 leave op 係咁叫：
  `requestLeaveGame(ci, true, false)`（第 1221 行）。

### 9.2 `McLibcxxString`（第 76–84 行）同 `buildConstMcString`（第 279 行起）

24-byte libc++ `std::string`，`static_assert(sizeof(...) == 24)`。
v3 嘅 `McString.h` 照呢個佈局寫（SSO ≤ 22 字元：`bytes[0] = size << 1`，
內容由 `bytes + 1` 開始；長字串：`words[0] = ((size + 16) & ~1) | 1`、
`words[1] = size`、`words[2] = 借用嘅 c_str()` 指標）。
目標 host 通常短過 22 字元（`mc.lincubby.com` 係 15 字元），行 SSO。

### 9.3 `callGetTopScreenName`（第 229 行起）

- 以值回傳 `McLibcxxString`；SSO 嗰陣 `(words[0] & 1) == 0`，
  長度 `(words[0] & 0xFF) >> 1`，內容 `words + 1`；
  長字串嗰陣 `words[1]` 係長度、`words[2]` 係指標，copy 之後用
  `libminecraftpe.so` 嘅 operator delete（`_ZdlPv`，dlsym 搵，
  搵唔到就用 `std::free`）free 返。v3 嘅 `readReturnedMcString` 照跟。
- 畫面名通常短過 22 字元（`"disconnect_screen"` 係 17 字元），行 SSO。

### 9.4 connect 嗰下係點叫（第 1234–1236 行）

```cpp
McLibcxxString mcHost;
buildConstMcString(host, mcHost);
reinterpret_cast<CiConnectToThirdPartyServerFn>(a.ciConnectToThirdPartyVa)(ci, &mcHost, port);
```

- 直接用**絕對地址**（`ciConnectToThirdPartyVa`）叫，唔係經 vtable slot。
  v3 照跟：`Anchors` 計出絕對地址就直接 call，唔使理 slot 係幾多。
  （slot 數字只係寫入 log 做參考。）
- 唔會先熄 disconnect 畫面，唔會 check `isReadyToReconnect`——
  BeDD 嘅 join op 根本冇呢兩個步驟。Windows 版有，
  但係 BeDD 證明咗唔做呢兩步都連得到（佢嘅 join op 就係咁設計）。
  v3 照 BeDD 嘅做法：只用 `isLeaveGameDone` 做 readiness 門檻。

### 9.5 一定要喺 game thread 叫（`runOnGameThread`，第 752 行起）

BeDD 將 join op 排入一個 task queue，由 `ClientInstance::update`
嘅 hook 喺 game thread 執行。v3 嘅 `tryConnect()` 已經係喺
update detour 入面發生，即係 game thread，符合呢個要求。
**唔可以**喺另外開嘅 thread / timer thread 直接叫 connect。

### 9.6 `isLoadingScreenName`（第 260 行起）

BeDD 用嚟判斷畫面係咪 loading 畫面嘅 token：
`loading`、`splash`、`cubemap`、`progress_screen`、`screen_loading`、
`world_loading`（轉小寫之後 substring 比對）。
v3 嘅 `ReconnectManager::isLoadingScreen` 用同一組 token。

## 10. vtable slot 矛盾嘅結論：唔使解決，因為唔用 header 數字

v2 研究嗰陣發現嘅矛盾（見對話摘要）：
- BedrockTools `Core.hpp` 話 `ClientInstance::UpdateSlot = 11`，
  而 LeviLamina 主分支（2026-12-01）`IClientInstance.h` 數出嚟
  `update` 係第 23 個，`connectToThirdPartyServer` 第 327 個。
- 兩個來源都唔可以直接信：BedrockTools 嗰個可能唔係 `IClientInstance`
  嘅主 vtable；LeviLamina 主分支可能唔對應 1.26.70。

v3 嘅結論：**呢個矛盾唔使解決**，因為 BeDD 嘅方法完全唔依賴
header 數出嚟嘅 slot——佢係由二進制本身嘅結構解出嚟。
BeDD 解出嚟嘅 `ciUpdateSlot` 本身就會話俾我哋知真相：
- 如果係 11，即係 BedrockTools 啱，LeviLamina 主分支唔對應 1.26.70；
- 如果係 23，即係 BedrockTools 嗰個 vtable 唔係主 vtable。
無論邊個答案，v3 都唔會用 header 數字去 call 任何嘢。
唯一仲要記住嘅係：**唔好將 LeviLamina header 數出嚟嘅 327
當做 `connectToThirdPartyServer` 嘅 slot**——嗰個數字未經證實，
v3 亦唔會用佢（v3 用絕對地址，唔用 slot）。

## 11. 自己離開 vs 伺服器斷連：收窄範圍後嘅決定

用戶 2026-12-19 收窄咗 v3 嘅分辨範圍：**只分「自己離開」同「伺服器斷連」**。
其他分辨（例如本地世界 vs 伺服器世界）唔係今次重點，
唔好為咗佢哋拖慢或者加複雜嘢。

### 11.1 決定咗嘅方法：畫面名（Deciding 階段）

- 斷線之後（`localPlayer` 由 non-null 變 null），唔即刻決定：
  每 tick 讀 `getTopScreenName`，最多等 1 秒。
- 畫面名有 `"disconnect"`（case-insensitive substring）→ 伺服器斷連
  （被 kick / timeout / 伺服器重開）→ 排程重連。
- 畫面名係實畫面但係唔係 disconnect（例如 `start_screen` /
  `play_screen`）→ 自己離開 / 玩完本地世界 → 唔重連。
- 1 秒內都讀唔到實畫面（loading 畫面 / 讀唔到）→ 唔重連（fail closed）。
- 呢個方法順便處理埋本地世界退出嗰個情況（退出本地世界唔會出
  disconnect 畫面），雖然佢唔係今次範圍——因為唔使額外 code，
  唔會拖慢或者加複雜嘢，所以照用；README 已經寫明呢點。

### 11.2 點解唔用 `requestLeaveGame` hook 做決定

- v3 有裝一個 log-only 嘅 `requestLeaveGame` hook，但係 v3.0 唔用佢嚟決定。
- 原因：**未驗證伺服器斷線嗰陣遊戲內部會唔會都行經 `requestLeaveGame`**。
  如果會，呢個訊號就分唔到「自己離開」同「伺服器斷連」，
  用咗佢反而會漏咗應該重連嘅情況。
- 實測驗證方法（README 第 5 步）：對比手動離開同伺服器斷線兩種情況嘅 log，
  睇 `requestLeaveGame called` 喺邊種情況出現。
  如果只係喺手動離開嗰陣出現，v3.1 可以用佢做第二重訊號；
  如果兩種情況都有，就唔可以用。

### 11.3 點解唔用 `DisconnectFailReason`

- Windows 版靠 Hook `ClientNetworkHandler::onDisconnect` /
  `ClientInstance::flagDisconnectionAndNotify` 攞 reason，
  再用 `InternalUserLeaveGameAttempted` 嚟分自己離開。
- Android 呢邊：BedrockTools 成個 repo 搜尋 `onDisconnect` /
  `flagDisconnectionAndNotify` 係 0 結果（得 `ClientNetworkHandlerHandleSetTitle` /
  `ClientNetworkHandlerHandleText`）；BeDD 嘅 anchors 亦冇呢兩個函數
  （`GameAnchors.h` 嘅 join anchors 得 requestLeaveGame / isLeaveGameDone /
  connectToThirdPartyServer / getTopScreenName / isInGame）。
- 所以「攞真正 reason」呢條路喺 Android 1.26.70.3 係死路，
  除非有人做一次完整嘅反編譯去搵 `onDisconnect` 嘅 signature——
  嗰個工作量大過成個 v3，唔係今次範圍。

### 11.4 接受咗嘅限制：分唔到斷連嘅細類

- 被 kick 同 timeout 喺 v3 都係當 Unknown 處理，兩者都會重連
  （`reconnectOnKick=true` 嗰陣）。
- `reconnectOnKick=false` 喺 v3 仍然做唔到，因為分唔到 kick 同 timeout。
  呢個係收窄範圍之後接受咗嘅限制，README 已經寫明。

## 12. 迂迴做法：`minecraft://connect` deep link（Plan B，未驗證）

### 12.1 有咩公開來源

- Microsoft Learn（Minecraft 官方文件）：`minecraft://connect` 係官方
  deep link，可以連去指定伺服器（參數包括 server address / port；
  亦有 `minecraft://?addExternalServer=<name>|<address>:<port>`，
  但係嗰個只係加伺服器入列表，唔係即刻連）。
- LeviLauncher 文件（`levimc.org/LeviLauncher/reference/quick-launch-uri`）：
  Quick Launch URI 包括 `minecraft://connect/?serverUrl=<address>&serverPort=<port>`，
  可以由外部程式叫 LeviLauncher 啟動 Minecraft 並連去伺服器；
  文件亦話 LeviLauncher 會處理 `minecraft://` link
  （Android 會將 LeviLauncher 列為可以開呢類 link 嘅 App 之一）。
- Mojira（Minecraft 官方 bug tracker）有報告話
  `minecraft://connect?serverUrl=...&serverPort=...` 喺 Android
  上面可以直接開始連線。
- 技術上，Preloader 嘅 `ModContext` 有提供 JavaVM
  （LeviLamina 文件 Mod API 頁：`load(ll::mod::ModContext &context)`，
  `NativeMod::getJavaVM()`），所以原生 Mod 理論上可以用 JNI
  發一個 `ACTION_VIEW` Intent 去叫呢個 URI，唔使估任何遊戲地址。

### 12.2 點解只係 Plan B

- **未驗證最關鍵嘅一點**：遊戲已經開緊、停喺 disconnect 畫面嗰陣，
  發呢個 Intent 會唔會真係連去伺服器——定係只係將遊戲帶返去前景、
  或者重啟成個遊戲、或者靜靜哋失敗。
  Microsoft 文件亦有警告 deep link 有機會靜默失敗，行為因遊戲狀態而異。
- **零-code 手動測試**（唔使寫任何 code 都試到）：
  喺電話上面，開住 Minecraft 停喺 disconnect 畫面（或者主畫面），
  再喺瀏覽器 / 任何 App 開一條 link
  `minecraft://connect/?serverUrl=mc.lincubby.com&serverPort=19132`，
  睇下會唔會直接連入伺服器。如果得，Plan B 就係可行；
  如果唔得（例如只係帶返遊戲去前景、或者重開遊戲），Plan B 就係死路。
- Plan A（BeDD anchors + 直接 call）嚴格好過 Plan B：
  唔使經過系統 intent 解析、唔使離開遊戲、唔會重啟遊戲。
  所以 Plan B 只係留返做後備，唔會喺 BeDD 行得通嗰陣用佢。

## 13. 查過嘅死路清單（v3 更新）

| 查過嘅嘢 | 結果 |
|---|---|
| GitHub code search `connectToThirdPartyServer`（全站） | 得 LeviLamina header、舊版 Windows 客戶端 header、FastReconnect 本身；**冇第二個已發佈嘅 Android mod 叫過呢個函數** |
| GitHub code search `isReadyToReconnect` / `ThirdPartyServer` / `ClientInstance vtable` | 同上，冇 Android 來源 |
| GitHub code search `requestLeaveGame android signature` / `DisconnectScreenController android` | 冇可用嘅 Android signature；最接近係 `LiteLDev/BeDD` 嘅 `GameAnchors.cpp`（即係第 8 節嘅方法） |
| BedrockTools 1.5.18 成個 repo | `onDisconnect` / `flagDisconnectionAndNotify` / `connectToThirdPartyServer` / `getScreenName` / `isReadyToReconnect` 全部 0 結果（v2 已經查過，v3 再確認） |
| `gamelist1990/BedrockDynamicSDK` `data/1.26.70.3/windows-x64/classes/ClientInstance.json` | 得 14 個 symbol，冇 `connectToThirdPartyServer`；標明 `status: candidate`、`runtime_verified: false`；冇 Android 版資料 |
| LeviLamina 主分支 `IClientInstance.h` 數 slot（update 23、connectToThirdPartyServer 327） | 數字未經證實，唔可以直接用（見第 10 節）；BeDD 唔依賴佢 |
| BedrockTools `ClientInstance::UpdateSlot = 11` | 同 header 數字矛盾，未解決，但係 v3 唔需要解決（見第 10 節） |
| 估 pattern / offset / vtable slot / mangled 名 | 一律唔做（v2 抄漏一個 `?` 已經證明咗估嘅代價） |

## 14. 未完成清單 + 下一步

### 14.1 v3 而家嘅狀態（誠實版）

- [x] 研究：搵到可信嘅連線方法（BeDD anchors + 直接 call），有齊來源。
- [x] Code：`starter-v3/` 寫好咗（版本 0.3.0），邏輯完整，fail closed。
- [ ] **anchors.json 嘅數字：未攞到。** 冇有效 anchors 之前，v3 唔會真連。
- [ ] **未編譯驗證**：未 Push 上 GitHub，未跑過 GitHub Actions Build。
      （Code 係對返 v2.1 嘅寫法同 BeDD 嘅簽名寫，應該編譯到，
      但係未經證實。第一次 Build 綠色唔等於實測成功。）
- [ ] **未實測**：README「點樣測試」第 1–5 步全部未做過。

### 14.2 下一步（按次序）

1. **攞 anchors.json**（方法 A，README 有詳細步驟）：
   喺電話上面裝 BeDD Android `.levipack`，開 Game 睇 log 嘅
   `BeDD GameOps hooked ... join={} ...`。
   - `join=true` → 用 WebSocket RPC 攞 `toJson()` 詳細數字，
     加 `"mcVersion": "1.26.70.3"`，存做 `anchors.json`，
     放喺 FastReconnect 嘅 config 目錄。
   - `join=false` → 睇 `errors` 有幾多、係邊幾項認唔到，
     再決定係咪轉方法 B。
   - 注意：BeDD 嘅 source 喺今次研究入面只係用純文字閱讀嚟對來源，
     冇 build、冇 copy、冇跑過——因為有執行風險檢查。
     喺電話上面裝官方 Release 嘅 `.levipack`（唔係由 source build），
     或者喺電腦上面 build 佢嘅離線解析器，兩個動作都要用戶另外批准先做。
2. **Push v3 上 GitHub**（用戶批准先）：14 個檔案 + 新增檔案，
   唔包括 `.github/workflows/build.yml`（Repo 上面已經係 v4）。
   開每 1 分鐘 Build 監察，綠色 / 紅色先通知，之後自動停。
3. **實測**（README 第 1–5 步）：重點係第 3 步（自己離開唔重連）
   同第 5 步（requestLeaveGame 喺邊種情況出現）。
4. **如果 BeDD 喺 1.26.70.3 上面 `canJoin=false`**：
   - 先試方法 B（離線解析器 + 由電話抽出 `libminecraftpe.so`，
     幾百 MB；要寫一個細嘅 host main 去叫
     `resolveGameAnchorsFromFile`，再加 BeDD 嘅 build 依賴）。
   - 如果方法 B 都認唔到（例如 1.26.70 改咗 `connectToThirdPartyServer`
     嘅 call 結構），下一步係用 Ghidra / IDA 手動反編譯
     `libminecraftpe.so`，搵返呢個函數——預計要幾日，
     成功機會中等（函數本身一定存在，問題係搵唔搵到唯一識別方法）。
   - 同時可以試 Plan B（第 12 節嘅 deep link 手動測試），
     嗰個唔使任何反編譯，十分鐘就知得唔得。
5. **v3.1 候選**（睇實測結果先決定）：
   - 如果 `requestLeaveGame` 證明只喺手動離開嗰陣叫，用佢做第二重分辨訊號。
   - 如果 `isLeaveGameDone` 做 readiness 門檻唔夠（連得太早失敗），
     再諗點樣搵 `isReadyToReconnect`（而家冇 anchor，係硬仗）。
   - 如果畫面名分辨喺實測有問題（例如 disconnect 畫面名唔係預期嗰個），
     用實測 log 到嘅真實畫面名去修正。

---

## 15. 轉做 1.26.60.4（2026-12-19）：BeDD 喺 1.26.70.3 解唔到，喺 1.26.60.4 解到

### 15.1 實測結果

- **1.26.70.3 實例**（2026-12-19 13:40 HKT，用戶 Logcat）：
  `BeDD GameOps unavailable: ClientInstance::update anchor unresolved
  (resolveMs=79.7 errors=9)`。BeDD 0.1.0 喺呢個版本解唔到 anchors，
  `canJoin=false`。呢個結果同第 8.4 節嘅預期一致（官方話支援到 1.26.60，
  1.26.70.3 係未測試範圍），只係之前唔知係解唔到。
- **1.26.60.4 實例**（2026-12-19 13:52 HKT，用戶 Logcat）：
  `BeDD GameOps hooked ClientInstance::update (resolveMs=1265.0 world=true
  slot=true look=true timescale=true join=true settings=true input=true
  action=true button=true ui=true send=true tap=true stack=true
  ciusHook=true errors=0)`。`join=true`、`errors=0`，全部 true。
- **攞詳細數字**：Pydroid 3 跑純標準庫 script
  (`get-bedd-anchors-stdlib.py`，唔使裝 `websockets`)，連去
  `ws://127.0.0.1:29132/v1?token=<當次 BEDD_ENDPOINT 嘅 token>`，
  送 `{"id": 1, "op": "symbols"}`——`BeddRpc.cpp` 入面 `op == "symbols"`
  嗰陣會回傳 `resp["anchors"] = getAnchorsDetail()`，即係 `toJson()`。
  （token 每次開 Game 都會變，唔好重用舊嗰個；瀏覽器連唔到，
  因為 BeDD 預設唔接受瀏覽器嘅 Origin header。）
  攞返嚟嘅 `anchors` 加咗頂層 `"mcVersion": "1.26.60.4"`，
  存做 `starter-v3/anchors.json`（原始檔
  `bedd_anchors_1.26.60.4.json` 原封不動留喺
  `~/workspace/minecraft-fastreconnect-android/`）。
  核實過：`features.canJoin=true`、`errors=[]`、
  `mcpePath` 係 `.../minecraft_libs/1.26.60.4/arm64/libminecraftpe.so`。

### 15.2 攞到嘅關鍵數字（1.26.60.4）

| 欄位 | RVA | slot |
| --- | --- | --- |
| `join.connectToThirdPartyServer_rva` | `0x9b81ef8` | 328 |
| `join.requestLeaveGame_rva` | `0x9b78bf0` | 15 |
| `join.isLeaveGameDone_rva` | `0x9b7adbc` | 17 |
| `join.startExternalNetWorld_rva` | `0x9b815a4` | 329 |
| `world_slot.ciUpdate_rva` | `0x9b7b278` | 24 |
| `world_slot.getLocalPlayer_rva` | `0x9b7f610` | 31 |
| `world_slot.getTopScreenName_rva` | `0x9b8f3d4` | 244 |
| `world_slot.isInGame_rva` | `0x9b8b820` | 157 |

全部 RVA 都係 4-byte 對齊；`Anchors.cpp` 要求嘅必要欄位
（`mcVersion`、`canJoin`、join 三個 RVA、world_slot 兩個 RVA、
cross-check 用嘅 `ciUpdate_rva` / `getLocalPlayer_rva`）
全部齊（已用程式逐項核對過，見下面第 15.4 節）。

### 15.3 Pattern 考證：點解要由 v1.5.18 嗰兩條轉返做 v1.5.13 嗰兩條

v3 原本用嘅兩條 pattern 係 BedrockTools **v1.5.18**（commit
`590e49e76baca84b993c681a6ce2b55f7b777ed9`）嗰兩條，即係
1.26.70 / 1.26.71 嗰陣嘅版本。轉去 1.26.60.4 之後，呢兩條就
唔再係「驗證過」——要查返 BedrockTools 喺 1.26.60 嗰陣用緊邊兩條。

查法：GitHub API 攞 `QYCottage/BedrockTools` 嘅
`src/sdk/memory/Signatures.cpp` 喺唔同 commit 嘅版本，
再用程式逐個 token 對。

**邊個版本對應邊個遊戲版本**（`levimod.json` 寫明）：
- v1.5.13，commit `cc577aa0c1`，2026-11-30：
  `minecraft_versions: ["1.26.6X.X"]`——即係 1.26.60 呢條線。
- v1.5.15，commit `6994a1f161`，2026-12-09，
  提交訊息 `feat: add support for 26.70`：
  `minecraft_versions: ["1.26.7x.X"]`——即係 1.26.70 呢條線。
- v1.5.17，commit `4e44324d21`，2026-12-11：Update pattern
  由長版轉做短版。v1.5.18（`590e49e`）沿用短版。

**逐個 token 對照結果**（全部用程式對，唔係用人眼對）：

- `ClientInstanceUpdate`：
  - v1.5.13 / v1.5.14 / v1.5.15（即係 1.26.60 同埋加 26.70 支援嗰陣）：
    48 個 token 長版
    `? ? ? FC ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9 ? ? ? A9
    ? ? ? 91 ? ? ? D1 59 D0 3B D5 ? ? ? 52 F5 03 02 2A`。
  - v1.5.17 / v1.5.18：24 個 token 短版
    `59 D0 3B D5 ? ? ? 52 F5 03 02 2A 28 17 40 F9 F4 03 01 2A F3 03 00 AA`。
  - 短版頭 12 個 token 就係長版尾 12 個 token（長版入面 `59`
    係第 37 個 token，index 36）；短版尾 12 個 token
    `28 17 40 F9 F4 03 01 2A F3 03 00 AA` 喺 1.26.60 嗰邊
    冇出現過——1.26.60.4 嗰 12 個 byte 係咩，冇來源講到，
    所以短版喺 1.26.60.4 有機會 match 唔到。
- `ClientInstanceGetLocalPlayer`：
  - v1.5.13 / v1.5.14（1.26.60）：116 個 token。
  - v1.5.15（加 26.70 支援）/ v1.5.18：128 個 token，
    頭 116 個 token 同 1.26.60 版**逐字相同（0 個差異）**，
    尾 12 個 token `C0 03 5F D6 ? ? ? A9 ? ? ? F9` 係
    `6994a1f161` 嗰陣先加嘅——1.26.60 嗰邊冇，
    所以 128-token 版喺 1.26.60.4 有機會 match 唔到。

**Adjustment 點嚟**（兩邊一致，唔係估）：
- v1.5.13 嗰陣 `SignatureDefinition` 得 `{id, pattern}`，冇
  adjustment 呢個欄位；`resolveAll()` 直接將 pattern match
  嘅第一個 byte 當做地址，`GameHooks.cpp` 嘅 `hookSignature()`
  就喺嗰個地址裝 hook——即係話，1.26.60 嗰陣兩條 pattern
  嘅 adjustment 都係 **0**，matchStart 就係 function 入口。
- v1.5.18 嘅 `Signatures.cpp` 第 41 行寫明 Update 短版嘅
  adjustment 係 **-36**，scanner 計 `target = first + adjustment`。
  短版由 `59` 開始，`59` 喺長版入面係 index 36，
  即係短版 matchStart = 長版 matchStart + 36，
  入口 = 短版 matchStart - 36 = 長版 matchStart。
  兩邊計出嚟係同一個入口，所以長版 adjustment 0 係啱嘅，
  唔係為咗就數字而改。
- GLP 喺 v1.5.18 嗰行冇寫 adjustment（預設 0），
  1.26.60 版亦係 0。

**結論**：v3 嘅 `Signatures.h` 已經轉做 1.26.60 版
（Update 48 個 token，adjustment 0；GetLocalPlayer 116 個 token，
adjustment 0），新寫入嘅 pattern 已用程式逐個 token 對返
BedrockTools v1.5.13（`cc577aa0c1`）原檔，兩條都係逐字相同。

**殘留風險（老實講）**：
「喺 1.26.60.4 呢個 patch 版上面 match 到、而且解出嚟嘅地址
同 BeDD 嘅 `ciUpdate_rva` / `getLocalPlayer_rva` 一致」呢點，
仲要實測先知——BedrockTools 1.5.13 話支援 `1.26.6X.X`，
但係唔知佢當時係對住 1.26.60.0 定係 .1/.2/.3/.4 邊個 patch 版
去驗證。Cross-check 本身就係實測嗰陣嘅驗證器：
- 如果見到 `ClientInstanceUpdate signature not found` /
  `ClientInstanceGetLocalPlayer signature not found`，即係 pattern
  問題（match 唔到），hooks 停用，cross-check 根本唔會行。
- 如果見到 `anchor cross-check FAILED: BeDD ciUpdate_rva resolves
  to 0x... but the pattern-resolved ClientInstance::update entry
  is 0x...`，即係 pattern 解到但係同 BeDD 唔一樣（match 錯位，
  或者份 anchors 唔係呢個二進制）。
- 兩個情況都係 fail closed，安全，但係唔會連線。唔好估住改，
  將成句 log 抄返嚟先。

### 15.4 轉版改咗咩（檔案清單）

- `starter-v3/anchors.json`（新增，唔 Push）：BeDD `toJson()` 原文
  加頂層 `"mcVersion": "1.26.60.4"`；必要欄位已用程式逐項核對齊晒，
  全部 RVA 非零、4-byte 對齊；原始檔 `bedd_anchors_1.26.60.4.json`
  原封不動。
- `src/mod/Anchors.h`：`kExpectedMcVersion` 由 `"1.26.70.3"` 改做
  `"1.26.60.4"`，相關註解同步改。
- `src/mod/Signatures.h`：兩條 pattern 轉做 1.26.60 版（見 15.3 節），
  Update adjustment 由 -36 改做 0；註解寫明來源同埋點解唔用 v1.5.18 版。
- `src/mod/ReconnectHooks.cpp` / `src/mod/ReconnectManager.cpp` /
  `src/mod/FastReconnectMod.cpp`：log 訊息同註解入面嘅
  `1.26.70.3` 改做 `1.26.60.4`。
- `anchors.example.json`：`mcVersion` 同註解改做 `1.26.60.4`。
- `starter-v3/.gitignore`（新增）：寫咗 `anchors.json`，防止誤 Push。
- `README.md`：目標版本、anchors 已攞到（方法、日期、關鍵數字）、
  測試步驟（包括 cross-check fail 點分辨）、已知限制
  （1.26.60.4 專用、伺服器接唔接受 1.26.60.4 客戶端未驗證）、
  Push 清單（`anchors.json` 唔包括）。
- `CMakeLists.txt` 嘅 `MOD_MINECRAFT_VERSIONS` 係 `["1.26.*"]`，
  已經覆蓋 1.26.60.4，唔使改。`MOD_VERSION` 維持 0.3.0。

### 15.5 未驗證清單（轉版之後）

- v3 Code 未經編譯驗證（未 Push、未 Build）、未經實測。
- 兩條 1.26.60 版 pattern 喺 1.26.60.4 上面 match 唔 match 到、
  cross-check 過唔過到，要實測先知（見 15.3 節殘留風險）。
- `mc.lincubby.com` 接唔接受 1.26.60.4 客戶端，未驗證——
  實測入伺服器嗰陣就會知。
- 上面第 14 節第 4 點「如果 BeDD 喺 1.26.70.3 上面 `canJoin=false`」
  而家已經有答案：喺 1.26.70.3 係解唔到，轉咗去 1.26.60.4，
  方法 B（離線解析器）同 Plan B（deep link）暫時唔使做。
