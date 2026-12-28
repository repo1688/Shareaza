# Shareaza 按 `initial.md` 深度优化的安全详细计划

- **基线**：`8cdce9dbb`（Native uv_hrtime clock, FTPS support and HTTP/HTTPS/FTP resume hardening）
- **分析范围**：`shareaza/` 与 `HashLib/` 下 296 个 `.cpp/.h/.hpp/.c/.rc` 源文件、顶层与子目录 CMake、工具链文件、最终 PE 产物
- **依据**：项目根目录 `initial.md` 全部 13 条要求
- **性质**：本文档为**只读分析与执行计划**，未修改代码、未执行构建/测试、未提交 git
- **配套报告**：`docs/Shareaza_Code_Optimization_Analysis.epub`（现状量化与总体结论）

---

## 第 1 章 计划目标、依据与安全边界

### 1.1 `initial.md` 条款映射

| 条款 | 要求摘要 | 当前状态 | 本计划对应阶段 |
|---|---|---|---|
| 最小生成 | 可执行文件体积尽可能小 | 已达标（7.3 MB，`/Gy /Gw`、`/OPT:REF /OPT:ICF`、`-flto=thin /clang:-Oz`） | 保持不退化，每批对比体积 |
| 静态链接 | 尽可能静态链接、无 runtime DLL | 已达标（`/MT`、vcpkg `x64-windows-static`、`dumpbin` 仅 13 个系统 DLL） | 保持不退化，每批核对依赖表 |
| 可移植性 | 平台独有函数逐渐改为标准/通用函数或现有跨平台库 | 未达标（Win32 文件/线程/原子/WinINet） | 阶段 1A、2A、2C、2D、4 |
| 禁 MSVC 专有 | 禁止新增 MSVC 专有类型/函数/库，旧代码逐渐清理 | 未达标（8 处 `#pragma comment(lib)`、`__declspec`、`__cdecl`、`afxres.h`） | 阶段 0、1B |
| 禁 boost | 禁止新增 boost，旧代码逐渐清理 | 已达标（仅 1 处注释含 "boost" 业务词） | 保持 |
| 禁兼容包/自建封装 | 绝对禁止以兼容包方式修改，绝对不能自建兼容封装 | **最大缺口**（`CListCompat`、`CAtlMapCompat`、`POSITION`、`CRazaFile`、`ComObject.h`、`GetMicroCount`） | 阶段 1A、1D、2C、2E、3 |
| 禁新库 | 未经明确许可不能引入其他库 | 已达标 | 全部阶段只允许复用现有 libuv/OpenSSL/zlib/tinyxml2/bzip2 与 C++ 标准库 |
| 禁 C++ 高级特征 | 禁用 lambda、模板元编程、运算符重载、虚函数、多重继承、RAII 等，旧代码逐渐重构 | 未达标（lambda 56、`unique_ptr` 130、虚函数 541、`std::function` 6） | 阶段 1C、1D、2B、4 |
| 不负面影响的上传/下载/稳定性 | 硬约束 | 已验证基线（HTTP/IPC/磁力链/五协议续传/一号链接/ED2K 4.6–5.0 MB/s） | 每批全门禁 |
| 大型任务一号链接验收 | 每完成大型任务用一号链接验证 | 已建立脚本与流程 | 阶段 0/1/2/3 每阶段结束 |
| 验证成功后提交 git | 验证通过才提交 | 已执行 | 每批次独立提交，不跨阶段打包 |

### 1.2 安全红线（任何阶段不得越界）

1. **不改持久化数据格式**：`Library1.dat` / `Library2.dat` / `TigerTree.dat` / `Schema` XML / `reg.xml` 结构保持字节级兼容；涉及序列化代码的改动必须做一次「旧数据启动 → 完整扫描 → 正常退出 → 再启动」往返验证。
2. **不改协议报文字节与状态机时序**：BT、ED2K、G2、DC、HTTP/HTTPS、FTP/FTPS 的握手、分片提交、限速、超时与重连逻辑保持行为等价。
3. **不触碰已验证的 libuv poll 与 TLS 状态机**：`UVLoop.cpp`、`Connection.cpp` 的 `OnSSLRead/OnSSLWrite/HandshakeTLS` 仅在阶段 1D 对回调队列做等价替换，触碰后必须复跑五协议断点续传套件。
4. **不把类型别名当作兼容封装的最终形态**：如 `typedef std::list<T> CListCompat<T>` 只能作为编译过渡（若使用必须在同一批次内消除），最终态必须是 `std::list<T>` / `std::unordered_map<K,V>` 与原生 `iterator`。
5. **不修改用户现场配置**：`AppData/reg.xml`、`AppData/Tracker.txt`、`<PreConnect>`、带宽与节流定标值（10/10、最大带宽）不纳入自动改动。
6. **不做大爆炸重构**：每个 git 提交只包含一个可独立编译、可独立回滚的变更单元；禁止 `git commit --amend`、禁止 `push --force`；每批提交后打 `opt-phaseN-batchM` 检查点标签。

### 1.3 已达标项（无需重复投入）

- 静态 CRT `/MT`、静态链接第三方库、仅依赖 Windows 系统 DLL；
- 固定 UNICODE、`std::wstring`、全仓 `TCHAR`/`LPCSTR`/`LPCTSTR`/`_T(` 为 0；
- boost 为 0（仅注释 1 处）；
- 原生单调时钟：`GetMonoTicks()` 已彻底删除，全仓 204 处 `uv_hrtime()`，时间基准统一纳秒；
- 全部资源 ID 均有代码引用，无冗余 APP 图标的资源体积浪费；
- FTPS 与五协议断点续传、HTTP/HTTPS `Connection: close` 短重试已验证通过。

---

## 第 2 章 当前 HEAD 缺口复核（含对上午报告的修正）

### 2.1 量化清单（只读扫描，296 个源文件）

| 类别 | 数量 | 文件数 | 典型锚点 | 对应条款 |
|---|---:|---:|---|---|
| `CListCompat` | 101 | 67 | `StdAfx.h:307` 定义；`Downloads.h:45`、`Transfers.h:30`、`Uploads.h:25` | 禁自建兼容封装 |
| `POSITION` | 502 | 89 | `StdAfx.h:95` `typedef void* POSITION`；POSITION API 遍布 89 文件 | 禁自建兼容封装 |
| `CAtlMapCompat` | 16 | 7 | `StdAfx.h:492,620`；`LibraryMaps.h:41,42`、`SchemaCache.h:72` | 禁自建兼容封装 |
| 堆分配 `POSITION` 迭代器技巧 | 6 | 6 | `BTTrackerRequest.h:278`、`DownloadGroups.h:52`、`SchemaMember.h:41`、`UploadQueues.h:56`、`Uploads.h:57`、`CrawlSession.cpp:146` | 禁自建兼容封装 / 稳定性 |
| `CRazaFile` | 89 | 18 | `NativeFile.h:249`；`NativeFile.cpp` 全量文件 I/O | 禁自建兼容封装 / 平台独有 |
| `GetMicroCount` / `GetQPCFrequency` | 8 / 1 | 4 | `StdAfx.cpp:73-94`、`StdAfx.h:1030`、`Library.cpp:178`、`SchemaCache.cpp:34,51,81,91` | 禁自建兼容封装 / 平台独有 |
| `QueryPerformanceCounter` | 4 | 2 | `StdAfx.cpp:88`、`LibraryBuilder.cpp:67,516,550` | 平台独有 |
| `GetTickCount` | 2 | 2 | `StdAfx.cpp:85`（`GetMicroCount` fallback）、`Library.h:66`（32 位 cookie） | 平台独有 |
| `Interlocked*` | 30 | 12 | `ComObject.h:14,22`、`Library.h:53,66,69`、`Packet.h:415,422`、`StdAfx.h:957-968` | 平台独有 |
| WinINet | 20 | 3 | `HttpRequest.cpp:190-271`、`Network.cpp:171,1139,1936`、`Network.h:264,266` | 平台独有 |
| Win32 文件 API | 67 / 28 / 17 | 7 / 12 / 10 | `SetFilePointer(Ex)` / `DeleteFile` / `CreateFile` | 平台独有 |
| `#pragma comment(lib, ...)` | **8** | 4 | `Connection.h:12-14`、`Network.h:9-11`、`HeadlessIPC.cpp:12`、`MiniUPnP.cpp:12` | 禁 MSVC 专有 |
| `#pragma comment(linker, /manifestdependency)` | **4** | 1 | `StdAfx.h:1125-1131`（Common-Controls v6，**不可直接删**） | 构建可移植性 |
| `__declspec` | 9 | 5 | `NativeException.h:15,127,132,137`、`NativeFile.h:249`、`Shareaza.cpp:1968`、`Shareaza.h:213`、`HashLib.h:5,7` | 禁 MSVC 专有 |
| `__cdecl` | 5 | 3 | `StdAfx.h:198,208`、`StdAfx.cpp:126,130`、`ShareazaThread.h:23` | 禁 MSVC 专有 |
| `afxres.h` | 2 | 1 | `HashLib/HashLib.rc:10,89`（仅 APSTUDIO 只读符号块） | 禁 MSVC 专有 |
| lambda | **56** | 22 | `HostCache.cpp` 11、`UVLoop.cpp` 6、`Transfers.cpp` 5、`StdAfx.h:320,325`、12 组 XML 读写包装 | 禁 C++ 高级特征 |
| `std::function` | 6 | 2 | `UVLoop.h:52,53,63`、`UVLoop.cpp:83,92,117` | 禁 C++ 高级特征 / RAII |
| `std::unique_ptr` / `shared_ptr` | 130 / 1 | 45 / 1 | `BTInfo.cpp`、`BENode.cpp`、`BTTrackerRequest.h:317`、`DownloadTransferED2K.cpp` | 禁 RAII |
| 虚函数 / 多重继承 / 运算符重载 | 541 / 3 / 185 | 100 / — | 跨协议簇继承体系与比较器 | 禁 C++ 高级特征 |
| CMake 硬编码绝对路径 | 12+ | 3 | `CMakeLists.txt:14-26`、`shareaza/CMakeLists.txt:16`、`cmake/toolchains/*.cmake` | 可移植性 |
| C++ 标准冲突 | 2 | 1 | `cmake/toolchains/clang.cmake:55` `CMAKE_CXX_STANDARD 20` vs `:64` `/std:c++14` | 可移植性 |

### 2.2 对上午分析报告的三处修正

1. **`#pragma comment` 分类**：12 处中仅 8 处是链接库指令，另 4 处是 `/manifestdependency` 启用 Common-Controls v6 视觉样式。直接删除 4 处会改变运行时样式与控件行为，**必须保留或迁移到清单文件**，阶段 0 只删 8 处 `lib`。
2. **lambda 计数**：旧报告 23 处仅统计了带尾置返回类型的 lambda；实际含 `[p](T& x){...}`、`[&](){...}` 等共 **56 处 / 22 文件**，其中 `StdAfx.h:320,325` 就在 `CListCompat` 内部。
3. **性能缺口新发现**：`CListCompat::ItFromPos` / `CItFromPos`（`StdAfx.h:317-326`）通过 `std::find_if` 对链表做**线性扫描**来还原 `POSITION`，使每次 `GetNext`/`RemoveAt`/`Find` 都是 O(n)。`CAtlMapCompat::GetStartPosition`（`StdAfx.h:501-506`）每次遍历都 `new` 一个迭代器并在 `GetNextAssoc` 里 `delete`。这两项同时违反「禁自建兼容封装」并构成热路径性能损耗，阶段 3 将 `POSITION` 改为 `std::list<T>::iterator` 后即可一并消除。

### 2.3 建议的冗余链接库核查清单

`shareaza/CMakeLists.txt:255-278` 中 `winmm`、`powrprof`、`windowscodecs`、`secur32`、`comctl32` 需先用 `dumpbin /DIRECTIVES` 与源码符号引用逐一确认，再逐个移除并跑双配置构建；**不得一次性批量删除**，避免遗漏隐式导入。

---

## 第 3 章 安全方法论、门禁与回滚机制

### 3.1 「先等价、后结构」两步法

- **等价替换**：只改类型名/调用形式，不改算法、不改字段布局、不改线程模型；替换后立即跑门禁。
- **结构替换**：在等价替换稳定后，才删除兼容类定义、改变容器迭代器语义、移除 RAII 包装。
- 每批改动控制在 **1–3 个源文件簇 + 1 次提交**，diff 目标 < 500 行，便于 `git revert` 精确定位。

### 3.2 四道验证门禁（每批次全部通过才可提交）

| 门禁 | 内容 | 判定标准 |
|---|---|---|
| G1 双配置构建 | `cmake-build-atl-minsizerel-pdb`（MinSizeRel）与 `cmake-build-atl-debug`（Debug） | 均 `[100%] Built target Shareaza` |
| G2 跨平台语法闸门 | MSYS2 CLANG64 对全部 134 个 `.cpp` 执行 `-fsyntax-only -fms-extensions` | `DONE files=134 errors=0` |
| G3 功能回归 | `.workbuddy/regression.py`（HTTP 下载/上传/优雅退出/IPC）、`.workbuddy/magnet_test.py`（磁力链） | `DOWNLOAD=PASS UPLOAD=PASS SHUTDOWN=PIPE_SHUTDOWN RC=0`、`MAGNET_GATE PASS` |
| G4 大型任务与稳定性验收（**每阶段/每批次必过**） | **每一阶段完成（并逐批次）必须执行【一号链接】功能验证**；涉及下载/上传/TLS/容器的批次另跑 `.workbuddy/resume_test_server.py` + `.workbuddy/resume_test.py` 五协议续传与 ED2K 本机联调 | 一号链接 `rc=0`、优雅退出、无崩溃；五协议 SHA256 全 PASS、ED2K ≥ 4.5 MB/s、`network core overloaded` 不异常 |

### 3.3 产物与依赖核查

每次 G1 后执行 `dumpbin /DEPENDENTS cmake-build-atl-minsizerel-pdb/shareaza/Shareaza.exe`，确认仍仅依赖 13 个 Windows 系统 DLL（无第三方 runtime DLL），并记录 MinSizeRel 体积（基线 7.3 MB）；体积增长 > 2% 或出现新 DLL 依赖即回退该批。

### 3.4 回滚策略

- 每批提交后立即 `git tag opt-phaseN-batchM`；
- 失败时 `git revert <sha>`（保留历史），禁止 `reset --hard`；
- 若某批次连续两次门禁失败，停止该阶段并回到上一检查点重新拆小批次；
- 测试沙箱与 `AppData/reg.xml` 一律不随代码提交回滚。

---

## 第 4 章 阶段 0：零风险构建与 MSVC 特征清理

**目标**：消除 MSVC 专有链接指令与资源头残留，参数化构建路径，统一 C++ 标准；**不触碰任何传输与业务逻辑**。
**建议提交数**：1–2 个（`opt-phase0-batch1`、`opt-phase0-batch2`）。
**风险**：低。

### 4.1 批次 0A：删除 8 处 `#pragma comment(lib, ...)` 与 `afxres.h`

| 文件 | 行号 | 动作 |
|---|---|---|
| `shareaza/Connection.h` | 12-14 | 删除 `ws2_32.lib`、`libssl.lib`、`libcrypto.lib` 三行 |
| `shareaza/Network.h` | 9-11 | 同上 |
| `shareaza/HeadlessIPC.cpp` | 12 | 删除 `bcrypt.lib` |
| `shareaza/MiniUPnP.cpp` | 12 | 删除 `miniupnpc` |
| `HashLib/HashLib.rc` | 10, 89, 18, 74 | 删除 `APSTUDIO_READONLY_SYMBOLS` 块中的 `afxres.h` 与 `AFX_RESOURCE_DLL`/`AFX_TARG_NEU` MFC 守卫，保留 VERSIONINFO 原样 |

- **保留** `StdAfx.h:1125-1131` 的 4 处 `/manifestdependency`（Common-Controls v6）；若要迁移，必须生成等价 `.manifest` 并验证 `dumpbin /MANIFEST` 与 UI 清单一致，**本阶段不做迁移**。
- 确认 `shareaza/CMakeLists.txt:255-278` 已显式链接 `ws2_32`、`OpenSSL::SSL/Crypto`、`bcrypt`、`miniupnpc::miniupnpc`，删 pragma 后行为等价。
- 门禁：G1 + G2 + `dumpbin /DEPENDENTS`；无需 G3/G4（无运行时逻辑变化），但为稳妥起见跑一次 G3。

### 4.2 批次 0B：路径参数化与统一 C++ 标准

| 文件 | 行号 | 动作 |
|---|---|---|
| `cmake/toolchains/clang.cmake` | 55 vs 64 | 统一 C++ 标准：当前 55 行 `CMAKE_CXX_STANDARD 20`、64 行 `/std:c++14` 冲突；代码使用 `std::format` 等 C++20 特性，应统一为 C++20（删除 `/std:c++14` 或改 `/std:c++20`），并在 G1/G2 后确认 clang-cl 与 clang64 均通过 |
| `CMakeLists.txt` | 14-26 | 将硬编码 VS/SDK 路径改为先读 `VSINSTALLDIR` / `WindowsSdkDir` / `VCToolsInstallDir`，回退到当前本机默认路径；`CMAKE_PREFIX_PATH` 改为 `VCPKG_ROOT` 可覆盖 |
| `shareaza/CMakeLists.txt` | 16 | 同上，避免绝对路径写死 |
| `cmake/toolchains/msvc-x64.cmake` / `clang.cmake` | 全文 | 工具链路径改为环境变量可覆盖，保留本机默认，保证**当前双配置构建不受影响** |

- 门禁：G1 + G2 + G3；若路径参数化导致构建失败，仅回退 0B 中对应文件。
- 冗余链接库逐项核查（`winmm`/`powrprof`/`windowscodecs`/`secur32`/`comctl32`）单独作为 0C 批次，每次只删一个库并跑 G1 + G2。

---

## 第 5 章 阶段 1：低风险原生化（时钟、MSVC 特征、lambda、回调队列）

**建议提交数**：4 个（`opt-phase1-batch1A` ~ `1D`）。
**风险**：低—中低。

### 5.1 批次 1A：彻底删除 `GetMicroCount()` 与 QPC/GetTickCount

- `StdAfx.h:1030` 删除 `int64_t GetMicroCount();` 声明；`StdAfx.h:1028-1029` 注释一并删除。
- `StdAfx.cpp:73-94` 删除 `GetQPCFrequency()` 与 `GetMicroCount()` 实现（含 QPC 与 `GetTickCount()` fallback）。
- 8 处调用点改为 libuv 原生时钟派生微秒，不新增任何封装函数：
  - `Library.cpp:178`、`SchemaCache.cpp:34,51,81,91`：`int64_t nStart = (int64_t)( uv_hrtime() / 1000ull );`（在表达式中直接写，不建辅助函数）。
  - `Library.h:66`：`InterlockedExchange( &m_nUpdateCookie, (LONG)GetTickCount() );` 改为 `m_nUpdateCookie.store( (uint32_t)( uv_hrtime() / 1000000ull ), std::memory_order_relaxed );`（与阶段 2A 的 `std::atomic` 合并；先只换时钟源，保持 32 位 cookie 语义以避免破坏既有比较逻辑）。
- 替换 `LibraryBuilder.cpp:67,516,550` 的 `QueryPerformanceCounter` 为 `uv_hrtime()`：注意这三处是计时差值，需核对 `LibraryBuilder.h` 中 `m_nLastCall` 的单位与频率换算，统一为纳秒；**不与 `GetMicroCount` 混用同一变量**。
- 验收：全仓 `GetMicroCount`=0、`QueryPerformanceCounter`=0、`GetTickCount`=0；G1 + G2 + G3 + HASH/扫描专项（Library 与 SchemaCache 计时仅用于日志，但需确认无整数溢出）。
- 收益：彻底消除自建时间封装与全部平台独有时钟调用，满足「原生方法」原则。

### 5.2 批次 1B：`__declspec` / `__cdecl` 原生化

| 位置 | 动作 | 注意 |
|---|---|---|
| `NativeException.h:15,127,132,137` | `__declspec(noreturn)` → `[[noreturn]]` | 标准 C++11 属性，clang/MSVC 均支持 |
| `NativeFile.h:249` | `CRazaFile::hFileNull` 定义移入 `NativeFile.cpp`，删 `__declspec(selectany)` | 只保留一份定义；阶段 2C 删除 `CRazaFile` 时一并清理 |
| `ShareazaThread.h:23` | `__cdecl` 调用约定去掉（x64 统一） | 核对所有 `CRazaThreadProc` 赋值点 |
| `StdAfx.h:198,208`、`StdAfx.cpp:126,130` | 去掉 `__cdecl` | 变参函数与 `set_new_handler` 回调在 x64 上调用约定一致 |
| `Shareaza.cpp:1968` / `Shareaza.h:213` | 保留 `extern "C" __declspec(dllexport) AddDownload` | 这是公开 C 导出 ABI，若外部程序依赖则**不删**；改为在 CMake 生成导出定义文件需先确认外部调用方 |
| `HashLib/HashLib.h:5,7` | 以 `HASHLIB_STATIC` 条件化 `HASHLIB_API` 为空 | 静态库构建时无需 dllimport/dllexport；保持 DLL 构建兼容 |

- 门禁：G1 + G2 + G3 + G4（一号链接冒烟）。

### 5.3 批次 1C：56 处 lambda 提取为具名函数

按「先重复模式、后零散」顺序，拆为 3 个子批：

1. **XML 读写包装（12 组 / 24 处，优先）**：`DiscoveryServices.cpp:417,466`、`Download.cpp:780,854`、`DownloadGroups.cpp:220,267`、`HashDatabase.cpp:87,246`、`HostCache.cpp:58,104`、`Library.cpp:237,305`、`ResultFilters.cpp:98,156`、`Security.cpp:759,809`、`UploadQueues.cpp:398,445`。这些是逐文件复制粘贴的 tinyxml2 加载/保存逻辑，提取为 2 个具名静态函数（如 `LoadXMLDocument(const std::wstring& sPath, ...)` 与 `SaveXMLDocument(tinyxml2::XMLDocument&, ...)`）放在公共 XML 辅助单元，既消 lambda 又消重复代码。
2. **容器比较器与算法回调（约 20 处）**：`HostCache.cpp:584,590,668,675,898,905,925,932,1412`、`HostCache.h:301,307,326`、`Transfers.cpp:88,113,175,201,254`、`FragmentedFile.cpp:865,917,975`、`StdAfx.h:320,325`、`Registry.cpp:90`、`Settings.cpp:458`、`HeadlessIPC.cpp:189`。改为具名静态函数或仿函数结构体（**禁止新增运算符重载**时优先函数指针 + 上下文参数）。
3. **libuv 与模板策略（约 12 处）**：`UVLoop.cpp:54,104,167,201,219,230` 随 1D 一起处理；`Hashes/StoragePolicies.hpp:60,124`、`HashLib/MD4.h:15`、`MD5.h:15`、`SHA.h:15`、`TigerTree.h:26` 需单独评估模板特化语义，若改动影响哈希计算则**保留并登记为例外**，先经用户确认。

- 门禁：G1 + G2 + G3；XML 子批另跑「启动 → 持久化 → 退出 → 再启动」往返验证。

### 5.4 批次 1D：`std::function<void()>` 回调队列原生化

- `UVLoop.h:52,53,63` 与 `UVLoop.cpp:83,92,117` 的 `Post`/`RunInLoop`/`m_queue` 由 `std::function<void()>` 改为 C 风格任务结构：
  ```cpp
  struct UVTask { void (*pfn)(void*); void* pContext; };
  ```
  队列改 `std::deque<UVTask>`，`DrainQueue()` 逐个调用 `pfn(pContext)`。
- **安全约束**：任务生命周期由调用方保证（`pContext` 必须在任务执行前有效）；现有所有 `Post`/`RunInLoop` 调用点逐一改为「静态函数 + 上下文指针」，禁止用新对象承载上下文而引入 RAII。
- 门禁：G1 + G2 + G3 + G4（五协议断点续传套件，因 UVLoop 是全部网络 I/O 的核心）。

---

## 第 6 章 阶段 2：中风险原生化（原子、RAII、文件 I/O、WinINet）

**建议提交数**：5 个（`opt-phase2-batch2A` ~ `2E`）。
**风险**：中；必须逐文件回归上传/下载/稳定性。

### 6.1 批次 2A：`Interlocked*` → `std::atomic` 并移除 `ComObject.h`

- 30 处 / 12 文件：`ComObject.h:14,22`、`BTTrackerRequest.cpp:366,371`、`FragmentedFile.cpp:77,85`、`TransferFile.cpp:132,137`、`Packet.h:415,422`、`Library.h:53,66,69`、`Library.cpp:392`、`ManagedSearch.cpp:63,79`、`ManagedSearch.h:47,52`、`ThreadImpl.h:57,64,70,77`、`Handshakes.cpp:358,385`、`StdAfx.h:957,958,967,968`。
- 按引用计数（`ComObject.h` / `Packet.h` / `FragmentedFile.cpp` / `TransferFile.cpp` / `BTTrackerRequest.cpp`）优先，使用 `std::atomic<LONG>` 的 `fetch_add`/`fetch_sub`/`exchange`/`compare_exchange_strong`；注意原 `InterlockedIncrement` 返回**新值**、`InterlockedDecrement` 返回**新值**，语义必须与 `fetch_add(1)+1` 对齐，避免引用计数提前释放。
- 锁与取消标志（`StdAfx.h:957-968`、`ThreadImpl.h`、`ManagedSearch`）改用 `compare_exchange_strong` 等价实现。
- 完成后删除 `ComObject.h`（自建 COM/IUnknown 引用计数兼容层），把复用它的类改为直接持有 `std::atomic<ULONG>`。
- 门禁：G1 + G2 + G3 + G4（引用计数错误会导致 UAF，必须跑一号链接与 ED2K 联调）。

### 6.2 批次 2B：`std::unique_ptr` / `shared_ptr` 逐文件去 RAII 化

- 130 处 / 45 文件，按「非热路径 → 热路径」分批：
  - 2B-1：`BTInfo.cpp`、`BENode.cpp`、`EDPacket.cpp`、`XML.cpp` 等数据解析/构造路径；
  - 2B-2：`BTTrackerRequest.h:317`、`DownloadTransferHTTP.cpp`、`DownloadTransferFTP.cpp`、`DownloadTransferED2K.cpp`、`UploadTransfer*.cpp` 等传输路径；
  - 2B-3：其余 20 余文件。
- 替换原则：成员用裸指针 + 构造函数 `new` / 析构函数显式 `delete`；局部对象用显式 `delete` 于所有早退分支之后，或用栈对象；**禁止把 `unique_ptr` 换成 `auto_ptr` 或自建智能指针兼容类**。
- 每子批后必须 G1 + G2 + G3；2B-2 必须追加 G4（五协议续传 + 一号链接 + ED2K 本机联调），因为传输路径的释放时机直接影响稳定性。

### 6.3 批次 2C：`CRazaFile` 原生文件 I/O 替换（89 处 / 18 文件）

- 当前 `NativeFile.h/.cpp` 封装了 Win32 `CreateFileW` / `ReadFile` / `WriteFile` / `SetFilePointer(Ex)` 与 `hFileNull`。
- **分两步**：
  1. 保持 `CRazaFile` 类名与接口不变，把内部实现改为直接调用 Win32 原生 API（消除自建抽象中的 `hFileNull`、异常包装与兼容语义），确保 64 位偏移、共享模式、错误码映射与临时文件行为逐项等价；
  2. 逐调用点改为直接使用文件句柄或 `FILE*`（C 标准库）/ `uv_fs_*`（libuv 原生跨平台 API），最终删除 `NativeFile.h/.cpp`。
- **高安全要求**：不得改变 `Library1.dat`/`Library2.dat`/`TigerTree.dat`/`Schema` XML 的读写格式与字节序；不得改变文件锁与并发扫描行为。每 2–3 个文件一个提交，每次跑 G1 + G2 + G3 + 「旧数据往返」验证。
- 若评估后认为 Win32 文件 API 在 Windows 上的行为（稀疏文件/文件共享/Unicode 路径）无法由 `uv_fs_*` 完全等价替代，可**保留原生 Win32 调用**（符合「原生方法」，不是兼容包），但须在阶段 4 记录为平台约束例外并经用户确认。

### 6.4 批次 2D：WinINet 迁移至现有 HTTP 栈（20 处 / 3 文件）

- 现状：`CHttpRequest::OnRun()`（`HttpRequest.cpp:200-275`）用 `InternetOpen` / `InternetOpenUrl` / `HttpQueryInfo` / `InternetReadFile`；`CNetwork::InternetOpen`（`Network.cpp:171`）、`CNetwork::InternetOpenUrl`（`Network.cpp:1936`）、`Network.cpp:1139` 为配套封装。
- 调用面很小且已隔离：`BTTrackerRequest.cpp:489` 与 `DiscoveryServices.h:98` 使用 `CHttpRequest`；`Network.cpp:1139` 为独立 URL 探测。
- 方案：复用项目已验证的 `CDownloadTransferHTTPT<FALSE>` 原生 HTTP 栈（或 libuv + OpenSSL），为 `CHttpRequest` 提供同步语义（状态行、响应头、响应体、`m_nLimit`、Cookie 选项、取消）；删除 `CNetwork::InternetOpen/InternetOpenUrl` 与 `wininet` 链接库。
- **安全约束**：BT Tracker announce 与 G2 Discovery 是种子/发现链路，迁移后必须跑 BT/ED2K 本机联调，确认 Tracker 请求与节点发现无回退；若同步语义难以等价，先保留 `CHttpRequest` 接口仅替换底层实现。
- 门禁：G1 + G2 + G3 + G4 + `dumpbin /DEPENDENTS`（`WININET.dll` 应从依赖表消失）。

---

## 第 7 章 阶段 3：架构级兼容容器清理（`CListCompat` / `CAtlMapCompat` / `POSITION`）

**目标**：彻底删除 `StdAfx.h:95,307,492,620,710,713,714` 的兼容容器与 `POSITION`，全仓改用 `std::list<T>` / `std::unordered_map<K,V>` 与原生 `iterator`。
**建议提交数**：先 1 个「等价化」提交 + 6 个子系统提交，共 7 个。
**风险**：高（横跨 89 文件、502 处 `POSITION`），必须严格小步。

### 7.1 批次 3-0：先消除 O(n) 线性查找与堆分配迭代器（安全预备）

- `StdAfx.h:317-334`：`ItFromPos` / `CItFromPos` 由 `std::find_if` 线性扫描改为 `std::list<T>::iterator` 直接存储（即把 `POSITION` 的内部表示从 `T*` 改为指向节点的迭代器，保持对外 API 不变），所有 `GetNext`/`RemoveAt`/`Find` 由 O(n) 降为 O(1)。
- 消除 6 处 `new CListCompat<...>::const_iterator` 堆分配技巧：`BTTrackerRequest.h:278,283`、`DownloadGroups.h:52,58`、`SchemaMember.h:41,46`、`UploadQueues.h:56,63`、`Uploads.h:57,63`、`CrawlSession.cpp:146`，改用栈上迭代器。
- 门禁：G1 + G2 + G3 + G4（一号链接 + ED2K/HTTP 热路径压测，确认 O(1) 化后遍历/删除顺序与旧行为完全一致）。
- 这一步**独立收益明确**（性能 + 消除悬空迭代器风险），即使后续阶段暂缓也值得单独完成。

### 7.2 批次 3A–3E：按子系统替换类型与 `POSITION`

| 批次 | 子系统 | 主要文件 | 特别注意 |
|---|---|---|---|
| 3A | 数据与配置 | `XML.h/.cpp`、`Schema.h`、`SchemaMember.h`、`SchemaCache.h`、`Registry.h/.cpp`、`Settings.*`、`HostCache.h`、`VendorCache.h`、`TransferFile.h`、`StringIMap`/`StringIList` 别名 | `Registry.cpp:341,465` 的 `GetValueNames` 签名；`SchemaMember` 堆迭代器；先替换叶子层 |
| 3B | 搜索与安全 | `MatchObjects.h`、`ResultFilters.h/.cpp`、`Security.h`、`SecureRule.cpp`、`LocalSearch.h/.cpp`、`SearchManager.h`、`ManagedSearch.*`、`QueryHashGroup.h`、`QueryHashMaster.h`、`PongCache.h/.cpp`、`NeighboursWithG1.h/.cpp`、`NeighboursWithRouting.h` | 搜索结果遍历与规则匹配是高频路径，替换后跑搜索/过滤回归 |
| 3C | 下载与上传管理 | `Downloads.h/.cpp`、`DownloadWithSources.h/.cpp`、`DownloadGroup.h/.cpp`、`DownloadGroups.h/.cpp`、`DownloadTask.h/.cpp`、`Transfer.h`、`Transfers.h/.cpp`、`Uploads.h/.cpp`、`UploadFile.h`、`UploadFiles.h`、`UploadQueues.h/.cpp` | **最高风险**：`Downloads::m_pList`、`Transfers::m_pList`、`Uploads::m_pList` 是上传下载核心；必须逐文件提交并跑 G4 |
| 3D | BT / ED2K | `BTClients.h`、`BTInfo.h/.cpp`、`BTTrackerRequest.h/.cpp`、`DownloadWithTorrent.h/.cpp`、`EDClient.cpp`、`EDNeighbour.h`、`CrawlSession.h/.cpp` | `BTTrackerRequest.h:278` 的 `POSITION` 作为公开迭代句柄；BT 分片与 ED2K 上传槽位逻辑不可变 |
| 3E | 网络与其余 | `Network.h`、`Handshakes.h/.cpp`、`G2Neighbour.h`、`DCClients.h`、`DiscoveryServices.h`、`SharedFile.h/.cpp`、`SharedFolder.h/.cpp`、`LibraryFolders.h/.cpp`、`LibraryHistory.h`、`LibraryBuilder.h`、`LibraryMaps.h`、`Remote.h/.cpp`、`ShareazaURL.h/.cpp` | 收尾时删除 `StdAfx.h` 中 `CListCompat`、`CAtlMapCompat`、`POSITION` 定义与 `StringList` 宏 |

### 7.3 替换手法与安全约束

- `CListCompat<T>` → `std::list<T>`；`POSITION` → `std::list<T>::iterator`（或 `const_iterator`）；`GetHeadPosition()`/`GetNext(pos)` → `begin()` / 范围 `for` 或显式 `++it`；`AddTail`/`AddHead`/`RemoveAt`/`GetCount` → `push_back`/`push_front`/`erase`/`size`。
- `CAtlMapCompat<K,V>` → `std::unordered_map<K,V>`（大小写不敏感特化 `StdAfx.h:620` 改用现有 `WStringCompareNoCase` 对应的哈希仿函数，**保持比较语义等价**）；`GetStartPosition`/`GetNextAssoc` → 范围 `for (const auto& entry : map)`。
- 禁止在遍历中删除元素时使用失效迭代器：`erase` 返回下一个有效迭代器；这是原 `POSITION` 语义容易出错的地方，须逐处核对。
- 每批次门禁：G1 + G2 + G3 + G4；3C/3D 另加 ED2K 稳定吞吐与 BT 本机上传下载压测。
- 完成判定：全仓 `CListCompat`=0、`CAtlMapCompat`=0、`POSITION`=0、`new ...::const_iterator`=0。

---

## 第 8 章 阶段 4：C++ 高级特征与平台 API 的长期收敛

`initial.md` 对高级特征的表述是「绝对禁用……已经在用的应该逐渐重构」，即**新增代码零容忍、旧代码渐进收敛**。以下按投入产出与风险排序，不设强制期限，须逐项获得用户确认后执行。

1. **虚函数 541 处 / 100 文件、多重继承 3 处**：它们是 `CDownloadTransfer`、`CNeighbour`、`CUploadTransfer`、`CG2Packet` 等协议多态状态机的骨架。强行一次性去虚函数会破坏稳定性且违反「不负面影响的上传和下载功能」硬约束。建议策略：新代码禁止新增虚函数与多重继承；按协议簇用显式状态枚举 + 函数表逐步替换最热的 2–3 个基类，每次独立评估。
2. **运算符重载 185 处 / 64 文件**：区分「比较器语义」（如 `WStringCompareNoCase::operator()` 是仿函数而非运算符重载）与真正的 `operator==/=/+` 重载；优先清理隐式转换与算术重载，保留可读性高且无副作用的相等比较。
3. **模板元编程 / 策略模板**：`CDownloadTransferHTTPT<bSSL>`、`Hashes/StoragePolicies.hpp` 等属于编译期协议分派，直接消除会牺牲代码复用或引入重复实现；建议仅在确认编译器/标准统一后做等价简化。
4. **Win32 文件 API 的跨平台收敛**：在 2C 稳定后，评估 `uv_fs_*` 对缓存、异步、共享模式与 64 位偏移的覆盖度；若无法等价，保留原生 Win32 调用并文档化为 Windows 平台约束，不以自建兼容层替代。
5. **体积与依赖守门**：阶段 4 任何改动前后对比 MinSizeRel 体积与 `dumpbin /DEPENDENTS`，确保「最小生成」「静态链接」不退化。

---

## 第 9 章 可执行验证门禁与一键核对表

### 9.1 双配置构建（PowerShell 原生设置工具链环境）

```powershell
$msvc = "D:\tools\dev\ide\Community\VC\Tools\MSVC\14.52.37025"
$sdk  = "D:\Windows Kits\10"; $ver = "10.0.26100.0"
$env:PATH = "$msvc\bin\Hostx64\x64;D:\tools\dev\clang\bin;D:\tools\dev\cmake\bin;$env:PATH"
$env:INCLUDE = "$msvc\include;$sdk\Include\$ver\ucrt;$sdk\Include\$ver\um;$sdk\Include\$ver\shared"
$env:LIB = "$msvc\lib\x64;$sdk\Lib\$ver\ucrt\x64;$sdk\Lib\$ver\um\x64"
& "D:\tools\dev\cmake\bin\cmake.exe" --build "G:\Shareaza\cmake-build-atl-minsizerel-pdb" --config MinSizeRel
& "D:\tools\dev\cmake\bin\cmake.exe" --build "G:\Shareaza\cmake-build-atl-debug" --config Debug
```
（不使用 `vcvars64.bat` / `nmake` 直接调用，避免 PATH 与执行策略问题。）

### 9.2 clang64 全量语法闸门

```bash
CLANG="D:/tools/dev/MinGW/msys64/clang64/bin/clang++.exe"
FLAGS="-std=c++20 -fsyntax-only -w -fms-extensions -DUNICODE -D_UNICODE -DWIN32 -D_WINDOWS -D_SHAREAZA -DSHAREAZA_USE_VCPKG -DHASHLIB_STATICLIB -DMINIUPNP_STATICLIB -DZLIB_STATIC -DZLIB_WINAPI -D_FILE_OFFSET_BITS=64 -D_SCL_SECURE_NO_WARNINGS -D_WINSOCK_DEPRECATED_NO_WARNINGS -IG:/Shareaza/cmake-build-atl-minsizerel-pdb/shareaza -IG:/Shareaza/HashLib -IG:/Shareaza/vcpkg_installed/x64-windows-static/x64-windows-static/include -IG:/Shareaza/vcpkg_installed/x64-windows-static/x64-windows-static/include/miniupnpc"
ERR=0; N=0
for f in $(find shareaza HashLib -name '*.cpp' | sort); do
  N=$((N+1))
  "$CLANG" $FLAGS "$f" > /tmp/clang_gate.out 2>&1 || { ERR=$((ERR+1)); echo "FAIL $f"; head -12 /tmp/clang_gate.out; }
done
echo "DONE files=$N errors=$ERR"   # 期望 DONE files=134 errors=0
```

### 9.3 功能回归与五协议续传

- `python -u .workbuddy/regression.py` → `DOWNLOAD=PASS UPLOAD=PASS SHUTDOWN=PIPE_SHUTDOWN RC=0`
- `python -u .workbuddy/magnet_test.py` → `MAGNET_GATE PASS`
- `python -u .workbuddy/resume_test_server.py`（后台）+ `python -u .workbuddy/resume_test.py` → `HTTP=PASS HTTPS=PASS FTP=PASS FTPS=PASS FTPSI=PASS`（5 MiB 文件、单次响应限 2 MiB、SHA256 校验）
- 涉及 BT/ED2K 的批次：按既有 `.workbuddy/bt_real_seeder.py` 与 eMule 本机联调流程，确认 ED2K 稳定 4.6–5.0 MB/s、eMule 显示 `Shareaza v2.7.2`、无崩溃。

### 9.4 一号链接验收（`initial.md` 指定）

```
magnet:?xt=urn:bitprint:PJRBGAZHZYSWFJJTGK7G7CINPOG4ACXM.B6YEYQHF2K4UMSFFWR4MVK6MTUTQ52MXRMTQVJA&xt=urn:ed2khash:e465db484c7ee2f5737af018b92a5e69&dn=Shareaza_2.7.10.2_x64.exe&xl=7437220
```
判定：`rc=0`、通过 `IPC_SHUTDOWN` 优雅退出、无崩溃与 Assertion、下载与上传功能正常。

### 9.5 提交前核对表

- [ ] G1 双配置 `[100%] Built target Shareaza`
- [ ] G2 `DONE files=134 errors=0`
- [ ] G3 HTTP/IPC/磁力链回归 PASS
- [ ] G4 一号链接（以及适用时的五协议续传 / ED2K 联调）PASS
- [ ] `dumpbin /DEPENDENTS` 无第三方 runtime DLL，MinSizeRel 体积无异常增长
- [ ] 本批次 diff 仅含预期文件，无 `NUL` 之类误生成文件，无用户配置改动
- [ ] `git commit` + `git tag opt-phaseN-batchM`

---

## 第 10 章 执行顺序建议与决策点

1. **推荐从阶段 0 开始**：先做批次 0A（8 处 `#pragma comment(lib)` + `afxres.h`）与 0B（路径参数化 + C++ 标准统一），零业务风险，立即消除一批 MSVC 专有特征。
2. **随后按 1A → 1B → 1C → 1D → 2A → 2B → 2C → 2D → 3-0 → 3A~3E 顺序推进**，其中 3-0（`POSITION` O(n)→O(1) 与堆迭代器消除）建议提前至阶段 2 之后立即执行，独立收益最高。
3. **阶段 4 不自动执行**：虚函数/运算符重载/模板策略涉及架构取舍，须逐项确认，且不得为追求「零特征」而牺牲上传下载稳定性。
4. **每阶段【一号链接】验收**：按用户要求，每一阶段完成都必须执行第 9.4 节的一号链接功能验证，记录 `rc=0`、优雅退出、无崩溃后才进入下一阶段；任何阶段出现稳定性回退立即按检查点回滚。
5. **本计划不修改代码、不执行测试、不提交 git**；确认执行哪个阶段后再按第 9 章门禁逐批实施。
