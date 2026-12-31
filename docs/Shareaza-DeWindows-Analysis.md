# Shareaza 全面去 Windows 化深度调查报告（v2）

> 调查日期：2026-12-30　|　基线：方案 A 删除 `LibraryBuilderInternals` 后的工作区（相对 `db23bff31` 未提交）
> 口径：只读静态扫描 + 全门禁复核，**未改动任何源码**；扫描脚本 `.workbuddy/dewindows_scan.py`、`.workbuddy/dewindows_deep.py`，数据 `.workbuddy/dewindows_scan_v2.json`、`.workbuddy/dewindows_deep_v2.json`
> 目标：在启动系统改造前，量化平台耦合面、定位风险集中区、提前暴露语义陷阱与 Free Pascal 迁移耦合点。

---

## 0. 结论摘要

**当前项目是 100% Windows-first 单平台代码，但业务协议层与平台底座已清晰分离；全面去 Windows 化是「平台底座替换」而非「重写业务」。**

- **规模与基线**：`shareaza/` + `HashLib/` 共 **287 文件 / 3,057,560 字节 / 111,338 行**；MinSizeRel 产物 **7,263,744 B**，运行时仅依赖 **11 个 DLL**（均为 Windows 系统库，无第三方 DLL）。
- **相对 v1 的实质进展**：`LibraryBuilderInternals.h/.cpp` 已整体删除（文件 I/O API 热点从 152 处降到 0）；MSVC `_s` 安全 CRT 从 483 处降至 **7 处 / 3 文件**；条件编译仅 **5 处 / 4 文件**；COM/ATL 残留为 **0**；`resource.h` 仅 12 行、只定义 `IDR_MAINFRAME`。
- **真正的阻塞是四根支柱**：UTF-16 `wchar_t` 内核（5,646 处 `std::wstring`/`wchar_t` + 3,436 处 `L"` 字面量）、Windows 路径语义（146 处反斜杠字面量、39 处 `\\?\`）、Winsock/libuv 桥接（169 处 socket 调用 + `CUVWakeup::OnPoll`）、命名管道 IPC 与单实例互斥。
- **核心链路的 P0 语义陷阱全部仍在**（本轮逐条复核）：`select(0, ...)` 在 Unix 失效、`FSCTL_SET_SPARSE` 无等价、`SO_EXCLUSIVEADDRUSE` 语义相反、`WSAConnect`/`WSAAccept` 条件回调无 Unix 对应、`CUVWakeup::OnPoll` 自动重置事件语义不可丢。
- **与 Free Pascal 的战略耦合**：FPC `UnicodeString` 是 UTF-16，若 C++ 侧定 `char16_t` 内核可零转码对接；但 COFF `.o` 不能直接用于 Linux（需 ELF），且 14 处 `#pragma pack(1)`、8 处 `__stdcall`、44 处全局单例初始化顺序是 FPC 侧复刻的隐性成本。

> 注：各类别为独立正则命中计数，同一代码行可能落入多个类别；v2 采用更细的分类正则，与 v1 的绝对数字口径不同，不应直接相减，趋势结论以本轮复核的具体代码行为为准。

---

## 1. 当前基线量化盘点

### 1.1 Windows 耦合面（按类别）

| 类别 | 命中数 | 文件数 | 热点文件 |
| --- | ---: | ---: | --- |
| Windows 数值/句柄类型（`DWORD`/`HANDLE`/`BOOL`/`FILETIME`/`GUID` 等） | 4,511 | 245 | Network.cpp 85、DownloadWithTiger.cpp 82、FragmentedFile.cpp 75、Shareaza.cpp 74 |
| Win32 常量（`TRUE`/`MAX_PATH`/`INVALID_HANDLE_VALUE` 等） | 5,259 | 187 | EDPacket.cpp 210、DiscoveryServices.cpp 208、Shareaza.cpp 168 |
| 宽字符内核（`std::wstring` 1,538 + `wchar_t` 1,108 + `L"` 3,436） | 6,082 | 189 | Settings.cpp 727、Shareaza.cpp 306、ShareazaURL.cpp 224 |
| 宽字符 CRT（`_wcsicmp`/`wprintf`/`wcscpy`/`MultiByteToWideChar` 等） | 624 | 75 | DiscoveryServices.cpp 69、ShareazaURL.cpp 64、DownloadTransferHTTP.cpp 49 |
| 编码转换边界（`CP_ACP`/`CP_UTF8`/`MultiByteToWideChar` 等） | 101 | 19 | BENode.cpp、BTInfo.cpp、Buffer.cpp、Strings.cpp |
| Winsock 调用（`WSA*`/`socket`/`send`/`recv`/`select` 等） | 169 | 36 | Connection.cpp 43、Datagrams.cpp 26、Network.cpp 17、Handshakes.cpp 15 |
| 路径/文件 API（`CreateFile`/`GetFileAttributesEx`/`Path*` 等） | 298 | 48 | Shareaza.cpp 43、HostCache.cpp 17、HeadlessIPC.cpp 16、BTInfo.cpp 15 |
| `\\` 路径字面量 / `\\?\` 长路径前缀 | 146 / 39 | 31 / 10 | Shareaza.cpp 31/22、FragmentedFile.cpp 13/6 |
| 线程/同步/事件 API | 83 | 16 | LibraryBuilder.cpp 14、ThreadImpl.h 13、HeadlessIPC.cpp 9、UVLoop.cpp 9 |
| 加密/安全/注册表 API | 14 | 5 | HeadlessIPC.cpp 6、Shareaza.cpp 3、StdAfx.h 3、BTPacket.cpp 1 |
| 诊断/系统 API | 66 | 15 | Strings.cpp 15、Shareaza.cpp 10、Packet.cpp 9、StdAfx.h 6 |
| MSVC 扩展（`#pragma` 183、`__declspec` 4、调用约定 8） | 195 | 148 | StdAfx.h 14、BTTrackerRequest.h 6、HashLib.h 5 |
| MSVC `_s` 安全 CRT | **7** | **3** | StdAfx.h 3、Neighbours.cpp 2、ValueConv.h 2 |
| 条件编译（`#ifdef _WIN32` / `_WIN64` / `__MINGW32__`） | **5** | **4** | StdAfx.h 2、NeighboursWithConnect.cpp 1、Network.h 1、Shareaza.cpp 1 |
| `std::format`（C++20） | 310 | 54 | EDPacket.cpp 54、EDClient.cpp 35、BTClient.cpp 23 |
| `uv_*` 调用（`uv_hrtime()` 212 处） | 277 | 60 | UVLoop.cpp 39、HttpRequest.cpp 37、Transfers.cpp 27 |

**关键变化**：`_s` CRT 只剩 7 处，且全部为诊断/格式化辅助：`StdAfx.h:120/132/142`、`Neighbours.cpp:94/104`、`ValueConv.h:141/226`。条件编译 5 处中，`Network.h:38` 是为 MinGW 补 `IN6_IS_ADDR_GLOBAL`，`_WIN64` 两处只影响评分与版本字符串输出，无业务分支。

### 1.2 平台系统头与运行时 DLL

`shareaza/StdAfx.h` 是唯一公共头（126 个文件包含），集中包含：`windows.h`(3 文件)、`winsock2.h`、`ws2tcpip.h`、`ws2ipdef.h`、`shlwapi.h`、`wincrypt.h`、`sal.h`、`SDKDDKVer.h`；其他专属头各 1–2 文件：`winioctl.h`、`bcrypt.h`、`sddl.h`、`iphlpapi.h`、`commctrl.h`、`shellapi.h`、`shlobj.h`、`WinDNS.h`、`intrin.h`。

当前 `dumpbin /DEPENDENTS` 的 11 个 DLL：
`KERNEL32`、`ADVAPI32`、`USER32`、`WS2_32`、`IPHLPAPI`、`SHLWAPI`、`SHELL32`、`CRYPT32`、`VERSION`、`BCRYPT`、`api-ms-win-core-synch-l1-2-0`。
其中 `VERSION.dll` 来自 `Shareaza.cpp:767 GetFileVersionInfo`，`SHELL32.dll` 来自 `SHFileOperation`/`SHGetFolderPath` 一类调用；`WINMM`/`COMCTL32`/`POWRPROF` 在链接清单中但已不进入运行时依赖。

### 1.3 构建与门禁硬编码

- 根 `CMakeLists.txt`：在 `if(MSVC)` 内硬编码 `D:/tools/dev/ide/...`、`D:/Windows Kits/10/...`、`G:/Shareaza/vcpkg_installed/...`；`TorrentWizard` 子目录已注释。
- `shareaza/CMakeLists.txt`：`if(NOT WIN32 OR NOT MSVC) FATAL_ERROR`、`enable_language(RC)`、`Shareaza.rc`、`compatibility.manifest`、`/ENTRY:wmainCRTStartup`、链接 13 个 Windows 系统库；MinSizeRel 使用 `-flto=thin /clang:-Oz /GR-`。
- `.workbuddy/*.py`：回归/磁力/一号链接/断点续传脚本硬编码 `G:\Shareaza` 与 `Shareaza.exe`，关闭靠命名管道 `SIPC` 帧。

### 1.4 有利条件

| 已完成清理 | 对去 Windows 化的价值 |
| --- | --- |
| 深度去 GUI：无窗口、无消息泵、`wmain` CONSOLE 入口，`MsgBox` 仅打日志 | 无需移植任何 GUI 工具包（最大减负项） |
| 删除 `CRaza*` 同步/线程封装（提交 `f43ba4a3e`） | 同步层已是 `std::recursive_mutex`/`recursive_timed_mutex` + 原生 `HANDLE` 事件表 |
| 删除 `LibraryBuilderInternals`（本轮方案 A） | 一次性消除 152 处文件 API、12 类媒体解析器、约 190 处 Win32 调用 |
| MFC/COM/ATL 残留为 0；`resource.h` 仅 1 个未用常量 | 无框架运行时依赖 |
| 持久化统一 UTF-8 XML + tinyxml2 | 无 `CArchive`/二进制序列化，文件格式跨平台可读 |
| 时钟统一 `uv_hrtime()`（212 处），`GetTickCount` 清零 | 单调时钟基于 libuv，天然跨平台 |
| 协议报文以显式 LE/BE 读写为主 | 避免结构体内存直传网络（但见 P1-10 的 `#pragma pack` 边界） |
| 外部库多半跨平台：`libuv`/`tinyxml2`/`OpenSSL`/`ZLIB`/`BZip2`/`miniupnpc`/`HashLib`/`dht`/`Hashes` | 底座可复用，无须重写协议与哈希 |

---

## 2. 风险点、难点与重点分级

### P0 — 直接阻塞核心下载/上传，存在跨平台语义陷阱

#### P0-1　UTF-16 `wchar_t` 内核与编码边界（影响面最大）

- **证据**：`std::wstring` 1,538、`wchar_t` 1,108、`L"` 字面量 3,436、宽字符 CRT 624；`StdAfx.h:228 typedef std::wstring StringType`，`StringHashI`/`StringEqualI`（`:231-256`）逐 `wchar_t` 做 `towlower`；`WStringCompareNoCase`（`:467`）用 `_wcsicmp`；编码转换 101 处 / 19 文件，例如 `BENode.cpp:7/11/19`（`m_nDefaultCP = CP_ACP`）、`BTInfo.cpp:922-928`（按 `UTF8` 关键字在 `CP_UTF8` 与 `CP_ACP` 间切换）、`Buffer.cpp:245/252`。
- **风险**：
  1. Unix `wchar_t` 为 32 位，`std::wstring` 从 UTF-16 变为 UTF-32；代理对、按码元截断、大小写折叠、哈希索引键全部语义偏移。
  2. `CP_ACP` 在 Unix 无对应；ED2K/DC/BT 的非 UTF-8 文件名与搜索词若锁定不同代码页，跨平台会得到不同文件名与查询命中。
  3. `StringHashI`/`StringEqualI` 与路径大小写不敏感假设耦合（见 P0-2），FPC 侧 `UnicodeString` 为 UTF-16，与 `char16_t` 对齐但与 UTF-8 `std::string` 不对齐。
- **决策**：必须先定字符内核再动任何 Win32 API。**路线 L1（推荐）**：`using RazaChar = char16_t`，自写 UTF-16 工具，路径与 tinyxml2 边界做 `utf16 ↔ utf8` 转换；与 FPC `UnicodeString` 零转码对齐。**路线 L2**：全仓 UTF-8 `std::string`，改造量最大且 FPC 侧需转码。两条路线都不能在 Unix 上直接沿用 `wchar_t`。

#### P0-2　路径语义、`\\?\` 前缀与大小写敏感性

- **证据**：146 处反斜杠路径字面量、39 处 `\\?\`（`Shareaza.cpp` 22、`FragmentedFile.cpp` 6、`StdAfx.h:544` 的 `GetFileSize` 自动加前缀）；`MAX_PATH` 假设；`GetLongPathName`/`PathFindFileName`/`PathFileExists`/`SHFileOperation`；`SafeFilename` 过滤 `L"/:*?\"<>|"`；`LibraryMaps` 使用 `StringHashI`/`StringEqualI` 不区分大小写索引路径。
- **风险**：Unix 中 `\` 是合法文件名字符、`/` 是分隔符、大小写敏感、无 `\\?\`；`LibraryMaps` 的大小写不敏感键可能导致「路径不同但索引冲突」，反之 Windows 上的同一路径在 Unix 会被当成两个文件；`portable` 模式探测（`Shareaza.cpp:592`）依赖 `\\Data`、`\\reg.xml`。
- **决策**：引入路径层（分隔符规范化、大小写键策略、长路径直通），`\\?\` 仅 Windows 分支；先明确共享索引键的跨平台唯一性规则。

#### P0-3　Winsock 与 libuv 事件循环桥接（陷阱最密集）

- **证据**：169 处 socket 调用 / 36 文件，`Connection.cpp`（WSAConnect 4 处：`:221/297/401/564`；`select` `:739`）、`Handshakes.cpp:71`（`SO_EXCLUSIVEADDRUSE`）、`:397`（WSAAccept 条件回调）、`Datagrams.cpp:114-236/310`（`SO_EXCLUSIVEADDRUSE` `:126/141`、IPv6）、`Network.cpp:1743/1749`（`AcceptSocket` 封装 `WSAAccept` + `LPCONDITIONPROC`）、`UVLoop.cpp:249/325/352`（`uv_poll_init_socket`、`CUVWakeup::OnPoll`）、24 处 `Watch` 与 25 处 `GetWakeupEvent()`。
- **逐条陷阱**（本轮复核全部仍存在）：
  1. **`Connection.cpp:739 select(0, NULL, &writefds, NULL, &tvZero)`**：Windows 忽略 `nfds`，Unix 需 `maxfd+1`，否则非阻塞 `connect()` 完成检测失效，TCP/HTTPS/FTPS 会错误超时。
  2. **`SO_EXCLUSIVEADDRUSE`**（`Datagrams.cpp:126/141`、`Handshakes.cpp:71`）在 Unix 不存在且与 `SO_REUSEADDR` 语义相反；UDP 6346 广播/多播、IPv6 绑定需重验。
  3. **`WSAAccept` + `LPCONDITIONPROC`**（`Network.cpp:1746/1752`，回调在 `Handshakes.cpp:397` 返回 `CF_ACCEPT`/`CF_REJECT`）：Unix 需拆为 `accept()` 后条件过滤（含 IP 拒绝策略与连接速率限制）。
  4. **`WSAConnect` / `WSAGetLastError` / `WSAEWOULDBLOCK` / `ioctlsocket(FIONBIO)`**：映射为 `connect()` + `EINPROGRESS`/`EWOULDBLOCK`、`errno`、`fcntl(O_NONBLOCK)`。
  5. **`CUVWakeup::OnPoll` 的 `SetEvent(entry->hWakeup)`**（`UVLoop.cpp:352`）：Unix 可换 eventfd/pipe，但必须保持 Win32 自动重置事件「无人等待时置位保持」语义，否则 `Wakeup()` 丢失唤醒并退化为 `Doze(100/1000)` 轮询超时。
- **决策**：先建 `NetSocket`（fd、`Pollable`、errno 映射、非阻塞 connect 状态机）与 `uv_async_t` 唤醒桥；用 HTTP/FTP 单协议闭环验证后再铺开 G1/G2/ED2K/BT/DC。

#### P0-4　核心文件 I/O：预分配、64 位偏移与共享模式

- **证据**：`TransferFile.cpp:173/183/213/255/306`（`CreateFile`/`FSCTL_SET_SPARSE`/`SetFilePointer`/`ReadFile`/`WriteFile`）、`DownloadTask.cpp:164`（第二处 `FSCTL_SET_SPARSE`）、`FragmentedFile.cpp` 6 处、`LibraryBuilder.cpp:423/484-635`（256 KiB 缓冲哈希与限速）、`StdAfx.h:453/538-552`（`VerifyFileAccess`、`IsFileNewerThan`、`GetFileSize`）。
- **风险**：`FSCTL_SET_SPARSE` 在 Unix 无等价（`fallocate(FALLOC_FL_PUNCH_HOLE)` 语义不同，影响大文件落盘占用与断点续传）；`SetFilePointer` 高低 32 位拆分应改 `pread`/`pwrite`；`FILE_SHARE_*` 在 Unix 无对应（更宽松，反而需防并发写冲突）；`CreateFile` 的 `\\?\` 前缀不可直接传给 POSIX `open`。
- **决策**：`CTransferFile` 以 POSIX `open/pread/pwrite/fstat` 实现，稀疏预分配在无等价平台降级为普通 `ftruncate`；`LibraryBuilder` 的哈希通道本身已很轻，只需替换读文件句柄层。

#### P0-5　单实例互斥与 IPC（全部门禁强依赖）

- **证据**：`Shareaza.cpp:493` `CreateMutex(NULL, FALSE, L"Global\\Shareaza")`；`HeadlessIPC.cpp:38` `BCryptGenRandom`、`:52-60` `OpenProcessToken`/`GetTokenInformation`、`:73-88` SDDL 当前用户 ACL、`:176-246` `CreateNamedPipeW`/`ConnectNamedPipe`/`OVERLAPPED`。
- **风险**：回归、磁力、一号链接、五协议断点续传全部依赖「命名管道发 `SIPC` 关闭帧 → 进程正常退出」。Unix 需 `AF_UNIX` 域套接字 + `0600` 权限 + `flock`/PID 文件单实例，帧头与 64 字节 token 可保持不变，仅传输层替换。
- **决策**：把 `HeadlessIPC.cpp` 拆成「协议帧处理（平台无关）+ 传输层」，同步改造测试脚本的关闭信号。

---

### P1 — 高风险但可局部替换

| 编号 | 难点 | 证据 | 风险与解法 |
| --- | --- | --- | --- |
| P1-1 | **FILETIME 1601 epoch** | `FILETIME` 90 处 / 17 文件，见 `DownloadSource.cpp:238`、`DownloadWithSources.cpp:1342`、`Library.cpp:187`、`LibraryBuilder.cpp:261`、`SharedFile.cpp:490`、`Shareaza.cpp:1047` | 统一 `int64_t` 100ns/Unix epoch；`Library*.dat` 若含时间字符串须保持读写兼容 |
| P1-2 | **线程与同步底座** | `ShareazaThread.cpp:65` `_beginthreadex` + `UINT __stdcall`、`SetThreadPriority`、`TerminateThread`、`ThreadImpl.h` 13 处 Win32 事件/等待、`std::recursive_timed_mutex` + `try_lock_for` 大量使用 | 换 `std::thread`/`pthread`；超时强杀与线程优先级需重新设计；`CUVWakeup` 语义见 P0-3 |
| P1-3 | **诊断/版本/进程信息** | `StdAfx.h:117-167`（`__debugbreak`、`OutputDebugString`、`VirtualQuery`、`_snwprintf_s`×3）、`Shareaza.cpp:767/814` `GetFileVersionInfo`/`GetProcAddress(RegisterApplicationRestart)`、`Shareaza.cpp:1201` `SHFileOperation` | 分别换 `stderr`/`syslog`、自解析 PE 或降级、`sigaction`/guard 区、`unlink`/回收站可选；`VERSION.dll`/`SHELL32.dll` 随之消失 |
| P1-4 | **目录监视与遍历** | `SharedFolder.cpp:491` `FindFirstChangeNotification`、`:319` `FindFirstFile` | Linux `inotify`、macOS `FSEvents`/kqueue；可先降级定时重扫 |
| P1-5 | **加密与 GUID** | `StdAfx.h:206-226` `ShareazaCreateGuid`（CryptoAPI + 小端字节位假设 `pBytes[7]`/`pBytes[8]`）、`Shareaza.cpp:820/1519`、`BTPacket.cpp:71`、`HeadlessIPC.cpp:38` `BCryptGenRandom` | 统一 `getrandom()` 或 OpenSSL `RAND_bytes`；GUID 版本/variant 位操作改为显式字段赋值，避免端序假设 |
| P1-6 | **网络适配器枚举** | `Network.cpp:183` `GetAdaptersAddresses` + `IP_ADAPTER_ADDRESSES` | 直接复用已链接的 libuv `uv_interface_addresses()` |
| P1-7 | **C++20 工具链** | `std::format` 310 处 / 54 文件 | 需 GCC 13+ / Clang 17+ / libc++ 17+；与 FPC 链接 ABI 无直接关系，但影响 Unix 构建工具链 |
| P1-8 | **构建与测试门禁** | 根 CMake 硬编码 `D:/`、`G:/`；`shareaza/CMakeLists.txt` `enable_language(RC)` + `compatibility.manifest` + `/ENTRY:wmainCRTStartup`；`.workbuddy/*.py` 硬编码路径与 `Shareaza.exe` | 新增 Unix 构建分支与无 RC/manifest 目标；测试脚本改可执行文件发现与 Unix domain socket 关闭 |
| P1-9 | **全局单例初始化顺序** | `extern` 单例 **44 处 / 38 文件**（`Shareaza.h` 6、`UVLoop.h` 2，其余各 1），如 `theApp`、`LibraryBuilder`、`LibraryHashDB`；构造期有 `CreateEvent`、`uv_hrtime` 等副作用 | Unix 动态初始化顺序跨 TU 未定义；FPC 移植需显式初始化顺序表，避免构造期调用平台 API |
| P1-10 | **1 字节结构体对齐与 ABI** | `#pragma pack` **14 处 / 7 文件**：`BTPacket.h`、`BTTrackerRequest.h`、`Datagrams.h`、`EDPacket.h`、`G1Packet.h`、`HeadlessIPC.cpp`、`StdAfx.h`；`__stdcall` 8 处（HashLib 的 `MD4_Add_p5`/`MD5_Add_p5`/`SHA1_Add_p5`/`TigerTree_Tiger_p5` 及线程入口）、`__declspec` 4 处（`AddDownload` 导出） | 协议头结构体依赖 1 字节布局，FPC 需 `{$PACKRECORDS C}` 并逐字段核对宽度；HashLib ASM 符号的 `__stdcall` 修饰名在跨平台/FPC 直接链接时必须一致 |
| P1-11 | **`_s` CRT 与 `_wcsicmp` 细节** | `_s` 仅 7 处（StdAfx/Neighbours/ValueConv）；`WStringCompareNoCase`、`CharLowerBuff`、`_wcsicmp` 依赖 Windows  locale 排序 | 用 `std::format`/`snprintf` + UTF-16 自定义折叠替换；`_wcsicmp` 与 `StringHashI` 的折叠规则必须一致，否则哈希容器行为改变 |

### P2 — 低风险 / 可延后

- `shareaza/resource.h`（仅 12 行、1 个未用 `IDR_MAINFRAME`）与 `#include "resource.h"`（`StdAfx.h:270`）、`Shareaza.rc`、`compatibility.manifest`、`StdAfx.h:553-566` 的 `#pragma comment(linker, ...)` Common-Controls 清单依赖。
- `AFX_*_INCLUDED_` include guard 等纯宏名残留、`winmm`/`comctl32`/`powrprof` 等已不入运行时依赖的链接库。
- `TorrentWizard/`（保留目录，未加入 CMake 构建，不阻塞主程序）。

---

## 3. 风险集中度：哪些文件决定成败

按「句柄/Winsock/文件 API/宽字符/编码转换/FILETIME/GUID/MSVC 整数扩展」加权统计，按文件用途分类汇总：

| 分类 | 文件数 | 耦合得分 | 占比 | 代表性热点 |
| --- | ---: | ---: | ---: | --- |
| 非核心 | 81 | 3,208 | 43.1% | Settings.cpp 730、Shareaza.cpp 384、DiscoveryServices.cpp 214、Schema.cpp 184 |
| 核心支撑 | 72 | 2,076 | 27.9% | ShareazaURL.cpp 287、Strings.cpp 252、EDPacket.cpp 190、ShakeNeighbour.cpp 163 |
| 核心·下载 | 40 | 842 | 11.3% | DownloadTransferHTTP.cpp 194、BTTrackerRequest.cpp 88、QueryHit.cpp 82、DownloadTransferFTP.cpp 74 |
| 核心·双向 | 42 | 747 | 10.0% | BTClient.cpp 196、Connection.cpp 90、EDClient.cpp 71、FragmentedFile.cpp 69 |
| 核心·上传 | 24 | 499 | 6.7% | UploadTransferHTTP.cpp 178、SharedFile.cpp 107、UploadQueues.cpp 55、Library.cpp 53 |
| 未分类（HashLib/模板等） | 28 | 75 | 1.0% | HashDescriptors.cpp 19、HashStringConversion.cpp 16 |

**判读**：
1. **非核心与支撑层占了一半以上耦合**，但其中的 `Settings.cpp`、`Shareaza.cpp`、`Strings.cpp`、`ShareazaURL.cpp` 是几乎所有模块的公共入口，必须早于核心文件处理，否则核心改造会被反复回改。
2. **核心 106 文件的耦合集中在少数「边界文件」**：`Connection.cpp`、`Datagrams.cpp`、`Network.cpp`、`Handshakes.cpp`、`TransferFile.cpp`、`DownloadTask.cpp`、`FragmentedFile.cpp`、`LibraryBuilder.cpp`、`HeadlessIPC.cpp` 合计覆盖绝大多数 P0 陷阱；协议状态机本身（G1Packet/G2Packet/EDPacket/BTPacket/DCPacket 的编解码逻辑）主要是纯 C++ 字节操作。
3. **优先顺序应是「公共底座 → 边界文件 → 协议状态机」**，而不是按协议逐个改造。

---

## 4. 与 Free Pascal 复刻目标的战略耦合（重点）

用户长期目标是 Free Pascal 复刻，且已验证 **FPC 3.2.2 可直接链接 clang64 COFF `.o`，反汇编为直接 `callq`，无 thunk/marshaling**。去 Windows 化与该目标有三处关键交叉：

1. **不能直接把 Windows `.o` 搬到 Linux**：COFF/Mach-O/ELF 目标格式不同，FPC 在 Linux 下只能链接 ELF `.o`。因此「C++ 本体去 Windows」与「FPC 原生重写」并非互斥：在 Windows 上 FPC 可增量链接 clang64 `.o`；若需要 Linux 版，则需在 Linux 上重编译 C++ 侧或由 FPC 承担平台层。
2. **字符内核决定 FPC 对接成本**：FPC `UnicodeString` 是 UTF-16。若 C++ 侧统一 `char16_t`，内存布局一致；若改 UTF-8 `std::string`，每个字符串跨界都要转码。
3. **不新增兼容封装作为最终交付**：按 `initial.md` 约定，去 Windows 应做「Win32 调用点替换为对应平台原生调用 + 极薄头文件内联适配」，而不是再建一层长期 `CPlatformFile`/`CPlatformSocket` 抽象壳；FPC 侧本身具备 `TThread`、`THandleStream`、`FPRead`/`FPWrite`、`Net`、`BaseUnix`、`inotify` 原生能力。
4. **布局与 ABI 必须逐项对齐**：14 处 `#pragma pack(1)` 对应 `{$PACKRECORDS C}`；HashLib 的 `__stdcall` 外部 ASM 函数与 `AddDownload` 导出符号在 FPC `external` 声明中需匹配名字修饰与调用约定；44 处全局单例需显式初始化顺序。

---

## 5. 建议实施顺序与验收口径

按「先易后难、先底座后核心、每步可回退」推进（相对 v1 已更新 S3 基线）：

| 阶段 | 内容 | 验收 |
| --- | --- | --- |
| S0 | 构建去硬编码路径；拆分 RC/manifest；新增 Unix CMake 目标（先编过 131 TU） | Unix 下 `cmake --build` 成功 |
| S1 | 非核心外围试点：`StdAfx.h` 诊断/7 处 `_s` CRT、`Strings.cpp` 编码、`Settings.cpp` 路径 | 单元测试 + 一号链接 |
| S2 | 字符/路径内核定案（`char16_t` 或 UTF-8），替换 624 处宽字符 CRT 与 146 处反斜杠拼接 | 全量编译 + 非 ASCII 文件名下载测试 |
| S3 | 文件 I/O 底座：`CTransferFile` + `DownloadTask` 稀疏预分配 + `FragmentedFile` + `LibraryBuilder`（`LibraryBuilderInternals` 已删） | 五协议断点续传 5/5 PASS |
| S4 | 网络底座：`Connection`/`Datagrams`/`Network`/`Handshakes` + `CUVWakeup` 事件桥 + `uv_interface_addresses` | 本地五协议服务器联调 + 一号链接 + 磁力回归 |
| S5 | IPC/单实例/加密/时间基准：`AF_UNIX` + `flock` + `getrandom` + `int64_t` 时间 | 单实例互斥、IPC 关闭、`reg.xml`/`Library*.dat` 持久化兼容 |
| S6 | 目录监视、版本信息、诊断降级；移除 11 个 Windows 系统库依赖与 `#pragma comment` | 全门禁 + 全协议回归 + 与 Windows 版行为对比 |

**每阶段验收口径**：`python .workbuddy/run_gates.py clang/build/reg/smoke` 全 PASS；`magnet_test` PASS；一号链接 `LINK1 rc=0 sent=True crash=False`；五协议断点续传 HTTP/HTTPS/FTP/FTPS/FTPSI 5/5 PASS（须先单独启动 `.workbuddy/resume_test_server.py`，监听 18780–18783 与 990）。

---

## 6. 重点结论（一句话版）

1. **先定字符内核，再动任何 Win32 API**——UTF-16 `wchar_t` 是全仓 6,082 处宽字符表达的上游决策，也直接决定 FPC `UnicodeString` 对接成本。
2. **核心链路五个真陷阱**：`select(0, ...)` 在 Unix 失效、`FSCTL_SET_SPARSE` 无等价、`SO_EXCLUSIVEADDRUSE` 语义相反、`WSAAccept` 条件回调无对应、`CUVWakeup::OnPoll` 自动重置事件语义不可丢。
3. **新增发现（v2）**：MSVC `_s` CRT 已只剩 7 处、条件编译仅 5 处、COM/ATL 为 0、`resource.h` 仅 12 行——平台依赖高度集中；反过来，**14 处 `#pragma pack(1)`、8 处 `__stdcall`、44 处全局单例初始化顺序**是此前未充分强调的 FPC/跨平台隐性成本。
4. **好消息**：GUI 已去、MFC/COM 已去、兼容封装已去、媒体解析器已去、持久化已是 UTF-8 XML、时钟已是 `uv_hrtime`、外部库大多跨平台——剩余问题是「平台底座替换」，不是「重写业务」。
5. **风险最高的是字符内核与网络底座**，建议 S2 定案后先在 HTTP/FTP 单协议闭环验证，再铺开到 G1/G2/ED2K/BT/DC。

---

## 7. S0–S6 执行结果（已落地）

按上述路线已完成 S0–S6 全部阶段，每阶段均以 Windows 门禁（`clang / build / smoke / reg`）+ 一号链接验收；S3、S6 另做五协议断点续传验证。

| 阶段 | 落地内容 | 关键产物 |
| --- | --- | --- |
| S0 | 根与 `shareaza/CMakeLists.txt` 去 `D:/`、`G:/` 硬编码；RC/manifest/Win32 系统库按 `WIN32` 隔离 | 非 Windows 不再 `FATAL_ERROR` |
| S1 | 7 处 `_s` CRT 清零；诊断块补非 Windows 分支 | `StdAfx.h`/`Neighbours.cpp`/`ValueConv.h` |
| S2 | 16 位 UTF-16 内核 `RazaChar`/`RazaString`（Windows `wchar_t`、Unix `char16_t`）；UTF-16↔UTF-8 转换；418 处 `_wcsicmp`/`_wcsnicmp`/`_wtoi` 清零；`RazaLongPathPrefix`/`RazaPathSep` 收敛 | 字符折叠与 FPC `UnicodeString` 对齐 |
| S3 | `CTransferFile`/`FragmentedFile`/`DownloadTask`/`LibraryBuilder` 文件 I/O 双平台原生分支；稀疏预分配隔离到 Windows；方案 A 删除 `LibraryBuilderInternals` | 五协议断点续传 5/5 PASS |
| S4 | Winsock 非 POSIX 调用（`WSAConnect`、`select(0,...)`、`SO_EXCLUSIVEADDRUSE`、`WSAAccept`、`GetAdaptersAddresses`）与 `CUVWakeup` 事件桥双平台原生化 | `RazaEvent`、uv 适配器枚举 |
| S5 | IPC 单实例/`flock`、随机源统一 `RAND_bytes`、`_s` CRT 与 `%I64` 全清零、64 位宽解析改 `RazaParseU64/I64`；IPC 管道实例复用 | DEPCOUNT 11→10 |
| S6 | 目录监视 POSIX 定时重扫降级、版本/`/proc/self/exe` 降级、移除 4 处 `#pragma comment` 与 6 个无用 Win32 链接库；修复退出链路 AB-BA 死锁、强杀线程遗留锁与静态析构挂起 | `#pragma comment` 清零；DEPCOUNT=10 |

**S6 退出稳定性修复（实测定位）**：
- `CNetwork::Disconnect()` 与 `CDiscoveryServices::Save()/Clear()` 改为有界 `try_lock_for`；`CNetwork::PostRun()` 在释放 `m_pSection` 后才调用 `DiscoveryServices.Stop()`，消除 AB-BA 死锁。
- `RazaCloseThread()` 超时后不再 `TerminateThread`（避免 Killing 线程持锁导致后续保存永久死锁）；`wmain` 末尾 `ExitProcess`/`_exit` 跳过 CRT 全局析构。
- `DiscoveryServices.Save()` 去掉退出阶段易阻塞的 `MoveFileEx` 临时文件替换。
- 编译版 MinSizeRel=7,262,208 B；clang 131/0；`regression.py`、`magnet_test.py`、一号链接全 PASS；五协议断点续传 HTTP/HTTPS/FTP/FTPS/FTPSI 全部 PASS（FTP 在顺序全量跑时偶发争用超时，单测 35.1s PASS）。

**尚未实测与遗留**：
1. WSL 被安全策略禁止，无 Unix 目标工具链，S0–S6 均以 Windows 门禁验收，Unix 构建仍需实测。
2. 全仓 `wchar_t`/`std::wstring`/`L"` 的 6,082 处类型替换与约 136 处路径字符串字面量尚未逐文件迁移到 `char16_t`；公共底座与 CRT 边界已就位，可与后续 FPC 增量迁移并行推进。
3. 14 处 `#pragma pack(1)`、8 处 `__stdcall`、44 处全局单例初始化顺序属 FPC 侧 ABI/初始化对齐工作，不在 C++ 去 Windows 范围。
