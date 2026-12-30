# Shareaza 2.7.10.6 — Free Pascal 完整复刻开发文档

> **文档定位**：本文是一份**自包含的实现规格说明书**。假定读者是一名初级程序员，**不阅读任何 C++ 源码、不接受任何口头指导**，仅凭本文与 Free Pascal 3.2.2（或更高版本）即可从零复刻出功能等价的 Shareaza 核心程序（全协议、全功能、控制台运行、无 GUI）。
>
> **配套插图**：`fpc-guide-figures/` 目录下 18 张矢量图（架构图、流程图、消息序列图、状态机、字节布局图、迁移路线图），文中以 `图 N` 引用。另提供自包含 HTML 阅读版 `Shareaza-FreePascal-Replication-Guide.html`。
>
> **基线信息**：源码 123 个 `.cpp` + 118 个 `.h/.hpp`（业务代码约 114,000 行）；外部库 `HashLib` / `Hashes` / `FileFragments` / `dht` 视为不可修改的黑盒；MinSizeRel 可执行文件 7,333,888 字节，仅依赖 12 个 Windows 系统 DLL。



---

## 目录

- [0. 阅读指南与复刻契约](#0-阅读指南与复刻契约)
- [1. 项目总览与总体架构](#1-项目总览与总体架构)
- [2. 运行模型、线程与同步](#2-运行模型线程与同步)
- [3. Free Pascal 工程、类型映射与外部库边界](#3-free-pascal-工程类型映射与外部库边界)
- [4. 配置系统（281 项默认值）](#4-配置系统281-项默认值)
- [5. 持久化目录与文件格式](#5-持久化目录与文件格式)
- [6. URL 与磁力链接解析](#6-url-与磁力链接解析)
- [7. 网络基础与传输层](#7-网络基础与传输层)
- [8. 全协议实现规格（逐协议）](#8-全协议实现规格逐协议)
- [9. 下载子系统功能实现](#9-下载子系统功能实现)
- [10. 上传子系统功能实现](#10-上传子系统功能实现)
- [11. 媒体库与元数据功能实现](#11-媒体库与元数据功能实现)
- [12. 搜索子系统功能实现](#12-搜索子系统功能实现)
- [13. 安全子系统功能实现](#13-安全子系统功能实现)
- [14. 作者补充：容易遗漏的关键细节](#14-作者补充容易遗漏的关键细节)
- [15. 构建、测试门禁与验收标准](#15-构建测试门禁与验收标准)
- [16. 逐文件复刻清单](#16-逐文件复刻清单)
- [附录 A：核心常量、枚举与协议码表](#附录-a核心常量枚举与协议码表)
- [附录 B：GGEP 与 G2 包类型全表](#附录-bggep-与-g2-包类型全表)
- [附录 C：281 项配置默认值完整表](#附录-c281-项配置默认值完整表)

---

## 0. 阅读指南与复刻契约

### 0.1 不可违背的复刻契约

| 编号 | 契约                | 说明                                                                                            |
| -- | ----------------- | --------------------------------------------------------------------------------------------- |
| C1 | **全协议保留**         | G1、G2、ED2K、BT、DC、HTTP、HTTPS、FTP、FTPS、FTPSI、Kademlia、UPnP、Discovery 一个都不能少                     |
| C2 | **外部库零改动**        | `HashLib`、`Hashes`、`FileFragments`、`dht` 通过 C ABI `.o` 直接链接，不修改其源码                            |
| C3 | **禁止兼容封装作为最终交付**  | 不为 MFC/STL/C++ 模板/RAII 制造长期兼容层；Pascal 侧用原生 `class`、原生 `TStringList`/`TList`、显式 `try..finally` |
| C4 | **禁止 RAII**       | 原始工程约定：所有 `new`/`delete`（Pascal: `New`/`Dispose`）显式成对，所有权交接点写注释                               |
| C5 | **无 GUI / 无 MFC** | 控制台子系统（`wmain`），无窗口、无消息泵；交互与退出信号经事件与命名管道                                                      |
| C6 | **单调时钟**          | 全部计时使用 `uv_hrtime()` 纳秒时钟，禁止 `GetTickCount()`                                                 |
| C7 | **单实例**           | 命名管道 + 当前用户 ACL + 64 十六进制随机令牌                                                                 |
| C8 | **UTF-16 宽字符内核**  | 内部路径/文件名/URL 使用 `UnicodeString`；网络字节流使用 UTF-8 或 ANSI 代码页                                      |

### 0.2 推荐阅读与实现顺序

1. 先读 [1–3 章] 建立总体架构与 Pascal 工程骨架，把 `NativeTypes`、`Sync`、`UVLoop`、`Registry`、`Settings` 五个基础单元编译通过。
2. 读 [4–5 章] 实现配置与持久化，使程序能空启动并正确保存 8 类数据文件。
3. 读 [6–7 章] 实现 URL 解析与连接/传输底座，用本地 HTTP 服务器验证第一个下载。
4. 按 [8 章] 逐协议实现（建议顺序：HTTP/HTTPS → FTP/FTPS → BT → ED2K → DC → G1 → G2 → Kademlia/UPnP）。
5. 读 [9–13 章] 补齐调度、片段、上传、媒体库、搜索、安全的联动。
6. 按 [15 章] 跑完整的 7 道验收门禁。

![图 1 总体分层架构](fpc-guide-figures/01-architecture.svg)

### 0.3 插图总索引

| 图号   | 文件                         | 内容                              |
| ---- | -------------------------- | ------------------------------- |
| 图 1  | `01-architecture.svg`      | 总体分层架构与 Pascal 单元对应             |
| 图 2  | `02-startup-sequence.svg`  | 启动与初始化消息序列                      |
| 图 3  | `03-ipc-sequence.svg`      | 单实例 IPC 与优雅退出序列                 |
| 图 4  | `04-thread-model.svg`      | 线程、libuv 事件循环与同步边界              |
| 图 5  | `05-download-flow.svg`     | 下载完整生命周期流程                      |
| 图 6  | `06-download-state.svg`    | `CDownloadTransfer` 状态机         |
| 图 7  | `07-protocol-stack.svg`    | 全协议栈与源码模块映射                     |
| 图 8  | `08-g1g2-handshake.svg`    | G1/G2 握手消息序列                    |
| 图 9  | `09-ed2k-sequence.svg`     | ED2K 服务器/客户端消息序列                |
| 图 10 | `10-bt-sequence.svg`       | BitTorrent Tracker/Peer/DHT 序列  |
| 图 11 | `11-dc-sequence.svg`       | DC++ Hub/客户端消息序列                |
| 图 12 | `12-http-ftp-sequence.svg` | HTTP/FTP 断点续传序列                 |
| 图 13 | `13-packet-layouts.svg`    | 核心协议报文字节布局                      |
| 图 14 | `14-library-search.svg`    | 媒体库索引与分布式搜索流程                   |
| 图 15 | `15-security-flow.svg`     | 安全规则判定流程                        |
| 图 16 | `16-persistence.svg`       | 持久化目录与文件结构                      |
| 图 17 | `17-fpc-migration.svg`     | 阶段迁移路线与验收                       |
| 图 18 | `18-fpc-abi.svg`           | Free Pascal 与外部 C `.o` 的 ABI 边界 |

---

## 1. 项目总览与总体架构

### 1.1 程序身份与版本常量

| 常量                   | 值                                 | 用途                                                 |
| -------------------- | --------------------------------- | -------------------------------------------------- |
| 产品名                  | `Shareaza`                        | —                                                  |
| 版本                   | `2.7.10.6`                        | 启动横幅 `Welcome to Shareaza 2.7.10.6 !`              |
| G1/G2 厂商码            | `RAZI`（4 字符）                      | G1/G2 `User-Agent`、GGEP `VC` 块                     |
| SmartAgent           | `iShareaza 2.7.10.6`              | HTTP 请求 `User-Agent`、G1/G2 握手 `User-Agent`         |
| ED2K ClientID        | `4`                               | 让原生 eMule 显示为 `Shareaza` 而非 `eMule Compat`         |
| BT PeerID 前缀         | `iS` + 版本字节 `0x02, 0x07`          | 即 `iS\x02\x07...`，后续 14 字节随机                       |
| HTTP_HEADER_MAX_LINE | `262144`（256 KiB）                 | 单条 HTTP 头最大长度，超限替换为 `#LINE_TOO_LONG#`              |
| SIZE_UNKNOWN         | `0xFFFFFFFFFFFFFFFF`（`QWord(-1)`） | 未知文件长度                                             |
| 数据根目录                | `<工作区>\AppData`                   | 由 `GetShareazaAppDataPath()` 返回；可通过 `reg.xml` 位置反推 |

### 1.2 协议 ID、名称与默认端口

```pascal
type
  TProtocolID = LongInt;
const
  PROTOCOL_ANY  = -1;
  PROTOCOL_NULL = 0;
  PROTOCOL_G1   = 1;
  PROTOCOL_G2   = 2;
  PROTOCOL_ED2K = 3;
  PROTOCOL_HTTP = 4;
  PROTOCOL_FTP  = 5;
  PROTOCOL_BT   = 6;
  PROTOCOL_KAD  = 7;
  PROTOCOL_DC   = 8;
  PROTOCOL_LAST = 9;
  PROTOCOL_SSL  = 10;
  PROTOCOL_FTPS = 11;
```

| ID | 名称          | 缩写    | 默认端口                          |
| -- | ----------- | ----- | ----------------------------- |
| 0  | (空)         | —     | 6346                          |
| 1  | Gnutella1   | G1    | 6346                          |
| 2  | Gnutella2   | G2    | 6346                          |
| 3  | eDonkey2000 | ED2K  | 4661                          |
| 4  | HTTP        | HTTP  | 80                            |
| 5  | FTP         | FTP   | 21                            |
| 6  | BitTorrent  | BT    | 6881                          |
| 7  | Kademlia    | KAD   | 4662                          |
| 8  | DC++        | DC    | 411                           |
| 9  | (未用)        | —     | 0                             |
| 10 | HTTPS       | HTTPS | 443                           |
| 11 | FTPS        | FTPS  | 990（隐式 TLS；显式 AUTH TLS 亦用 21） |

> **关键**：`Settings.Connection.InPort` 默认取 `protocolPorts[PROTOCOL_G2]` = **6346**；UPnP 会映射 G2 TCP/UDP 6346、G1 TCP 6346、ED2K TCP 4661/UDP 4662 等端口。

### 1.3 37 个全局单例（必须全部实现）

Pascal 中建议放在 `uGlobals.pas` 的 `var` 段，按依赖顺序初始化：

| 单例                  | 类型                   | 职责                         |
| ------------------- | -------------------- | -------------------------- |
| `theApp`            | `TShareazaApp`       | 应用入口、版本、互斥锁、主线程唤醒与退出标志     |
| `UVLoop`            | `TUVLoop`            | libuv 事件循环线程与任务队列          |
| `UVWakeup`          | `TUVWakeup`          | socket 就绪 → Win32 事件唤醒桥    |
| `Settings`          | `TSettings`          | 281 项配置加载/保存               |
| `Network`           | `TNetwork`           | Winsock、监听、连接、DNS、TLS、出站带宽 |
| `Datagrams`         | `TDatagrams`         | G2 UDP 收发、SGP 分片与确认        |
| `Security`          | `TSecurity`          | 安全规则与封禁                    |
| `HostCache`         | `THostCache`         | G1/G2/ED2K/DC/BT 主机缓存      |
| `DiscoveryServices` | `TDiscoveryServices` | 引导服务器/WebCache 更新          |
| `SchemaCache`       | `TSchemaCache`       | 46 套元数据 Schema             |
| `VendorCache`       | `CVendorCache`       | G1/G2 厂商代码表                |
| `MyProfile`         | `CGProfile`          | G2 个人资料                    |
| `QueryHashMaster`   | `CQueryHashMaster`   | 查询路由表主表                    |
| `Downloads`         | `CDownloads`         | 下载任务集合                     |
| `DownloadGroups`    | `CDownloadGroups`    | 下载分组                       |
| `Uploads`           | `CUploads`           | 上传集合                       |
| `UploadFiles`       | `CUploadFiles`       | 上传文件集合                     |
| `UploadQueues`      | `CUploadQueues`      | 上传队列与调度                    |
| `Transfers`         | `CTransfers`         | libuv 驱动的连接/传输集合           |
| `TransferFiles`     | `CTransferFiles`     | 传输文件句柄表                    |
| `Library`           | `CLibrary`           | 媒体库主对象与扫描线程                |
| `LibraryBuilder`    | `CLibraryBuilder`    | 哈希/元数据后台线程                 |
| `LibraryMaps`       | `CLibraryMaps`       | 路径/名称/哈希多键索引               |
| `LibraryDictionary` | `CLibraryDictionary` | 词项倒排索引                     |
| `LibraryFolders`  | `CLibraryFolders`    | 共享文件夹          |
| `LibraryHistory`  | `CLibraryHistory`    | 库变更历史          |
| `LibraryHashDB`   | `CHashDatabase`      | TigerTree 哈希库  |
| `Neighbours`      | `CNeighbours`        | G1/G2 邻居集合     |
| `Handshakes`      | `CHandshakes`        | 被动/主动握手连接      |
| `BTClients`       | `CBTClients`         | BT peer 集合     |
| `DHT`             | `CDHT`               | BT DHT 节点      |
| `TrackerRequests` | `CBTTrackerRequests` | Tracker 请求线程集合 |
| `EDClients`       | `CEDClients`         | ED2K 客户端连接     |
| `DCClients`       | `CDCClients`         | DC 客户端连接       |
| `CrawlSession`    | `CCrawlSession`      | G2 网络爬行        |
| `HubHorizonPool`  | `CHubHorizonPool`    | G2 Hub 视界池     |
| `SearchManager`   | `CSearchManager`     | 搜索任务管理         |
| `ResultFilters`   | `CResultFilters`     | 搜索结果过滤规则       |

### 1.4 五层架构与 Pascal 单元分组

```
┌─────────────────────────────────────────────────────────────────┐
│ 入口层   uMain, uApp, uCmdLine, uHeadlessIPC, uUVLoop           │
├─────────────────────────────────────────────────────────────────┤
│ 核心层   uNetwork, uDownloads, uUploads, uLibrary, uSecurity,   │
│          uSettings, uHostCache, uDiscoveryServices, uSchema     │
├─────────────────────────────────────────────────────────────────┤
│ 协议层   uNeighbours*, uG1Neighbour, uG2Neighbour, uEDNeighbour,│
│          uDCNeighbour, uBTClient, uDownloadTransfer*,           │
│          uUploadTransfer*, uDatagrams                           │
├─────────────────────────────────────────────────────────────────┤
│ 序列化   uG1Packet, uG2Packet, uGGEP, uEDPacket, uBTPacket,     │
│          uBENode, uDCPacket, uBuffer, uXML, uRegistry, uURL     │
├─────────────────────────────────────────────────────────────────┤
│ 持久化+库  AppData\*.dat / reg.xml  +  libuv/tinyxml2/OpenSSL/  │
│            zlib/bzip2/miniupnpc + HashLib/Hashes/FileFragments  │
└─────────────────────────────────────────────────────────────────┘
```

详见 **图 1** 与 **图 7**。

---

## 2. 运行模型、线程与同步


### 2.1 进程入口与启动序列

![图 2 启动与初始化消息序列](fpc-guide-figures/02-startup-sequence.svg)



入口是 `wmain(int argc, wchar_t** argv)`（Unicode 控制台），执行顺序：

1. `SetErrorMode(旧值 | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX)` —— 禁止系统错误弹窗。
2. `setvbuf(stdout, NULL, _IONBF, 0)` —— 无缓冲日志，保证测试脚本实时读到输出。
3. `SetConsoleCtrlHandler(ConsoleCtrlHandler, TRUE)` —— 捕获 `CTRL_C / CTRL_BREAK / CTRL_CLOSE / CTRL_LOGOFF / CTRL_SHUTDOWN`，全部调用 `theApp.RequestShutdown()` 并返回 `TRUE`。
4. `theApp.InitInstance()`；失败则直接 `ExitInstance()` 并返回。
5. `theApp.Run()`：主线程循环 `WaitForSingleObject(m_hMainWakeup, INFINITE)` → `ResetEvent` → `DrainMainTasks()`，直至 `m_bShutdownRequested == true`，随后调用 `ExitInstance()`。

`InitInstance()` 严格步骤（见 **图 2**）：

| 步 | 调用 | 说明 |
|---|---|---|
| 1 | `UVLoop.Start()` | 创建 Win32 事件 `m_hReady` → `uv_thread_create` → 等 `m_hReady` 无限等待 → 返回 `m_bReady`。**此步失败会导致全盘卡死**（libuv 无事件循环） |
| 2 | `InitResources()` | `GetSystemInfo`、版本号、SmartAgent、BT PeerID 版本字节、`CryptAcquireContext(PROV_RSA_FULL, CRYPT_VERIFYCONTEXT)`、`srand(uv_hrtime())`、取 `RegisterApplicationRestart` 函数指针 |
| 3 | `Settings.Load()` | 读取 `AppData\reg.xml`，填充 281 项默认值或覆盖值 |
| 4 | `ParseCommandLine()` | 单实例互斥 `Global\Shareaza`、参数解析 |
| 5 | `-?` 帮助分支 | 打印命令行选项后退出 |
| 6 | `ShowStartupText()` | 输出 `Welcome to Shareaza 2.7.10.6 !` 与 CPU 特性（仅 `!` 开头的行输出） |
| 7 | `Network.Init()` | WSAStartup、IPv4/IPv6 监听 socket、`UVWakeup.Watch`；失败弹消息并退出 |
| 8 | `PurgeDeletes()` | 清理延迟删除队列 |
| 9 | `SchemaCache.Load()` | 加载 ≥46 套 Schema（不足则退出）；若 `Settings.Library.SafeExecute` 为空则由 7 大类 Schema 的 filter 自动填充 |
| 10 | `VendorCache.Load()` → `MyProfile.Load()` → `Security.Load()` | 依次加载 |
| 11 | `QueryHashMaster.Create()` → `HostCache.Load()` → `DiscoveryServices.Load()` | 依次加载 |
| 12 | `Downloads.Load()` → `UploadQueues.Load()` → `Library.Load()` | 依次加载 |
| 13 | `m_bLive = true` → `HeadlessIPCStartServer()` | 启动命名管道服务 |
| 14 | 命令行文件/URL 分发 | 若有 `-destdir` 且 `AddDownloadString` 成功则不再走 `Open()` |
| 15 | `Settings.Save()` | 保存配置，返回 TRUE |

`ExitInstance()` 严格步骤：

1. `HeadlessIPCStopServer()`（先停 IPC，避免退出期间收新命令）
2. `DiscoveryServices.Stop()` → `Network.Disconnect()`
3. `LibraryBuilder.CloseThread()` → `Library.CloseThread()`
4. `Transfers.StopThread()` → `Downloads.CloseTransfers()`
5. `Uploads.Clear(FALSE)` → `BTClients.Clear()` → `DCClients.Clear()` → `EDClients.Clear()`
6. 若 `m_bLive`：`Downloads.Save()`、`DownloadGroups.Save()`、`Library.Save()`、`Security.Save()`、`HostCache.Save()`、`UploadQueues.Save()`、`DiscoveryServices.Save()`、`Settings.Save()`
7. `DiscoveryServices.Clear()`、`HostCache.Clear()`、`Downloads.Clear(true)`、`TrackerRequests.Clear()`、`Network.Clear()`
8. `Library.Clear()`、`CryptReleaseContext`、`UVWakeup.Clear()`、`UVLoop.Stop()`、关闭 `m_hMainWakeup`

> **注意**：不要清理 `SchemaCache`（静态析构顺序问题）；日志中必须出现 `Shutting down Shareaza network core...` 与 `Library successfully saved to: ...\Library1.dat` / `Library2.dat`，门禁脚本依赖这些关键字。

### 2.2 命令行参数规格

| 参数 | 含义 |
|---|---|
| `-destdir <path>` / `--destdir` / `-dest <path>` | 预览扫描并剥离；作为下载完成目标目录，触发 `AddDownloadString` 直达模式 |
| `-?` / `-help` | 显示帮助并退出 |
| `-nosplash` / `-nowarn` / `-wait` | 兼容旧参数（无界面下不改变流程） |
| `-hash` / `-starthash` | 启动时允许自动哈希媒体库 |
| `-task<action>` | 若已有实例，经 `IPC_SCHEDULER` 转发给首实例 |
| 位置参数（URL 或文件路径） | `FileOpen`；若带 `-destdir` 先按 URL 解析，失败则 `Open()` |

`CRazaCommandLineInfo::ParseParam` 语义：先对每个非 `-destdir` 参数调用 `ParseParamFlag`/`ParseParamNotFlag` 再调 `ParseLast`，最后 `ParseParam(NULL, FALSE, TRUE)`；当最后一个参数为文件名时将 `FileNew` 改为 `FileOpen`。

### 2.3 单实例 IPC 协议（图 3）

![图 3 单实例 IPC 与优雅退出消息序列](fpc-guide-figures/03-ipc-sequence.svg)



**互斥**：`CreateMutex(NULL, FALSE, L"Global\\Shareaza")`；`GetLastError()==ERROR_ALREADY_EXISTS` 表示非首实例。

**令牌文件**：`AppData\Data\Shareaza.ipc.token`（UTF-8 两行）：
```
<64 个小写十六进制字符，BCryptGenRandom 32 字节>\n
\\.\pipe\ShareazaIpc_<前 24 字符>\n
```
文件 ACL 使用 SDDL `D:P(A;;GA;;;<当前用户 SID>)` 通过 `SetFileSecurityW(..., DACL_SECURITY_INFORMATION, pSD)` 限定当前用户。**注意此调用是安全关键副作用，不能当作可删除的日志条件**。

**消息头**（`#pragma pack(1)`，共 76 字节）：
```c
char     m_szMagic[4];       // "SIPC"
uint32_t m_nCmd;             // 1=ADDDOWNLOAD, 2=OPEN, 3=SCHEDULER, 4=SHUTDOWN
char     m_szToken[64];      // 完整 64 字节 ASCII 十六进制令牌
uint32_t m_nPayloadBytes;    // ≤ 65536，UTF-16LE 字节数
// 紧随 payload（UTF-16LE 原样字节）
```
- `IPC_ADDDOWNLOAD` payload：`url\0destdir\0`（两段 UTF-16 字符串）
- `IPC_OPEN` payload：路径或 URL
- `IPC_SCHEDULER` payload：调度任务字符串
- `IPC_SHUTDOWN` payload：空；服务端直接 `theApp.RequestShutdown()`，不入队

**服务端**：`CreateNamedPipeW`（`PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED`、`PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS`、`PIPE_UNLIMITED_INSTANCES`、缓冲 `76+65536`），重叠 `ConnectNamedPipe` + `ReadFile`，轮询 `g_hStopEvent` 每 100 ms 避免无限期阻塞。连接读完**先建下一个监听实例再关闭当前实例**，消除窗口期。合法消息入队并 `theApp.SignalMainThread()`，主线程在 `DrainMainTasks()` 里 `HeadlessIPCPop` 执行。

**客户端**：`LoadClientToken` → `CreateFileW(pipe, GENERIC_WRITE, ..., OPEN_EXISTING, 0, NULL)`，最多重试 20 次每次 50 ms；`WriteFile` 整包。

### 2.4 线程、事件循环与同步（图 4）

![图 4 线程、事件循环与同步模型](fpc-guide-figures/04-thread-model.svg)



**libuv 事件循环（`uUVLoop.pas`）**：
- `UVLoop.Start()`：`CreateEvent(NULL, TRUE, FALSE, NULL)` → `uv_thread_create(ThreadThunk, this)` → `WaitForSingleObject(m_hReady, INFINITE)`；线程内 `uv_loop_init(&m_loop)` → `uv_async_init(&m_loop, &m_async, OnAsync)` → `SetEvent(m_hReady)` → `uv_run(&m_loop, UV_RUN_DEFAULT)`。
- `UVLoop.Post(fn, ctx)`：任务入 `deque`（mutex 保护）→ `uv_async_send(&m_async)`；`OnAsync` 中 `DrainQueue` 执行所有任务。
- `UVLoop.RunInLoop(fn, ctx)`：若已在 loop 线程直接执行；否则创建 `hDone` 事件，`Post(RunInLoopThunk, &ctx)`，`WaitForSingleObject(hDone, 5000)`，**此等待不可删除**，随后 `CloseHandle(hDone)`。
- `UVLoop.Stop()`：`m_bRunning.exchange(false)` → `Post(StopLoopThunk)` → 非 loop 线程 `uv_thread_join`。
- `CUVWakeup.Watch(SOCKET, HANDLE hWakeup, int events)`：经 `RunInLoop` 在 loop 线程创建 `uv_poll_t` 监视 socket；`OnPoll` 回调里 `SetEvent(hWakeup)`；`Unwatch`/`Clear` 对称关闭 handle。

**CThreadImpl 工作线程**（Pascal 用 `TThread` 原生实现，显式 `FreeOnTerminate=False`）：
`CNetwork`、`CDiscoveryServices`、`CLibrary`、`CLibraryBuilder`、`CHandshakes`、`CBTTrackerRequest`、`CHttpRequest`、`CDownloadTask`、`CThreadRunner`（组合封装回调）。

**锁顺序（避免死锁）**：
```
Network.m_pSection  →  Downloads.m_pSection  →  Transfers  →  Library.m_pSection  →  Uploads
```
持有任何锁时**禁止**调用 `UVLoop.RunInLoop`（同步等待可能反转锁序）；跨线程数据一律经 `Post` 异步投递。Pascal 用 `TRTLCriticalSection` + `InitCriticalSection`/`EnterCriticalSection`/`LeaveCriticalSection`/`DoneCriticalSection`，不可用 `TCriticalSection` 的隐式 RAII 作为跨模块边界。

**时间基准**：`uv_hrtime()` 返回纳秒 `uint64_t`；超时比较统一 `uv_hrtime() > m_tStart + 毫秒 * 1000000ull`。Pascal 可直接声明 `function uv_hrtime: QWord; cdecl; external 'libuv.a'`，或用 `QueryPerformanceCounter` 实现同等单调时钟（需与 libuv 回调使用同一基准）。

---

## 3. Free Pascal 工程、类型映射与外部库边界

### 3.1 基础类型映射表

| C++ | 大小 | Free Pascal | 备注 |
|---|---|---|---|
| `BOOL` | 4 | `LongBool` / `LongInt` | Win32 BOOL，0=FALSE，非零=TRUE |
| `uint8_t` / `BYTE` | 1 | `Byte` | — |
| `int8_t` | 1 | `ShortInt` | — |
| `uint16_t` / `WORD` | 2 | `Word` | — |
| `int16_t` | 2 | `SmallInt` | — |
| `uint32_t` / `DWORD` | 4 | `LongWord` / `DWord` | — |
| `int32_t` / `LONG` | 4 | `LongInt` | — |
| `QWORD` / `uint64_t` | 8 | `QWord` | — |
| `int64_t` | 8 | `Int64` | — |
| `wchar_t` | 2 | `WideChar` | UTF-16LE |
| `std::wstring` | — | `UnicodeString` | 与 `PWideChar` 互操作 |
| `std::string` | — | `AnsiString` / `RawByteString` | 网络文本 |
| `GUID` | 16 | `TGUID` | 与 Win32 API 一致 |
| `SOCKADDR_IN` | 16 | `TSockAddrIn` | `Winsock2` 单元 |
| `IN6_ADDR` | 16 | `TIn6Addr` | — |
| `HANDLE` | 8 | `THandle` / `PtrUInt` | Win64 指针大小 |
| `SOCKET` | 8 | `THandle` | Win64 句柄 |

### 3.2 结构体对齐与字节序

- 所有网络头结构必须 `packed record`（对应 `#pragma pack(1)`），例如 `GNUTELLAPACKET` = 23 字节、`ED2K_TCP_HEADER` = 6 字节、`IPCMessageHeader` = 76 字节。
- G1 长度、ED2K 长度、IP/port 列表为**小端 LE**；BT 整数与 G2 标签长度通常为**大端 BE**（G2 由 Flags bit0 指示）。
- Pascal 端显式写 `LEtoN`/`NtoLE`/`BEtoN`/`NtoBE`（`SysUtils` 提供 `LEtoN` 等），不要依赖主机字节序。

### 3.3 外部 C `.o` 直接链接（图 18）

![图 18 Free Pascal 与外部 C .o 的 ABI 边界](fpc-guide-figures/18-fpc-abi.svg)



实测结论（FPC 3.2.2 + clang64 `x86_64-w64-windows-gnu`）：
- `{$link 'native.o'}` + `cdecl; external;` + `{$PACKRECORDS C}` 可直接链接 COFF `.o`；反汇编为单条 `callq <symbol>`，**无 thunk、无 marshaling、无性能开销**（Win64 统一 Microsoft x64 ABI）。
- **CRT 边界是主要成本**：C 侧若引用 MSVCRT（`malloc`/`wcslen`），FPC 内置链接器读 `libmsvcrt.a` 报 `Illegal COFF Magic`；改用外部 `ld.lld.exe` 能链接但 CRT 未初始化，运行时 `Runtime error 216`。
- **解决方案**：外部库 `.o` 的 C ABI 导出函数尽量不依赖 CRT 堆；若必须依赖，统一由一侧初始化 CRT/堆，且**禁止跨边界释放内存**（C 分配只能 C 释放，Pascal `GetMem` 只能 Pascal `FreeMem`）；C++ 异常绝不可跨越 Pascal 边界。

**外部库清单与调用规模**：

| 库 | 被引用文件数 | Pascal 侧用途 |
|---|---|---|
| `libuv` | 56 | 事件循环、DNS 解析、定时器、socket poll、单调时钟 |
| `tinyxml2` | 27 | 全部 XML 持久化（`reg.xml`、`*.dat`、Schema） |
| `OpenSSL` (`libssl`/`libcrypto`) | 4 | HTTPS、FTPS、FTPSI、G2/BT TLS |
| `zlib` | 3 | G2/HTTP deflate、ED2K 压缩、THEX |
| `bzip2` | 1 | DC `files.xml.bz2` 文件列表解压 |
| `miniupnpc` | 1 | UPnP 端口映射 |
| `HashLib`/`Hashes` | 40 | SHA1、Tiger/TigerTree、MD4(ED2K)、MD5、BTH(SHA1)、GUID |
| `FileFragments` | 下载核心 | `Fragments::Range/List/Queue` 片段区间集合 |


### 3.4 Pascal 单元划分（建议 60 个单元对应 123 个 cpp）

```
基础层  uNativeTypes, uSync, uStrings, uBuffer, uValueConv, uUVLoop,
        uHeadlessIPC, uRegistry, uSettings, uXML, uNativeException
网络层  uConnection, uTransfer, uTransfers, uTransferFile, uPacket,
        uPacketBuffer, uNetwork, uDatagrams, uDatagram, uDatagramPart,
        uHandshake, uHandshakes, uHttpRequest, uZLibWarp
协议层  uG1Packet, uG2Packet, uGGEP, uEDPacket, uBTPacket, uBENode,
        uDCPacket, uQuerySearch, uQueryHit, uLocalSearch, uManagedSearch,
        uQueryHashTable/Group/Master, uQueryKeys, uRouteCache, uPongCache
邻居层  uNeighbour, uNeighbours*, uShakeNeighbour, uG1Neighbour, uG2Neighbour,
        uEDNeighbour, uEDClient, uEDClients, uDCNeighbour, uDCClient,
        uDCClients, uBTClient, uBTClients, uBTInfo, uBTTrackerRequest, uDHT
下载层  uShareazaFile, uDownloadBase, uDownloadWith*, uDownload, uDownloads,
        uDownloadSource, uDownloadTask, uDownloadTransfer, uDownloadTransferHTTP,
        uDownloadTransferFTP, uDownloadTransferBT, uDownloadTransferED2K,
        uDownloadTransferDC, uDownloadGroup, uDownloadGroups, uFragmentedFile
上传层  uUploadTransfer, uUploadTransfer*, uUploadFile, uUploadFiles,
        uUploadQueue, uUploadQueues, uUploads
功能层  uLibrary, uLibraryBuilder, uLibraryMaps, uLibraryDictionary,
        uLibraryFolders, uLibraryHistory, uHashDatabase, uSharedFile,
        uSharedFolder, uSchema, uSchemaCache, uSchemaMember, uMatchObjects,
        uSecurity, uSecureRule, uResultFilters, uHostCache,
        uDiscoveryServices, uMiniUPnP, uScheduler, uCrawlSession, uHubHorizon,
        uGProfile, uVendorCache, uShareazaURL, uApp, uMain
```

### 3.5 Pascal 骨架代码（可直接作为起点）

**基础类型与显式所有权约定**：
```pascal
unit uNativeTypes;
{$mode objfpc}{$H+}
interface
uses SysUtils, Windows, Winsock2;
const
  SIZE_UNKNOWN: QWord = High(QWord);
  VENDOR_CODE = 'RAZI';
  ED2K_CLIENT_ID = 4;
  BT_ID1 = 'i'; BT_ID2 = 'S';
  HTTP_HEADER_MAX_LINE = 256 * 1024;
type
  TProtocolID = LongInt;
  TGuidRaw = array[0..15] of Byte;
  TIPv4 = array[0..3] of Byte;
  TIPv6 = array[0..15] of Byte;
implementation
end.
```

**libuv 边界声明**：
```pascal
unit uUVBindings;
{$mode objfpc}{$H+}{$PACKRECORDS C}
interface
type
  uv_loop_t = record opaque: array[0..300] of Byte; end;
  uv_async_t = record opaque: array[0..120] of Byte; end;
  uv_poll_t = record opaque: array[0..150] of Byte; end;
  uv_thread_t = PtrUInt;
function uv_hrtime: QWord; cdecl; external 'libuv.a' name 'uv_hrtime';
function uv_loop_init(loop: Puv_loop_t): LongInt; cdecl; external 'libuv.a';
function uv_run(loop: Puv_loop_t; mode: LongInt): LongInt; cdecl; external 'libuv.a';
implementation
end.
```
> 上述 `opaque` 数组长度仅示意；实际移植时应按目标 libuv 版本头文件 `uv.h` 中 `sizeof(uv_loop_t)` / `uv_async_t` / `uv_poll_t` 精确定义，或在 C 侧提供一个极薄的 `extern "C"` 尺寸查询函数返回各结构真实字节数（这是**构建期常量查询**，不是运行时兼容封装）。

**命名管道 IPC 头（76 字节）**：
```pascal
type
  TIPCMessageHeader = packed record
    Magic: array[0..3] of AnsiChar;   // 'SIPC'
    Cmd: LongWord;
    Token: array[0..63] of AnsiChar;  // 64 hex chars
    PayloadBytes: LongWord;
  end;
```

### 3.6 强制编码规范（Pascal）

1. 所有 `New`/`GetMem` 在同单元 `Dispose`/`FreeMem`，写 `// owner: XXX, must free XXX` 注释；禁止 `TInterfacedObject` 隐式引用计数代替所有权。
2. 不用 `with`；不用默认参数省略关键所有权标志。
3. 所有资源句柄（`THandle`、`Puv_handle_t`、`SSL*`）使用 `try..finally` 显式关闭。
4. 字符串统一 `UnicodeString`；UTF-8 转换用 `TEncoding.UTF8`（`SysUtils`），严禁 `UnicodeString` 直接强转 `PAnsiChar`。
5. 异常不跨越 C `.o` 边界；每个外部回调用 `try..except` 吞掉并记录。

---

## 4. 配置系统（281 项默认值）

### 4.1 `reg.xml` 文件格式

所有配置都存放在 `AppData\reg.xml`（不用 Windows 注册表），根节点为 `<registry root="HKEY_CURRENT_USER\Software\Shareaza">`，其下为嵌套 `<key path="HKEY_CURRENT_USER\Software\Shareaza\Shareaza\<Section>">`，每个键下是 `<value name="..." type="REG_SZ|REG_DWORD">文本</value>`：

```xml
<?xml version="1.0" encoding="utf-8"?>
<registry root="HKEY_CURRENT_USER\Software\Shareaza">
  <key path="HKEY_CURRENT_USER\Software\Shareaza\Shareaza">
    <value name="HashIntegrity" type="REG_SZ">true</value>
    <value name="MinTransfersRest" type="REG_DWORD">50</value>
  </key>
  <key path="HKEY_CURRENT_USER\Software\Shareaza\Shareaza\Connection">
    <value name="InPort" type="REG_DWORD">6346</value>
    <value name="EnableUPnP" type="REG_SZ">true</value>
  </key>
  <PreConnect>
    <item protocol="bt">127.0.0.1:6881</item>
    <item protocol="ed2k" host="127.0.0.1" port="4662"/>
  </PreConnect>
</registry>
```

**读写规则**：
- 默认键路径：`HKEY_CURRENT_USER\Software\Shareaza\Shareaza\<Section>`，空 Section 表示不带尾斜杠。
- 值类型：`REG_SZ`（布尔以 `"true"`/`"false"` 文本保存）、`REG_DWORD`（十进制文本）。
- 写入采用批量脏标记 + `*.tmp` 临时文件 + `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)` 原子替换。
- `<PreConnect>` 可出现在任意层级（递归查找），`protocol` 规范为 `bt` 或 `ed2k`（`bt/bit/bittorrent` → `bt`；`ed2k/donkey/edonkey` → `ed2k`）；文本支持 `host:port` 与 `[IPv6]:port`，也支持 `host`/`port` 属性；自动去重。

### 4.2 `CSettings` 实现要点

Pascal 用一张描述符表驱动 281 项配置：
```pascal
type
  TSettingKind = (skBool, skDWord, skString, skStringSet);
  TSettingItem = record
    Section, Name: UnicodeString;
    Kind: TSettingKind;
    Target: Pointer;         // 指向 Settings 记录中的字段
    DefaultBool: Boolean;
    DefaultDWord: LongWord;
    DefaultStr: PWideChar;
    Scale, MinVal, MaxVal: LongWord;
    Suffix: PWideChar;
    Hidden: Boolean;
  end;
```
`Load()` 先注册全部 281 项描述符，然后逐项 `CRegistry.Get...` 读取；`Save()` 先 `BeginBatch` → 逐项 `Set...` → `EndBatch` 一次性落盘。整数项带 `Scale`、`Min`、`Max`、`Suffix` 用于换算与范围钳制（例如 `TimeoutConnect` 默认 16000 ms，Scale=1000，Min=1，Max=120，Suffix=" s"）。

**完整 281 项 Section / Name / 字段 / 默认值见 [附录 C](#附录-c281-项配置默认值完整表)**。以下是功能关键项速查：

| 分组 | 关键项（默认值） |
|---|---|
| 连接 | `InPort=6346`、`FirewallState=0(AUTO)`、`InSpeed/OutSpeed=0xFFFFFFFF`、`ConnectThrottle=250ms`、`TimeoutConnect=16s`、`TimeoutHandshake=45s`、`TimeoutTraffic=140s`、`EnableUPnP=true`、`ZLibCompressionLevel=9`、`EnableMulticast=true`、`MulticastTTL=1`、`IgnoreLocalIP/OwnIP/OwnUDP=true` |
| 带宽 | `Bandwidth.Request=32*128=4096 Kb/s`，其余 `HubIn/HubOut/LeafIn/LeafOut/PeerIn/PeerOut/UdpOut/Downloads/Uploads=0`（0=不限） |
| 库 | `TigerHeight=9`、`WatchFolders=true`、`WatchFoldersTimeout=5s`、`SourceExpire=86400s`、`PrivateTypes=|dtapart|...|` |
| 下载 | `ChunkSize=512KB`、`ChunkStrap=128KB`、`MaxFiles=20`、`MaxTransfers=100`、`MaxFileTransfers=10`、`MaxConnectingSources=28`、`SaveInterval=60s`、`RetryDelay=600s`、`StarveTimeout=45min`、`StarveGiveUp=3h`、`SparseThreshold=8MB`、`VerifyFiles/Tiger/ED2K/Torrent=true` |
| 上传 | `MaxPerHost=2`、`SharePartials/ShareTiger/ShareHashset/ShareMetadata=true`、`BlockAgents=|Mozilla|Foxy|Fake Shareaza|`、`ThrottleMode=true` |
| G1 | `ClientMode=MODE_LEAF(1)`、`NumHubs=3`、`DefaultTTL=3`、`MaxTTL=10`、`EnableGGEP=true`、`QueryHitUTF8=true` |
| G2 | `ClientMode=MODE_AUTO(0)`、`UdpMTU=500`、`KHLPeriod=60s`、`LNIPeriod=60s`、`HAWPeriod=300s`、`QueryGlobalThrottle=125ms` |
| ED2K | `NumServers=1`、`MaxLinks=200`、`LargeFileSupport=true`、`Endgame=true`、`RequestSize=90KB`、`FrameSize=10KB` |
| DC | `NumServers=1`、`QueryThrottle=120s`、`ReAskTime=60s`、`DequeueTime=300s` |
| BT | `EnableDHT=true`、`RequestSize=16KB`、`RequestPipe=4`、`RequestLimit=128KB`、`DownloadConnections=40`、`AutoSeed=true`、`DefaultTracker=udp://tracker.openbittorrent.com:80` |

---

## 5. 持久化目录与文件格式（图 16）

![图 16 持久化目录结构与文件格式](fpc-guide-figures/16-persistence.svg)



### 5.1 目录布局

```
<AppData>/                        ← GetShareazaAppDataPath()
├── reg.xml                       ← 281 项设置 + PreConnect
├── Data/
│   ├── Library1.dat              ← 媒体库主槽（XML，与 Library2.dat 双槽轮转）
│   ├── Library2.dat              ← 媒体库备槽
│   ├── Downloads.dat             ← 下载任务索引（记录 .sd 文件名）
│   ├── DownloadGroups.dat
│   ├── HostCache.dat
│   ├── Security.dat
│   ├── Discovery.dat
│   ├── UploadQueues.dat
│   ├── Filters.dat
│   ├── Profile.xml
│   ├── TigerTree.dat             ← CHashDatabase 哈希库
│   └── Shareaza.ipc.token        ← 当前用户 ACL 令牌
├── Incomplete/                   ← *.partial + *.sd（下载中）
├── Complete/                     ← 完成文件（`-destdir` 指定目录）
├── Torrents/                     ← .torrent 文件
└── Schemas/                      ← 从安装目录复制的 Schema 文件
```

安装目录 `Data/`（只读默认资源）：`DefaultServers.dat`、`DefaultServices.dat`、`Vendors.xml`、`Schemas/`（**46 份 `.xsd` + 46 份 `.xml` 成对加载**：先 `LoadSchema` 再 `LoadDescriptor`，不可删）。

### 5.2 `.sd` 下载状态文件（XML）

每个进行中的下载在 `Incomplete\` 下有一个随机名 `rand_XXXXXXXX.sd`（实际文件名含随机数字，可能带空格），内容示例（来自实测）：

```xml
<?xml version="1.0" encoding="utf-8"?>
<download format="shareaza-download" name="data.bin" size="5242880"
  sha1Trusted="false" tigerTrusted="false" md5Trusted="false"
  ed2kTrusted="false" bthTrusted="false" expanded="true" paused="false"
  boosted="false" shared="true" serialId="1039065222" added="1798546667"
  targetFolder="...\Complete">
  <sources>
    <source url="http://127.0.0.1:18780/data.bin" protocol="4" port="18780"
      address="127.0.0.1" address6="::" serverPort="0" name="data.bin"
      index="0" hashAuth="false" sha1="false" tiger="false" ed2k="false"
      bth="false" md5="false" speed="0" pushOnly="false" closeConn="false"
      readContent="false" lastSeen="2026-12-29T12:17:47Z" clientExtended="false"
      metaIgnore="false"/>
  </sources>
  <file>
    <fragments total="5242880" remaining="0">
      <range begin="0" length="5242880"/>
    </fragments>
    <parts>
      <part path="...\Incomplete\rand_XXXXXXXX.partial" offset="0"
        size="5242880" write="true" name="data.bin" priority="2"/>
    </parts>
  </file>
  <torrent/>
  <hashes>
    <tigerTree height="9"/>
    <hashset count="0"/>
  </hashes>
</download>
```

**Pascal 实现要求**：`.sd` 记录了 `name`、`size`、5 种哈希与 trusted 标志、源列表、已获片段区间（`<fragments>`）、虚拟文件分片（`<parts>`）、Torrent 信息与 TigerTree 高度。加载时 `Downloads.Load()` 扫描 `Incomplete\*.sd`（`\\?\` 前缀绕过 MAX_PATH），重建 `CDownload` + `CDownloadSource` + `Fragments::List` + `CVirtualFilePart`。`size=18446744073709551615` 表示 `SIZE_UNKNOWN`，允许边下边确定大小。


### 5.3 其他 XML 持久化文件

| 文件 | 根元素 | 主要内容 |
|---|---|---|
| `Library1.dat` / `2.dat` | `<library>` | 文件条目（路径、大小、5 哈希、元数据 XML、索引、共享标志、上传计数）、文件夹 GUID |
| `Downloads.dat` | `<downloads>` | 各 `.sd` 文件名与分组引用 |
| `DownloadGroups.dat` | `<groups>` | 分组名、过滤表达式、默认目标文件夹 |
| `HostCache.dat` | `<hosts>` | 按协议分组的 `<host>`（IP、端口、协议、查询键、失败次数、时间戳） |
| `Security.dat` | `<security>` | `<rule>` 列表（类型、动作、IP/掩码/IPv6 前缀、内容词/正则、过期时间、注释、命中计数） |
| `Discovery.dat` | `<discovery>` | 发现服务 URL、类型、协议、上次访问/更新时间 |
| `UploadQueues.dat` | `<uploadQueues>` | 队列定义、成员、位置、速率限制 |
| `Filters.dat` | `<filters>` | 结果过滤规则 |
| `Profile.xml` | `<profile>` | G2 昵称、照片、评论、兴趣关键词 |
| `TigerTree.dat` | 二进制 | 哈希数据库（TigerTree 节点缓存） |
| `DefaultServers.dat` | 二进制 | 首字节 `0x0E`（32 位偏移）或 `0x0F`（64 位偏移），后接 `IP(4)+Port(2)+ED2K Tag 列表` |

**统一保存策略**：写 `<file>.tmp` → `MoveFileEx(MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`；`Library` 轮流写 `Library1.dat` 与 `Library2.dat` 防止单次崩溃损坏双份；`Downloads.SaveInterval = 60s` 周期保存。

---

## 6. URL 与磁力链接解析

### 6.1 `CShareazaURL` 支持的所有 scheme（`ParseRoot`）

| 前缀（大小写不敏感） | 解析函数 | 结果 |
|---|---|---|
| `http://` | `ParseHTTP` | `PROTOCOL_HTTP`，`uriDownload` |
| `https://` | `ParseHTTPS` | `PROTOCOL_SSL`，`uriDownload` |
| `ftp://` | `ParseFTP` | `PROTOCOL_FTP`，`uriDownload` |
| `ftps://` | `ParseFTPS` | `PROTOCOL_FTPS`；端口 990 → 隐式 TLS，否则 AUTH TLS |
| `ed2kftp://` | `ParseED2KFTP` | ED2K 直连源 |
| `btc://` | `ParseBTC` | BT 源/种子 |
| `magnet:` | `ParseMagnet` | 多 `xt=` URN 解析 |
| `foxy:download?` / `foxy:download/?` | `ParseMagnet` | Foxy 磁力兼容 |
| `shareaza:` / `gnutella:` / `gnet:` | `ParseShareaza` | `user:host:port` / 文件哈希 / 主机缓存 |
| `ed2k:` | `ParseDonkey` | `|file|...|` / `|server|...|` / `|serverlist|...|` |
| `mp2p:` | `ParsePiolet` | Piolet 链接 |
| `gwc:` / `ukhl:` / 发现服务前缀 | `ParseShareaza` | 发现服务 URL |
| `dchub://` | `ParseDCHub` | DC Hub 连接 |

### 6.2 `CShareazaURL` 字段

```pascal
TShareazaURL = class
  m_sName, m_sURL, m_sPath: UnicodeString;
  m_nSize: QWord;                       // SIZE_UNKNOWN 若未知
  m_oSHA1, m_oTiger, m_oMD5, m_oED2K, m_oBTH: THash;
  m_nProtocol: TProtocolID;
  m_nAction: (uriNull, uriDownload, uriSource, uriSearch, uriDiscovery, uriHost, uriCommand);
  m_sAddress, m_sAddressIPv6: UnicodeString;
  m_pAddress: TInAddr; m_pAddressIPv6: TIn6Addr;
  m_nPort: Word;
  m_sLogin, m_sPassword: UnicodeString;
  m_pTorrent: CBTInfo;                   // 拥有者，析构时释放
  m_oBTC: TBTCookie;
end;
```

### 6.3 磁力链解析规则（关键）

`magnet:?xt=urn:bitprint:<SHA1base32>.<TigerTreeRootbase32>&xt=urn:ed2khash:<hex>&xt=urn:btih:<base32|hex>&dn=<name>&xl=<size>&tr=<tracker>`
- 按 `&` 拆参数，按 `|` 拆多段（Pascal 复用 `PopUrlPart` helper）。
- `xt=` 依次尝试 `fromUrn`：`SHA1` → `Tiger` → `ED2K` → `MD5` → `BTH base32` → `BTH base16`；**空体 `if/else if` 的条件调用就是解析副作用，不可省略**。
- `urn:bitprint:<SHA1>.<Tiger>` 同时填充 `m_oSHA1` 与 `m_oTiger`；`urn:sha1:` 32 字符 base32；`urn:ed2khash:` 32 字符 hex；`urn:btih:` 40 字符 base32 或 hex。
- `dn=` 为显示名（门禁 `magnet_test.py` 依赖 `AddDownload: "<dn>"` 日志行检查 `smoke.bin`）。
- `xl=` 为文件字节数；`tr=` 为附加 tracker（可多个）。
- `ed2k://|file|<name>|<size>|<ED2K hash hex>|/|sources,<ip>:<port>|/` 与 `ed2k://|server|<ip>|<port>|/` 分别解析为下载和主机缓存。
- 解析结果交 `AddParsedDownload`：`uriDownload/uriSource` → 准备目标目录（必要时创建）→ `Network.Connect(TRUE)`（若未良好连接）→ `Downloads.Add(*pURL, TRUE, destdir)` → 输出 `AddDownload: "<displayName>"`；`uriSearch` → `ToQuery()` + `CManagedSearch.Start()`；`uriDiscovery` → `DiscoveryServices.Add()`；`uriHost` → `Network.ConnectTo()`。

### 6.4 对外 C ABI 导出

```c
extern "C" __declspec(dllexport) BOOL AddDownload(const char* url, const char* destdir);
```
UTF-8 严格解码，失败回退 ANSI；转 `UnicodeString` 后调 `AddDownloadString`。Pascal 对应 `function AddDownload(url, destdir: PAnsiChar): LongBool; cdecl; export;`，但更常见是由 Pascal 自己接收命令行。

---

## 7. 网络基础与传输层

### 7.1 核心类与职责

| 类 | 职责 | Pascal 要点 |
|---|---|---|
| `CBuffer` | 动态字节缓冲（`m_pBuffer`, `m_nLength`），`Add/Insert/Remove/EnsureBuffer` | 用 `TBytes` + 显式长度，避免 `TMemoryStream` 兼容层 |
| `CPacket` / `CPacketPool` | 引用计数包 + 对象池 | 显式 `AddRef`/`Release`，池为 `TList` |
| `CConnection` | 非阻塞 socket、重叠 I/O、输入/输出 `CBuffer`、带宽限流、TLS 包装 | `Winsock2` + `UVWakeup.Watch`；每次可读/可写事件驱动 `OnRead`/`OnWrite` |
| `CTransfer` | 继承 `CConnection`，增加 `m_nProtocol`、`m_sAddress`、`m_mInput/m_mOutput` 带宽对象、`m_tConnected` | 连接建立/关闭/读写统计 |
| `CTransfers` | libuv 驱动的连接集合（不另起线程）；维护活跃连接表、轮询超时与保活 | `TList` + 锁 |
| `CNetwork` | `WSAStartup`、IPv4/IPv6 监听、DNS（`uv_getaddrinfo`）、`AsyncResolve`/`HandleResolved`、出站地址选择、TLS 上下文、`ConnectTo` | 单例工作线程；`IsWellConnected`/`IsStable`/`IsFirewalled` 状态判定 |

### 7.2 带宽限流与超时

- `Settings.Bandwidth.Request` 默认 4096 Kb/s（=512 KB/s）用于请求/握手；各类 `HubIn/HubOut/LeafIn/LeafOut/PeerIn/PeerOut/UdpOut` 为 0 表示不限。
- `Settings.Connection.TimeoutConnect=16000ms`、`TimeoutHandshake=45000ms`、`TimeoutTraffic=140000ms`、`ConnectThrottle=250ms`、`SendBuffer=8192B`。
- `CNetwork::AcquireLocalAddress` 选择出站本地地址；`IsSelfIP/IsReserved` 过滤私有/回环地址（受 `IgnoreLocalIP`、`IgnoreOwnIP` 控制，但**本地测试时 reg.xml 常把这三项置 0**）。

### 7.3 TLS（HTTPS / FTPS / FTPSI）

- 使用 OpenSSL `SSL_CTX` + `SSL_connect`/`SSL_accept`/`SSL_read`/`SSL_write`。
- HTTPS：直接 TCP 连接后 TLS 握手，再发 HTTP 请求。
- 显式 FTPS：控制通道先 `AUTH TLS` → 收到 `234` → `StartTLS()` 升级为 TLS → `PBSZ 0` → `PROT P` → 数据通道 `PrepareTLS()`。
- 隐式 FTPSI（端口 990）：`Initiate()` 直接 `SSLConnectTo(...)`，无 `AUTH TLS`；数据通道仍走 `PROT P`。

### 7.4 包字节布局总览（图 13）

![图 13 核心协议报文字节布局](fpc-guide-figures/13-packet-layouts.svg)



见 **图 13**，此处给出文字规格：

1. **G1 包头（23 字节定长）**：`GUID[16] + Type(1) + TTL(1) + Hops(1) + Length(4 LE)`；`Length` 为载荷长度。`Hop()`：TTL≥2 才转发，TTL--、Hops++。
2. **G2 压缩头**：`Flags(1) + Length(1..3 LE/BE) + Type(1..8) + Payload(N)`。Flags：`bits7-6=LenLen`，`bits5-3=TypeLen-1`，`bit2=COMPOUND`，`bit0=BIG_ENDIAN`。`Length` 只计 Payload。
3. **ED2K TCP 头**：`Protocol(1: 0xE3/0xC5/0xD4) + Length(4 LE，含 Type) + Type(1) + Body`；UDP 头 `Protocol(1) + Type(1)`，载荷 deflate。
4. **BT PeerWire**：`4 字节长度前缀(大端) + ID(1) + 载荷`；长度=0 为 KeepAlive。
5. **DC 文本**：`$Command params|`，以 `|` 结束。
6. **SGP UDP 头**：`TAG "SGP"(3) + Flags(1) + Sequence(1) + Part(1) + Count(1)`，后接分片数据；哈希 `SGPHostHash` 见附录 A。

---

## 8. 全协议实现规格（逐协议）

> **总原则**：所有协议完整保留。每个协议由「邻居/客户端连接 → 包编解码 → 状态机 → 下载/上传传输 → 来源发现」五部分组成。实现顺序建议 **HTTP/HTTPS → FTP/FTPS → BT → ED2K → DC → G1 → G2 → Kademlia/UPnP**。详见 **图 7**。

### 8.1 HTTP / HTTPS 下载

![图 7 全协议栈与源码模块映射](fpc-guide-figures/07-protocol-stack.svg)

（`DownloadTransferHTTP.cpp` / `DownloadTransferHTTPBase.h`）

![图 12 HTTP/FTP 断点续传序列](fpc-guide-figures/12-http-ftp-sequence.svg)

**类结构**：`CDownloadTransferHTTPBase : CDownloadTransfer`（含 `m_bSSL` 成员），派生 `CDownloadTransferHTTP`（`FALSE`）与 `CDownloadTransferHTTPS`（`TRUE`）。

**请求生成（`SendRequest`）**：
```
GET <URL 编码路径> HTTP/1.1\r\n
Host: <host[:port]>\r\n
User-Agent: iShareaza 2.7.10.6\r\n
Range: bytes=<m_nOffset>-<m_nOffset+m_nLength-1>\r\n     // 断点续传核心
Accept-Encoding: deflate, gzip\r\n                      // RequestHTTP11=true
Connection: close\r\n
\r\n
```
`Settings.Downloads.RequestURLENC=true` 时对路径做 URL 编码；`RequestHash=true` 时附加 URN 头。

**响应解析（`ReadResponseLine` / `OnHeaderLine` / `OnHeadersComplete`）**：
- 状态行：`HTTP/1.x <code> <message>`；支持 `200 OK`（无 Range）、`206 Partial Content`、`416 Range Not Satisfiable`、`404`、`503`。
- `Content-Range: bytes <start>-<end>/<total>` → 解析 `nTotal`；若 `m_pDownload->m_nSize == SIZE_UNKNOWN` 则 `SetSize(nTotal)`；校验资源长度不一致则放弃该源。
- `Content-Length`、`Accept-Ranges: bytes`、`Content-Encoding: deflate|gzip`、`Content-MD5`、`ETag`、`Content-Type`。
- 收到 `416` 且无可用范围 → 丢弃源；有范围则更新 `m_pSource->SetAvailableRanges`。
- THEX/TigerTree 元数据请求（`m_nState = dtsTiger`）：`X-THEX`，解析 `<TigerTree>` XML / DIME / THEX DIME 头，写入 `CDownloadWithTiger`。
- 若 `Settings.Connection.RequireForTransfers=true` 且网络未就绪，中止该传输。

**内容读取（`ReadContent` / `ReadFlush`）**：
- 按 `m_nOffset/m_nLength` 写入 `CFragmentedFile`；下载态 `dtsDownloading`。
- 队列忙响应（`X-Queue` 等）→ `dtsEnqueue`/`dtsQueued`，按 `RetryDelay` 重试。
- 支持 `GiveConnectionToNext()`：复用同 IP:Port 的连接给下一个 HTTP 源（需 `Settings.Connection.Reuse=true`）。
- 完成后校验 SHA1/TigerTree/ED2K/MD5/BTH（`Settings.Downloads.Verify*`）。

**上传侧 HTTP（`UploadTransferHTTP.cpp` / `HttpRequest.cpp`）**：
- 支持 `GET /uri-res/N2R?urn:sha1:<base32>` 内容 URI 下载上传（回归测试 `regression.py` 用此接口校验上传）。
- 请求超出文件范围 → `416` + `Content-Range: bytes */<size>`；忙 → `503` + `Retry-After: 30`；未找到 → `404`；哈希不匹配 → `409`；禁用 → `403`。
- 响应正文为静态原生文本 `HttpPageResponse(HttpPage)`（`httpPageOk/FileNotFound/HashMismatch/Busy/BadRange/Disabled`），**不内嵌任何 Web 管理页面**。

### 8.2 FTP / FTPS / FTPSI 下载（`DownloadTransferFTP.cpp`）

**状态机（`FTP_STATES`）**：
```
ftpConnecting → [隐式990? SSLConnectTo : ConnectTo]
  → ftpAUTH_TLS(234→StartTLS) → ftpPBSZ(200) → ftpPROT(200)   // 仅显式 FTPS
  → ftpUSER(331) → ftpPASS(230)
  → ftpSIZE_TYPE(TYPE I) → ftpSIZE(SIZE)  [213 成功；否则回退 LIST]
  → ftpLIST_TYPE(TYPE A) → ftpLIST_PASVPORT(PASV) → ftpLIST(LIST 提取大小)
  → ftpRETR_TYPE(TYPE I) → ftpRETR_PASVPORT(PASV 解析 h1,h2,h3,h4,p1,p2)
  → [FTPS: m_RETR.PrepareTLS()] → ftpRETR_REST(REST <offset> → 350)
  → ftpRETR(RETR <path>，数据通道 CFTPRETR 接收流) → ftpABOR
```
- `FTPisOK(str)`：3 位且首字符 `'2'`；多行响应按首行三位码 + 末行同码处理（防多行问候误判）。
- `ParsePASVArgs` 解析 `227` 响应中的 `h1,h2,h3,h4,p1,p2`，端口 = `p1*256 + p2`。
- **断点续传**：`REST <m_nOffset>`，返回 `350` 后发 `RETR`；服务器返回 `500/502/504` 表示不支持 REST，仅当 `m_nOffset==0 && m_nLength==m_nSize` 可继续，否则清空可用范围并关闭源。
- **FTPS**：端口 990 为隐式 TLS；其他端口为显式 `AUTH TLS` → `PBSZ 0` → `PROT P`；数据通道独立 TLS 握手（经 libuv poll 驱动）。
- `FTP_RETRY_DELAY = 30` 秒，`m_bPassive = TRUE`（主动模式代码已停用）。


### 8.3 BitTorrent（`BENode` / `BTInfo` / `BTTrackerRequest` / `BTPacket` / `BTClient` / `BTClients` / `CDHT`）

![图 10 BitTorrent 消息序列](fpc-guide-figures/10-bt-sequence.svg)

#### bencode（`CBENode`）
- 类型：整数 `i<dec>e`、字节串 `<len>:<bytes>`、列表 `l...e`、字典 `d<key><value>...e`。
- Pascal 用 `TBTNode` 变体记录实现，严格保持字典键字典序（写 `.torrent` 时 `info` 字典的 `pieces` 与 `name` 顺序影响 `info_hash`）。

#### `.torrent` 解析（`CBTInfo::LoadTorrentFile` / `LoadTorrentBuffer`）
- 字典字段：`announce`、`announce-list`（多级备选 tracker）、`comment`、`created by`、`creation date`、`encoding`（非 UTF-8 时按 `Settings.BitTorrent.TorrentCodePage`）、`info`。
- `info` 字典：`name`、`piece length`（通常 256KB–1MB）、`pieces`（每片 20 字节 SHA1 拼接）、`length`（单文件）或 `files:[{length, path:[...]}]`（多文件）、`private`。
- `info` 段的原始字节做 SHA1 即 `info_hash`（20 字节，即 `BTH` 哈希）；`CBTInfo::LoadInfoPiece` 记录 `m_nInfoStart/m_nInfoSize`， magnet + `xt=urn:btih:` 时通过 `ut_metadata` 扩展从 peer 拉取 `info` 字典。
- `CheckFiles()` 检查本地文件是否存在/大小是否一致；`BeginBlockTest/AddToTest/FinishBlockTest` 校验已下载片。

#### Tracker（`CBTTrackerRequest`）
- 独立 `CThreadImpl` 工作线程；支持 HTTP/HTTPS tracker 与 UDP tracker（BEP 15）。
- HTTP GET 参数：`info_hash`（URL 编码原始 20 字节）、`peer_id`（20 字节 `iS\x02\x07` + 随机）、`port`、`uploaded`、`downloaded`、`left`、`compact=1`、`numwant`、`key`（`Settings.BitTorrent.TrackerKey=true`）、`event=started|completed|stopped|""`。
- 响应 `interval`、`min interval`、`complete`、`incomplete`、`peers`（6 字节/IPv4 或 18 字节/IPv6 紧凑列表，或字典列表）。
- UDP tracker：连接请求 `protocol_id=0x41727101980(大端) + action=0 + transaction_id(4)` → 响应 `action=0 + transaction_id + connection_id(8)`；随后 `action=1` announce 或 `action=2` scrape；间隔 `Settings.BitTorrent.DefaultTrackerPeriod=300s`。

#### Peer Wire（`CBTPacket` / `CBTClient`）
- **握手 68 字节**：`0x13 + "BitTorrent protocol"(19) + 保留(8) + info_hash(20) + peer_id(20)`；`OnHandshake1` 校验 `info_hash`，`OnHandshake2` 确定 UPLOAD/DOWNLOAD 方向、创建 `CUploadTransferBT`/`CDownloadTransferBT`。
- **消息 ID**：`0=Choke, 1=Unchoke, 2=Interested, 3=NotInterested, 4=Have(4B index), 5=Bitfield(bit数组), 6=Request(index,begin,length 各4B), 7=Piece(index,begin,block), 8=Cancel, 9=DHT_PORT(2B), 20=Extended`, `128=Shareaza HANDSHAKE, 129=SOURCE_REQUEST, 130=SOURCE_RESPONSE, 255=KeepAlive(长度0)`。
- **扩展协议（BEP 10，ID=20）**：首字节子 ID，`0=Handshake`(bencode `m:{ut_metadata,ut_pex,lt_tex}`)、`1=UT_PEX`(`added/added.f/added6/dropped/dropped6`)、`2=UT_METADATA`(`msg_type=0 request/1 data/2 reject`, `piece`, `total_size`)、`3=LT_TEX`。
- **请求流水线**：`RequestSize=16KB`、`RequestPipe=4`、`RequestLimit=128KB`；`Endgame=true` 时允许多源同时请求同一片；`ShowInterest()` 在 `Unchoke` 后发 `Request`，`SendFinishedBlock` 向其他持有该片的 peer 发 `Have`。
- **片校验**：每完成一片计算 SHA1 并与 `.torrent` 的 `pieces[index*20..]` 比对，失败则删除该片请求并重下。
- **Source Exchange**：`BT_HANDSHAKE_SOURCE=2`，`Settings.BitTorrent.SourceExchangePeriod=10min`，`UtPexPeriod=60s`。
- **DHT（`CDHT` / `BTPacket.cpp`）**：基于 Kademlia 的 UDP KRPC bencode 消息：`q=ping/find_node/get_peers/announce_peer`，`y=q/r/e`，`t=事务ID`，`id=20B 节点ID`；`Settings.BitTorrent.EnableDHT=true`，`HostExpire=2d`，`ConnectThrottle=6min`，`QueryHostDeadline=30s`。DHT 数据字典键见 `BTPacket.h`（`added/added6/announce_peer/complete/e/a/downloaded/dropped/...`）。

### 8.4 eDonkey2000 与 Kademlia（`EDPacket` / `EDNeighbour` / `EDClient` / `EDClients` / `Kademlia`）

![图 9 ED2K 消息序列](fpc-guide-figures/09-ed2k-sequence.svg)

#### 协议头与封装
- `ED2K_TCP_HEADER = {nProtocol(1), nLength(4 LE，含 opcode), nType(1)}`（6 字节）。
- `ED2K_UDP_HEADER = {nProtocol(1), nType(1)}`（2 字节），UDP 载荷 deflate 压缩。
- 协议字节：`0xE3` eDonkey、`0xC5` eMule、`0xD4` eMule packed(deflate)、`0xE4` KAD、`0xE5` KAD packed、`0xD0/D1` RevConnect。
- `ED2K_VERSION=0x3D`；`IsLowID(id) = id>0 && id<16777216`；`.met` 文件首字节 `0x0E`（32 位）/`0x0F`（64 位 Large File）。
- `CEDTag`：类型字节（0x02 uint8 / 0x03 uint16 / 0x04 uint32 / 0x05 uint32 BE / 0x08 float / 0x09 string / 0x0B uint64 / 0xFE/0xFF 名字字典编码），后接名字（ID 或长度+UTF8/Unicode 名）与值。

#### 服务器连接（`CEDNeighbour`，默认 4661）
1. LoginRequest（`0xE3 0x01`）：MD4(client hash) 16B + ClientID(4) + TCP端口(2) + Tag 列表（`ED2K_CT_NAME=0x01`, `ED2K_CT_PORT=0x0F`, `ED2K_CT_VERSION=0x11`, `ED2K_CT_SERVER_FLAGS=0x20`, `ED2K_CT_UDPPORTS=0xF9`, `ED2K_CT_FEATUREVERSIONS=0xFA`, `ED2K_CT_SOFTWAREVERSION=0xFB`, `ED2K_CT_EMULECOMPAT_OPTIONS=0xEF`）。
2. LoginAnswer（`0xE3 0x01`）：服务器分配 ClientID（高 ID / Low ID）、服务器信息。
3. 搜索：`0x20/0x21/0x33`（UDP 0x33/0x34）搜索关键词、大小、类型、哈希；`0x14` GetSources（按 MD4 查来源）；`0x15` GetFileStatus；`0x19/0x1A` 服务器列表；`0x34` 服务器状态。
4. UDP 搜索采用 deflate；`ServerWalk=true`、`LearnNewServers/Client`、`AutoDiscovery=true` 控制发现新服务器。

#### 客户端连接与传输（`CEDClient`，默认 4662）
- Hello（opcode `0x01` / eMule `0x93`）：用户哈希、ClientID、TCP/UDP 端口、容量 Tag。eMule 扩展选项位（`ED2K_VERSION_COMPRESSION=0x01`、`UDP=0x02`、`SOURCEEXCHANGE=0x02`、`COMMENTS=0x01`、`EXTENDEDREQUEST=0x02`），`nOpt1` 按位打包（AICH bit29、UDP bit24、Compression bit20、SecureID bit16、SourceExchange bit12、Comments bit4）。
- 文件请求 `0x38` / 应答 `0x39`（含文件 MD4、部分哈希集）；队列 `0x46` StartUpload / `0x47` QueueRanking / `0x48` FileStatus / `0x49` CancelTransfer；数据 `0x47`（带 MD4(16) + `nOffset1`(4 或 8 字节 LargeFile) + `nOffset2` + 数据块）。
- `RequestSize=90KB`、`RequestPipe=3`、`FrameSize=10KB`、`ReAskTime=29min`、`DequeueTime=60min`、`ExtendedRequest=2`、`LargeFileSupport=true`、`Endgame=true`。
- 速率限制：`PacketThrottle=500ms`、`SourceThrottle=1000ms`、`QueueRankThrottle=120s`、`QueryGlobalThrottle=1000ms`。
- `CEDClients.Merge()` 合并重复客户端连接，避免同一 peer 双连。

#### Kademlia（`Kademlia.cpp`，288 行）
- 基于 `0xE4`/`0xE5` Overnet/eMule KAD 包；`Bootstrap`、`SendMyDetails`、接收 `KADEMLIA_BOOTSTRAP_RES`、`KADEMLIA2_BOOTSTRAP_RES`、`KADEMLIA2_PING`、`KADEMLIA2_PONG`。
- `PROTOCOL_KAD` 端口 4662；与 ED2K 来源查找互补（当服务器无结果时用 KAD）。

### 8.5 DC++（`DCPacket` / `DCNeighbour` / `DCClient` / `DCClients`）

![图 11 DC++ 消息序列](fpc-guide-figures/11-dc-sequence.svg)

- **帧格式**：文本命令，以 `|` 结束；`DC_PROTOCOL_MIN_LEN = 3`；`CDCPacket::ReadBuffer` 在缓冲区中扫描 `|` 切包。
- **Hub 连接（`CDCNeighbour`，默认端口 411）**：
  - 客户端发 `$Lock EXTENDEDPROTOCOL::Shareaza::<ip>:<port>|`，`$Version 1,0091|`，`$GetNickList|`，`$ValidateNick <nick>|`，`$MyINFO $ALL <nick> <description>$ $<speed>$ $<email>$ <share_size>$|`。
  - Hub 回 `$Lock ...|`、`$Supports ...|`、`$HubName`、`$HubTopic`、`$MyINFO`、`$NickList`、`$OpList`、`$UserIP`、`$GetPass`、`$ValidateDenide`、`$ForceMove`、`$Quit`。
  - Hub 搜索 `$Search <pattern>|`；主动连接 `$ConnectToMe <nick> <ip>:<port>|`、被动 `$RevConnectToMe <me> <nick>|`；`$ZOn` 开启 zlib 压缩。
  - `$Key` 由 `$Lock` 经 DC 密钥算法（替换字符、异或 0x5A 等标准 DC++ 算法）生成。
- **P2P 客户端连接（`CDCClient`）**：
  - 握手：`$MyNick <nick>|$Lock EXTENDEDPROTOCOL::Shareaza::%s:%u|` → 双向 `$Key <key>|`、`$Direction Upload/Download <token>|`、`$Supports ADCGET,ZLIG|`。
  - `GenerateLock()`：`"EXTENDEDPROTOCOL::Shareaza::%s:%u"`（IP + 端口）；`GenerateNumber() = GetRandomNum(0, 0x7FFF)`；`CanDownload() = m_pDownloadTransfer && (m_bDirection==TRI_FALSE || m_nNumber>m_nRemoteNumber)`；`CanUpload()` 对称。
  - 下载命令（统一由 `ParseADCParams` 解析 `strType / strFilename / nOffset / nLength / strOptions`）：
    `$ADCGET file/zb2 <path> <offset> <length>|` 或 `$Get <path> <offset> <length>|`；
    响应 `$ADCSND file <path> <offset> <length>|` 或 `$Send <path> <offset> <length>|` + 裸数据流；
    `$Error ...|`、`$MaxedOut|`、`$GetZBlock` 等旧命令返回 `$Error Command not supported. Use ADCGET/ADCSND instead|`。
  - 文件列表：`files.xml` / `files.xml.bz2`（bzip2 压缩，由 `BZ2_bzDecompress` 处理）。
  - `ReAskTime=60s`、`DequeueTime=300s`、`QueryThrottle=120s`、`NumServers=1`。

### 8.6 Gnutella 1（`G1Packet` / `G1Neighbour` / `GGEP` / `ShakeNeighbour`）

![图 8 G1/G2 握手消息序列](fpc-guide-figures/08-g1g2-handshake.svg)

- **握手**：`GNUTELLA CONNECT/0.6\r\n` + 头组 + `\r\n`；响应 `GNUTELLA/0.6 200 OK\r\n` + 头组 + `\r\n`（G0.4/G0.6 兼容）；旧客户端可回 `GNUTELLA OK`。
  头字段：`User-Agent: iShareaza 2.7.10.6`、`Accept: application/x-gnutella-packets`（或 G2 双支持）、`Content-Type`、`Accept-Encoding: deflate`、`Content-Encoding: deflate`、`GGEP: 0.5`、`Pong-Caching: 0.1`、`Vendor-Message: 0.1`、`X-Query-Routing: 0.1`、`X-Ultrapeer-Query-Routing: 0.1`、`X-Dynamic-Querying: 0.1`、`X-Ext-Probes: 0.1`、`X-Ultrapeer: True/False`、`X-Ultrapeer-Needed`、`X-Try-Ultrapeers: ip:port,...`、`Listen-IP`、`Remote-IP`。
- **包类型**：`0x00 Ping`、`0x01 Pong`、`0x02 Bye`、`0x30 QRP`、`0x31 Vendor`、`0x32 VendorApp`、`0x40 Push`、`0x80 Query`、`0x81 Hit`；TTL/Hops 路由，`Hop()` 保证 TTL≥2 才转发。
- **Query 载荷**：`minSpeed(2 LE) + searchText(UTF-8/本地编码，NUL 结尾)` + 可选 GGEP 扩展块（分隔符 `0x1C` = `G1_PACKET_HIT_SEP`）。
- **QueryHit 载荷**：`count(1) + port(2 LE) + IP(4) + speed(4 LE) + results[count]{index(4)+size(4)+name(NUL)} + serventID(16) + [GGEP/HUGE/XML]`。
- **GGEP 块**（`GGEP.cpp`）：`0xC3` 魔数 + 压缩标志字节 + 项数(varint) + 项列表；每项是 2–8 字节 ID（低 3 位编码长度减 1，bit3 为压缩标志）+ 长度(varint) + 数据。关键 ID 见 **附录 B**；`GGEP_HEADER_HASH("H")` 内部类型 `0x01 SHA1`、`0x02 Bitprint(SHA1+Tiger)`、`0x03 MD5`、`0x04 UUID`、`0x05 MD4(ED2K)`；`GGEP_HEADER_URN("u")` 为 `urn:` 前缀 URN 文本，用 `fromUrn` 链解析。
- **路由与缓存**：`RouteCache`（包 GUID 去重，600s）、`PongCache`（10000s）、`PacketBuffer`（64 包 / 60s）、`QueryHashTable` 路由裁剪；`ClientMode=MODE_LEAF(1)`，`NumHubs=3`，`DefaultTTL=3`，`MaximumPacket=64KB`。
- **Push（防火墙穿透）**：`0x40 Push` 携带目标 GUID、文件索引、回连 IP:Port，接收方 `CHandshakes.Push` 主动回连。


### 8.7 Gnutella 2（`G2Packet` / `G2Neighbour` / `Datagrams` / `DatagramPart` / `QueryHash*`）

- **握手**：同 G1 的 `GNUTELLA CONNECT/0.6`，但 `Accept: application/x-gnutella2`、`Content-Type: application/x-gnutella2`，并发送 `X-Try-Hubs`、`X-Requeries: False`。
- **包格式**：见 7.4；复合包含多个子包，子包可用 `/` 路径表示（如 `/QH2/H/ALT`）。
- **TCP 包**：`/PI/` Ping、`/PO/` Pong、`/Q2/` Query（`/Q2/S` 搜索词、`/Q2/MD` 元数据、`/Q2/DA` 黑名单、`/Q2/U` URN、`/Q2/LN`/`DR` 路径）、`/QH2/` QueryHit（`/QH2/H` 命中描述符、`/QH2/H/ID` 文件 ID、`/QH2/H/DN` 文件名、`/QH2/H/SZ` 大小、`/QH2/H/ALT` 备选源、`/QH2/H/MD` 元数据）、`/QKA/` `/QKR/` 查询密钥、`/LNI/` 叶节点信息、`/KHL/` 主机缓存、`/HAW/` Hub 通告、`/CRAWL*` 爬行、`/UPRO` 资料、`/PUSH` 推送。
- **UDP 与 SGP 分片（`Datagrams.cpp` / `DatagramPart.cpp`）**：
  - `UdpMTU=500`，超出 MTU 的包经 `CDatagramOut::Create` + `CreateCommon` zlib deflate 后拆分为多个 SGP 帧，每帧头 `SGP + Flags + Sequence + Part + Count`；`bAck=true` 时设置 `SGP_ACKNOWLEDGE` 并分配 `m_pLocked/m_nLocked = m_nCount` 确认表；收到全部确认或超时（`UdpOutExpire=26s`、`UdpOutResend=6s`）释放。
  - 入站帧按 `SGPHostHash` 分组去重（`UdpInFrames=256`、`UdpInExpire=30s`），收齐后重组、解压并分发。
  - 主 UDP 流程：`/PI/UDP` → `/PO/UDP`（含 `/S` 节点数、`/HR` Hub 视界、`/NH` 邻居 Hub）；`KHLPeriod=60s` 交换 `/KHL/`；`LNIPeriod=60s`；`HAWPeriod=300s`。
- **QHT / QueryKeys / HubHorizon**：`QueryHashTable` 为 Bloom-like 位表，按词哈希置位并压缩传输（`QHT`）；`QueryKeys` 管理 `/QKA/` `/QKR/` 查询密钥；`HubHorizonPool` 维护 Hub 视界。
- 默认 `ClientMode=MODE_AUTO(0)`，按 `IsG2HubCapable` 自动判定（内存 ≥250MB、带宽 ≥200Kb/s、稳定运行时间、UDP 稳定性）。

### 8.8 Kademlia、UPnP 与 Discovery Services

- **Kademlia（`Kademlia.cpp`）**：见 8.4；节点 ID 与路由表查找、发布/查找关键字与来源。
- **UPnP（`MiniUPnP.cpp`，169 行）**：`CMiniUPnP : CThreadImpl`；`StartDiscovery()` → `upnpDiscover(...)` → `UPNP_GetValidIGD()` → `UPNP_AddPortMapping()` 映射 TCP/UDP 端口；`UPnPRefreshTime=1800000ms`、`UPnPTimeout=5000ms`、`DeleteUPnPPorts=true` 时退出删除映射。
- **Discovery Services（`DiscoveryServices.cpp`，2294 行）**：维护 `CDiscoveryService` 列表（`dsGnutellaUDPHC`、`dsGnutella2UDPKHL`、`dsGnutellaTCP`、`dsGnutella2TCP`、`dsWebCache` 等），`DefaultServices.dat` 引导；`BootstrapCount=10`、`Lowpoint=10`、`FailureLimit=2`、`DefaultUpdate=3600s`、`AccessPeriod=1800s`、`CacheCount=50`；`RequestWebCache` 拉取并合并主机缓存 URL 列表；`ExecuteBootstraps` 在启动时补充 HostCache。

---

### 协议实现速查表

| 协议 | 连接类 | 包类 | 端口 | 关键规格 |
|---|---|---|---|---|
| G1 | `CG1Neighbour`/`CShakeNeighbour` | `CG1Packet`+`GGEP` | 6346 | 23B 头，TTL/Hops，GGEP 0.5 |
| G2 | `CG2Neighbour`/`CDatagrams` | `CG2Packet`+`SGP` | 6346 | 压缩头，复合包，UDP 分片 |
| ED2K | `CEDNeighbour`/`CEDClient` | `CEDPacket`+`CEDTag` | 4661/4662 | 0xE3/0xC5/0xD4，MD4 |
| BT | `CBTClient`/`CDHT` | `CBTPacket`+`CBENode` | 6881 | bencode，68B 握手，ut_metadata/pex |
| DC | `CDCNeighbour`/`CDCClient` | `CDCPacket` | 411 | `\|` 分隔文本，$ADCGET/$ADCSND |
| HTTP | `CDownloadTransferHTTP` | 文本 | 80 | Range，206，THEX，deflate |
| HTTPS | `CDownloadTransferHTTPS` | 文本+TLS | 443 | 同上 + OpenSSL |
| FTP | `CDownloadTransferFTP` | 文本 | 21 | PASV，REST，SIZE/LIST |
| FTPS | `CDownloadTransferFTP(bFTPS)` | 文本+TLS | 21 | AUTH TLS，PBSZ 0，PROT P |
| FTPSI | `CDownloadTransferFTP(bImplicitTLS)` | 文本+TLS | 990 | 隐式 TLS |
| KAD | `CKademlia` | `CEDPacket(0xE4)` | 4662 | Kademlia UDP |
| UPnP | `CMiniUPnP` | miniupnpc | — | IGD 端口映射 |

---

## 9. 下载子系统功能实现

### 9.1 生命周期总流程（图 5）

![图 5 下载完整生命周期流程](fpc-guide-figures/05-download-flow.svg)



```
URL/磁力/搜索命中/PreConnect
   → CShareazaURL.ParseRoot()
   → Downloads.Add(url, destdir)
   → 创建 CDownload + .sd + .partial（FragmentedFile）
   → 来源发现（PreConnect / HostCache / G1 ALT / G2 ALT / ED2K GetSources / BT Tracker+DHT+PEX / DC）
   → CDownloadWithSources 源排序与选源
   → Fragments::Queue 分配片段（优先连续、避免重复请求）
   → CDownloadTransfer* 执行传输（HTTP/FTP/BT/ED2K/DC）
   → 写入 CFragmentedFile（稀疏文件 NTFS FSCTL_SET_SPARSE，阈值 8MB）
   → 校验（SHA1 / TigerTree / ED2K MD4 / BT SHA1 / MD5）
   → 全部片段完成 → CDownloadTask 分配/拷贝/合并 → MoveFileEx 到 Complete
   → 删除 .sd/.partial → Library.AddFile + LibraryBuilder 哈希/元数据入库
```

### 9.2 组合类层次（S4 拍平多重继承后的结构）

```
CShareazaFile (m_sName, m_nSize, 5 哈希, m_sURL, m_sPath, Assign/Equals/Less)
 └─ CDownloadBase (下载级基础：状态、目标路径、创建时间)
     └─ CDownloadWithSources (源列表、失败源、AddSource*、PreConnect、源排序)
         └─ CDownloadWithTransfers (传输列表、连接调度、Boost)
             └─ CDownloadWithFile (CFragmentedFile 文件片段、SetSize、本地文件)
                 └─ CDownloadWithTorrent (CBTInfo m_pTorrent + CTrackerEvent 组合)
                     └─ CDownloadWithTiger (TigerTree 元数据/校验)
                         └─ CDownloadWithSearch (搜索源、源发现周期)
                             └─ CDownloadWithExtras (CDownloadReview 列表)
                                 └─ CDownload (Pause/Resume/Allocate/Copy/Merge/Move)
```
> Pascal 中建议扁平化为 `CDownload` 一个主类 + 若干组合成员（`FSources`, `FTransfers`, `FFile`, `FTorrent`, `FTiger`, `FReviews`），更贴近 Pascal 心智且消除深层继承。

### 9.3 传输状态机（图 6）

![图 6 CDownloadTransfer 状态机](fpc-guide-figures/06-download-state.svg)



`CDownloadTransfer` 的 `m_nState` 枚举：
```
dtsNull, dtsKeepSource, dtsConnecting, dtsRequesting, dtsHeaders, dtsDownloading,
dtsFlushing, dtsTiger, dtsHashset, dtsMetadata, dtsBusy, dtsEnqueue, dtsQueued, dtsTorrent
```
聚合计数：
- `dtsCountAll = -1`
- `dtsCountNotQueued = -2`
- `dtsCountNotConnecting = -3`
- `dtsCountTorrentAndActive = -4`

### 9.4 源管理（`DownloadWithSources.cpp`，2348 行）

- `CDownloadSource`：URL、协议、IPv4/IPv6 地址、端口、`m_nAvailableRanges`（可用范围）、`m_bPushOnly`、`m_bCloseConn`、`m_bReadContent`、`m_tAttempt`、`m_nFailures`、`m_sServer`、`m_pTransfer`。
- `AddSourceHit`（按 G1/G2/ED2K/DC 命中）、`AddSourceED2K`、`AddSourceBT`、`AddSourceURL(s)`、`AddPreConnectSources`（读取 `reg.xml` 的 `<PreConnect>`，支持 `bt`/`ed2k`）。
- 去重：同 URL/同 IP:Port/同 GUID 合并；`CFailedSource` 记录失败源与冷却时间。
- 源排序 `CDownloadSourceTimeLess`：按协议优先级、速度、队列位置、最近尝试时间。
- `SourcesWanted=500`，`MaxConnectingSources=28`，`MaxAllowedFailures=10`，`ClearSourcesAfter=true`。

### 9.5 片段分配与断点续传（`FragmentedFile.cpp` / `FileFragments`）

- `Fragments::Range` / `List` / `Queue` 表示 `[begin, end)` 区间集合（外部库，零改动）。
- `CFragmentedFile::Open(path, offset, length, bWrite, name, priority)` 支持多个 `CVirtualFilePart` 映射（`.partial` 分卷），通过 `m_oFList` 管理。
- `SubtractRequested(Fragments::List)` 从待请求集合中扣除已发给某传输的片段，避免多传输重复请求；`Endgame=true` 时才允许重叠。
- 断点续传：启动时从 `.sd` 读 `<fragments>` 恢复已获区间；HTTP 用 `Range: bytes=offset-`，FTP 用 `REST offset`，BT 用 `Bitfield`/`Have`，ED2K 用 `Part` 偏移量，DC 用 `$ADCGET ... offset length`。
- 稀疏文件：大于 `SparseThreshold=8MB` 用 `DeviceIoControl(FSCTL_SET_SPARSE)` 预分配，避免立即占满磁盘。

### 9.6 后台任务（`DownloadTask.cpp`）

`CDownloadTask : CThreadImpl`，三种任务 `Allocate`（预分配）、`Copy`（拷贝本地文件到目标）、`MergeFile`（合并多分卷）；支持 `Abort()` 与进度回调 `CopyProgressRoutine`。

### 9.7 下载集合（`Downloads.cpp`，1099 行）

- `Load()`：扫描 `Incomplete\*.sd`（`\\?\` 长路径前缀）重建所有下载，再读 `Downloads.dat`。
- `Save()`：每 `SaveInterval=60s` 及退出时写所有 `.sd` 与 `Downloads.dat`。
- `FindByPath/FindByURN/FindBySHA1/FindByTiger/FindByED2K/FindByBTH/FindBySDName` 多键查找。
- 并发限制：`MaxFiles=20`、`MaxTransfers=100`、`MaxFileTransfers=10`、`MaxFileSearches=2`、`MaxConnectingSources=28`。
- 饥饿处理：`StarveTimeout=45min` 触发补源搜索，`StarveGiveUp=3h` 让位给其他下载。

---

## 10. 上传子系统功能实现

### 10.1 上传状态机与队列（图 5 反向）

`UploadState`：`upsNull, upsReady, upsConnecting, upsRequest, upsHeaders, upsQueued, upsUploading, upsResponse, upsBrowse, upsTigerTree, upsMetadata, upsPreQueue`。

`CUploadTransfer` 组合 `CShareazaFile m_oFile`（非继承）；支持 `OnRename`、`GetProgress`、`GetAverageSpeed`、`GetMaxSpeed`、`SetSpeedLimit`、`RotatingQueue`、`CalculateRating`、`HashesFromURN`、`RequestComplete`。

### 10.2 上传队列（`UploadQueues.cpp`，896 行）

- `Enqueue` / `Dequeue` / `GetPosition` / `StealPosition` / `Create` / `Delete` / `Reorder` / `SelectQueue` / `IsTransferAvailable` / `CanUpload`。
- 奖励队列：`RewardQueuePercentage=10%` 预留给上传者；`ClampdownFactor=20%`、`ClampdownFloor=8*128 Kb/s`、`FreeBandwidthValue=20*128 Kb/s`、`FreeBandwidthFactor=15%`。
- 速率与连接数：`MaxPerHost=2`、`Uploads.ThrottleMode=true`、`RotateChunkLimit=1MB`、`QueuePollMin=45s`、`QueuePollMax=120s`。
- 共享策略：`SharePartials=true`、`ShareTiger=true`、`ShareHashset=true`、`ShareMetadata=true`、`HubUnshare=true`、`AllowBackwards=true`、`BlockAgents=|Mozilla|Foxy|Fake Shareaza|`。
- 每次上传完成调用 `theApp.OnNowUploading(path)` 递增 `CLibraryFile.m_nUploadsToday/m_nUploadsTotal`。

---

## 11. 媒体库与元数据功能实现（图 14）

![图 14 媒体库索引与分布式搜索流程](fpc-guide-figures/14-library-search.svg)



### 11.1 扫描与哈希（`Library.cpp` / `LibraryBuilder.cpp` / `LibraryFolders.cpp`）

- `CLibrary::OnRun` 后台线程周期性扫描 `LibraryFolders`（`WatchFolders=true`，`WatchFoldersTimeout=5s`），跳过 `IsBadFile`（`SThumbs.dat`、`wand.dat`、隐藏/系统文件、`PrivateTypes` 列表）。
- `CLibraryBuilder::OnRun` / `HashFile` 优先级队列计算 `TigerTree(height=9)`、`SHA1`、`ED2K MD4`、`MD5`、`BTH`；高优先级 `20 MB/s`、低优先级 `2 MB/s`；结果写入 `TigerTree.dat` 与 `Library1/2.dat`。
- `CLibraryFile` 字段：路径、大小、5 种哈希与 trusted 标志、Schema 元数据 XML、共享标志、上传/下载统计、索引、GUID。
- `CLibraryMaps` 提供多键索引：`LookupFileByPath/Name/URN/SHA1/Tiger/ED2K/BTH/MD5`、`LookupFilesByHash`（哈希链批量匹配，供 `AppendSHA1Matches` 使用）、`AllocateIndex`、`CullDeletedFiles`。
- `CLibraryDictionary` 维护词项倒排索引，供本地关键词搜索；`CLibraryHistory` 记录最近 32 个文件 / 3 天历史。
- `VirtualFiles=true` 支持 `CVirtualFilePart` 组成虚拟文件；`UseFolderGUID=true` 使用 NTFS ADS 保存文件夹 GUID；`MarkFileAsDownload=true` 写 Zone.Identifier ADS。

### 11.2 元数据 Schema（`Schema.cpp` / `SchemaCache.cpp` / `SchemaMember.cpp`）

- 46 个 `.xsd` + 46 个 `.xml` 成对；`CSchemaCache::Load()` 加载 ≥46 套，否则启动失败。
- `CSchema::Load` → `LoadSchema`（类型 URI、成员定义、继承）→ `LoadDescriptor`（标题、成员、extends、type filter、header content）。
- 7 个核心类型 URI：`uriArchive`、`uriAudio`、`uriVideo`、`uriBook`、`uriCollection`、`uriImage`、`uriBitTorrent`；启动时由它们拼出 `Settings.Library.SafeExecute` 默认文件扩展名过滤集。
- `CSchemaMember` 描述字段类型、格式化、索引标志；`Instantiate` / `Validate` / `GetIndexedWords` 用于元数据解析与搜索匹配。

---

## 12. 搜索子系统功能实现（图 14）


### 12.1 查询构造（`QuerySearch.cpp`，1927 行）

`CQuerySearch` 字段：关键词表（`BuildWordList`）、大小范围、5 种哈希、Schema 约束、元数据条件、GUID、协议、端点。

序列化方法：
- `ToG1Packet()`：minSpeed + UTF-8/本地编码关键词 + GGEP `H`(HASH) / `u`(URN) / `M`(META) 块。
- `ToG2Packet()`：`/Q2/` 复合包（`/S` 词、`/SZ` 大小、`/U` URN、`/MD` 元数据、`/DA`、`/LN`/`DR`）。
- `ToEDPacket()`：ED2K 搜索包 + `WriteHashesToEDPacket`。
- `ToDCPacket()`：`$Search <pattern>|`。

反序列化：`FromPacket` → `ReadG1Packet/ReadGGEP`、`ReadG2Packet`、`ReadDCPacket`、`CheckOverflow`、`CheckValid`。

**匹配算法**：`Match` → `WordMatch`（词项全包含、大小写不敏感、词边界）+ `NumberMatch`（大小范围、比特率/时长等数值条件）+ `MatchMetadata` / `MatchMetadataShallow`（Schema 字段匹配）。

### 12.2 本地命中（`LocalSearch.cpp`，1284 行）

- `Execute` → `ExecuteSharedFiles`（`LibraryMaps.Browse` + `LibraryDictionary`）/ `ExecutePartialFiles`（下载中的部分文件）。
- `IsValidForLibraryHit` / `IsValidForDownloadHit` 过滤隐私类型与共享策略。
- `IsHitPacketFull(pPacket, nHits)`：G1 达到 `Settings.Gnutella.HitsPerPacket=8` 或包长 ≥ `MAX_QUERY_PACKET_SIZE=16384`；G2 达到 `Settings.Gnutella.MaxHits=64`；DC 单包发送。
- `AddLibraryHit`/`AddDownloadHit` → `AddHitG1/AddHitG2/AddHitDC` → `CreatePacket`/`CreatePacketG1/CreatePacketG2`。

### 12.3 分布式搜索（`ManagedSearch.cpp` / `SearchManager.cpp`）

- `CManagedSearch::Start()` 创建 GUID；`Execute()` 周期性调用 `ExecuteNeighbours`、`ExecuteSources`、`ExecuteG1Mesh`、`ExecuteG2Mesh`、`ExecuteDonkeyMesh`。
- 节流：`Search.GeneralThrottle=200ms`、`MediumPriorityThrottle=800ms`、`LowestPriorityThrottle=30s`；G1 `QueryThrottle=120s`、G2 `QueryThrottle=120s` / `QueryGlobalThrottle=125ms`、ED2K `QueryGlobalThrottle=1000ms`、DC `QueryThrottle=120s`。

### 12.4 命中解析（`QueryHit.cpp`，1801 行）

- `FromG1Packet` / `FromG2Packet` / `FromEDPacket` / `FromDCPacket`，`ReadGGEP` 解析 `H` 哈希与 `u` URN 链，`ParseAttributes` / `ParseXML` 提取元数据，`CheckValid` 过滤垃圾，`Resolve` 解析 IP/端口，`Assign` 归并重复命中。
- 命中结果先过 `Security.IsDenied` → `ResultFilters`（`Filters.dat`）→ 交 `Downloads.Add` 或 `CDownloadWithSources.AddSourceHit`。

---

## 13. 安全子系统功能实现（图 15）

![图 15 安全规则与访问控制判定流程](fpc-guide-figures/15-security-flow.svg)



`CSecureRule`（`SecureRule.h`）：
- `RuleType`：`srAddress`（IPv4 + 掩码）、`srContentAny`、`srContentAll`、`srContentRegExp`、`srAddressIPv6`（IPv6 + 前缀长度）。
- `Action`：`srNull`、`srAccept`、`srDeny`。
- 过期：`srIndefinite=0`（永久）、`srSession=1`（会话）；`m_nExpire` 为绝对时间戳或会话标记；`m_nToday/m_nEver` 命中计数。
- `MaskFix()` 规范化 IPv4 掩码；`IsExpired(now, bSession)`；`Match` 四个重载（IPv4/IPv6/内容文本/文件+查询）。

`CSecurity::IsDenied` 判定顺序：
1. 检查 miss cache（近期拒绝的 IP/内容直接拒绝，避免全表扫描）。
2. 加锁 `m_pSection`，先调用 `ExpireRules` 清理过期规则，再 `CheckRules` 遍历 `m_pRules`。
3. `srAccept` 立即放行；`srDeny` 命中则拒绝并缓存。

`CSecurity::Ban` 三种重载（文件 / IPv4 / IPv6），封禁时长由 `ApplyBanLength` 统一映射：
| `nBanLength` | 过期 | 注释 |
|---|---|---|
| 0 | `srIndefinite` | `Ban` |
| 1 | `srSession` | `Session Ban` |
| 2 | `tNow + 300` | `Temp Ignore` |
| 3 | `tNow + 1800` | `Temp Ignore` |
| 4 | `tNow + 7200` | `Temp Ignore` |
| 5 | `tNow + 604800` | `Client Block` |
| 其他 | `srSession` | `Session Ban` |

持久化 `Security.dat`（XML）；`FromXML`/`ToXML`/`Import`（Gnucleus 格式导入）。

---

## 14. 作者补充：容易遗漏的关键细节

> 这一节是**从真实调试与回归中沉淀的坑**，不读源码极易踩中，请务必逐条落实。

### 14.1 删除日志时的副作用陷阱
原始工程有 725+ 处无保护 `wprintf/printf`。清理日志时**必须保留**以下两类：
1. **空体 `if/else if` 条件中的函数调用**，例如 `QueryHit.cpp` 与 `QuerySearch.cpp` 的 `fromUrn` 链：
```cpp
if (      oSHA1.fromUrn(  strURN.c_str() ) );
else if ( oTiger.fromUrn( strURN.c_str() ) );
else if ( oED2K.fromUrn(  strURN.c_str() ) );
...
```
条件就是解析动作本身；删掉后磁力/G1/G2 URN 解析完全失效。
2. **带副作用的条件表达式**：`UVLoop.Start()`、`WaitForSingleObject(hDone,5000)`、`SetFileSecurityW(...)`、`Read(strLine)` 与超长行截断。**Pascal 化时把这些调用写成独立语句，不要与日志耦合。**

### 14.2 门禁依赖的日志关键字
测试脚本不解析二进制，只读 stdout 文本。以下关键字必须输出：
- `Welcome to Shareaza 2.7.10.6 !`（启动横幅）
- `AddDownload: "<displayName>"`（`magnet_test.py` 据此判断 `smoke.bin` 已解析）
- `Completed download of "<name>".`、`Moving "...Incomplete\...partial" to "...Complete\"...`（`regression.py` 下载判定）
- `Uploading file "<name>" to host 127.0.0.1...`（上传判定）
- `Shutting down Shareaza network core...`（优雅退出判定）
- `Library successfully saved to: ...\Library1.dat` / `Library2.dat`（保存判定）
- 不得出现 `[ERROR]` 或 `Segmentation`（崩溃判定）

### 14.3 路径、编码与文件系统
- Windows 路径统一用 `UnicodeString`；长路径与通配符扫描加 `\\?\` 前缀。
- 网络文本：G1/G2/Magnet/HTTP 为 UTF-8；ED2K/DC 视代码页（`TorrentCodePage`）；`Conv::Utf8` / `Conv::Wide` 双向转换必须严格校验非法字节。
- 文件原子替换：`MoveFileEx(tmp, dst, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)`。
- NTFS ADS：`MarkFileAsDownload`（Zone.Identifier）、`LoadGUID`/`SaveGUID`、`UseFolderGUID`。
- 稀疏文件：`FSCTL_SET_SPARSE`，阈值 `Settings.Downloads.SparseThreshold=8MB`。

### 14.4 字符串与文件名随机化
未完成文件命名为 `rand_<随机数字>.partial` 与 `rand_<随机数字>.sd`，`.sd` 内 `<part name="data.bin">` 才是真实文件名；不要假设 `.partial` 与真实文件同名。

### 14.5 本机联调环境干扰（真实发生过）
- 本机 qBittorrent 持续向回归沙箱写入 `127.0.0.1:56116` 回环源，会导致退出超时 `rc=1`。排查时清理 `.workbuddy/regression-run/AppData/reg.xml` 与 `*.sd` 中的回环源，**不要结束用户进程**。
- `resume_test.py` **不会自启服务器**，必须先单独运行 `python .workbuddy/resume_test_server.py`（监听 18780/18781/18782/18783/990），否则五协议全部 180s 超时 FAIL。
- 每次代码修改后必须重新构建再跑门禁；历史上曾出现“跑的是旧 exe 导致误判 PASS”。

### 14.6 异常与错误处理
- 原始 C++ 使用 `RazaThrowUserException()` / `CRazaFileException` 处理坏包与文件错误；Pascal 侧应转换为返回值 `Boolean` 或局部 `try..except`，**异常绝不跨越 C `.o` 边界**。
- 内存所有权：显式 `New`/`Dispose`，禁止跨模块隐式释放；所有解析失败路径都要释放已分配的包/文档对象。

### 14.7 性能与体积基线（供对照）

| 指标 | 值 |
|---|---|
| MinSizeRel 大小 | 7,333,888 字节 |
| 系统 DLL 依赖数 | 12（`DEPCOUNT=12`，无第三方 DLL） |
| 构建配置 | 仅 `Debug` 与 `MinSizeRel` |
| clang 语法检查 | 132 文件 / 0 错误 |
| 编译单元 | 123 个 `.cpp`（另 HashLib） |

### 14.8 常见故障排查表

| 症状 | 根因 | 处置 |
|---|---|---|
| 启动只输出 3 行后卡住 | libuv 事件循环未启动 / DNS 与传输无事件 | 确认 `UVLoop.Start()` 被调用 |
| 磁力链 rc=1 且无 `smoke.bin` | `AddDownload: "%s"` 日志缺失或 `fromUrn` 链被删 | 恢复两处 |
| 下载到 0 字节 `.partial`、size=-1 | 本地测试服务器未启动 / Content-Range 未解析 | 启动 `resume_test_server.py` |
| 握手在 `ReadResponse` 停滞 | `Read(strLine)` 与超长行截断被删 | 恢复 `ShakeNeighbour::ReadResponse` |
| IPC 令牌文件权限失败 | `SetFileSecurityW` 被误删 | 恢复 ACL 设置 |
| 退出卡死 | IPC 未先停 / `UVLoop.RunInLoop` 持锁等待 | 按 2.1 顺序退出，禁锁内同步等待 |

---

## 15. 构建、测试门禁与验收标准

### 15.1 项目构建约定

- 仅构建并验证 **`Debug` 与 `MinSizeRel`** 两种配置（不构建 `Release` / `RelWithDebInfo`）。
- `shareaza/CMakeLists.txt` 中 `CMAKE_BUILD_TYPE` 默认 `MinSizeRel`，可选列表仅 `Debug` 与 `MinSizeRel`。
- 常用构建目录：`cmake-build-atl-debug`（Debug）、`cmake-build-atl-minsizerel-pdb`（MinSizeRel 带 PDB）。
- 原工程使用 clang-cl + thin LTO + `/clang:-Oz` + `/GR-` + `/Gy /Gw` + `/OPT:REF /OPT:ICF` + `/ENTRY:wmainCRTStartup`，静态 CRT（`/MT`）。

**Free Pascal 构建建议**：
```bash
fpc -Mobjfpc -Sh -O3 -Os -XX -Xs -CX -vewnhi -Fu<units> -FE<out> Shareaza.pas
```
如采用 clang64 编译外部库 `.o`，需保证 `-static-libstdc++ -static-libgcc` 与 Win64 Microsoft x64 ABI 一致；FPC 侧通过 `{$link 'xxx.o'}` 静态链接。

### 15.2 七道验收门禁（全部 PASS 才可交付）

| # | 门禁 | 命令 | 通过标准 |
|---|---|---|---|
| 1 | 语法/类型检查 | `python .workbuddy/run_gates.py clang` | 132 文件 / 0 错误（Pascal 版对应全单元编译 0 错误） |
| 2 | 双配置构建 | `python .workbuddy/run_gates.py build` | `MIN=0 DBG=0`，`MIN built=True`、`DBG built=True`，`DEPCOUNT=12` |
| 3 | 核心回归 | `python .workbuddy/run_gates.py reg` → `regression.py` | `DOWNLOAD=PASS UPLOAD=PASS SHUTDOWN=PIPE_SHUTDOWN RC=0` |
| 4 | 磁力入口 | 同上 → `magnet_test.py` | `MAGNET_GATE PASS RC 0 SENT True`（含 `smoke.bin`） |
| 5 | 一号链接 | `python .workbuddy/run_gates.py smoke` | `LINK1 rc=0 sent=True crash=False` |
| 6 | 五协议断点续传 | 先启 `resume_test_server.py`，后 `python .workbuddy/resume_test.py` | `HTTP=PASS HTTPS=PASS FTP=PASS FTPS=PASS FTPSI=PASS`，服务器日志出现 ≥11 次 `Range:`/`REST` |
| 7 | 依赖与体积 | `dumpbin /DEPENDENTS` + 文件大小 | 仅 12 个 Windows 系统 DLL，无第三方 DLL |

**一号链接（固定 magnet）**：
```
magnet:?xt=urn:bitprint:PJRBGAZHZYSWFJJTGK7G7CINPOG4ACXM.B6YEYQHF2K4UMSFFWR4MVK6MTUTQ52MXRMTQVJA&xt=urn:ed2khash:e465db484c7ee2f5737af018b92a5e69&dn=Shareaza_2.7.10.2_x64.exe&xl=7437220
```
验证流程：`exe -destdir <Complete> <URI>` → 35 秒后经 IPC 发 `IPC_SHUTDOWN` → 等 90 秒 → 检查 `rc=0`、`sent=True`、无 `[ERROR]`/`Segmentation`、日志解析出 `Shareaza_2.7.10.2_x64.exe` 并连接真实源。

**五协议断点续传**：本地服务器把 5 MiB `data.bin` 按 2 MiB 分块发送，强制客户端用 Range/REST 续传；端口 HTTP 18780、HTTPS 18781、FTP 18782、FTPS 18783、FTPSI 990。

### 15.3 阶段迁移与验收（图 17）

![图 17 Free Pascal 迁移路线图与阶段验收](fpc-guide-figures/17-fpc-migration.svg)



| 阶段 | 实现单元 | 阶段验收 |
|---|---|---|
| P0 基础设施 | NativeTypes / Sync / UVLoop / Registry / Settings / Strings / XML | 空启动 + `Settings.Save()` + `reg.xml` 读写一致 |
| P1 网络与协议底座 | Buffer / Packet / Connection / Transfer / Transfers / 各 Packet 编解码 | 包字节布局与图 13 逐字节对照通过 |
| P2 邻居与握手 | ShakeNeighbour / Neighbours / 各 Neighbour / Discovery / HostCache / Security | G1/G2 握手序列与图 8 一致 |
| P3 下载核心 | CDownload* / FragmentedFile / HTTP·FTP 传输 | `regression.py` + 五协议断点续传 PASS |
| P4 P2P 下载与上传 | BT / ED2K / DC / Upload* | `magnet_test.py` + 一号链接 PASS |
| P5 媒体库与搜索 | Library* / Schema* / Query* / LocalSearch / ManagedSearch / QHT | 本地搜索与共享命中正确 |
| P6 全门禁 | 全部 | 7 道门禁全 PASS，体积/依赖基线达标 |

---

## 附录 A：核心常量、枚举与协议码表

### A.1 下载传输状态（同 9.3）

`dtsNull=0, dtsKeepSource=1, dtsConnecting=2, dtsRequesting=3, dtsHeaders=4, dtsDownloading=5, dtsFlushing=6, dtsTiger=7, dtsHashset=8, dtsMetadata=9, dtsBusy=10, dtsEnqueue=11, dtsQueued=12, dtsTorrent=13`；聚合：`dtsCountAll=-1, dtsCountNotQueued=-2, dtsCountNotConnecting=-3, dtsCountTorrentAndActive=-4`。

### A.2 上传状态（同 10.1）

`upsNull=0, upsReady=1, upsConnecting=2, upsRequest=3, upsHeaders=4, upsQueued=5, upsUploading=6, upsResponse=7, upsBrowse=8, upsTigerTree=9, upsMetadata=10, upsPreQueue=11`。

### A.3 邻居状态与角色

```c
nrsNull, nrsConnecting, nrsHandshake1, nrsHandshake2, nrsHandshake3,
nrsRejected, nrsClosing, nrsConnected
// 角色：ntNode（同为 Hub/Ultrapeer）、ntHub（对端是上级 Hub）、ntLeaf（对端是下级叶）
PONG_NEEDED_BUFFER = 32
```

### A.4 安全规则与模式

```c
RuleType: srAddress, srContentAny, srContentAll, srContentRegExp, srAddressIPv6
Action:   srNull, srAccept, srDeny
Expire:   srIndefinite=0, srSession=1
MODE_AUTO=0, MODE_LEAF=1, MODE_HUB=2, MODE_ULTRAPEER=2
CONNECTION_AUTO=0, CONNECTION_FIREWALLED=1, CONNECTION_OPEN=2,
CONNECTION_OPEN_TCPONLY=3, CONNECTION_OPEN_UDPONLY=4
```


### A.5 G1 包类型

`0x00 Ping, 0x01 Pong, 0x02 Bye, 0x30 QueryRoute, 0x31 Vendor, 0x32 VendorApp, 0x40 Push, 0x80 Query, 0x81 Hit`；`G1_PACKET_HIT_SEP=0x1C`。

### A.6 BT 消息与扩展

| 常量 | 值 |
|---|---|
| `BT_PACKET_CHOKE / UNCHOKE / INTERESTED / NOT_INTERESTED` | 0 / 1 / 2 / 3 |
| `HAVE / BITFIELD / REQUEST / PIECE / CANCEL / DHT_PORT` | 4 / 5 / 6 / 7 / 8 / 9 |
| `EXTENSION` | 20 |
| Shareaza `HANDSHAKE / SOURCE_REQUEST / SOURCE_RESPONSE` | 128 / 129 / 130 |
| `KEEPALIVE` | 255（4 字节长度=0） |
| 扩展子 ID `HANDSHAKE / UT_PEX / UT_METADATA / LT_TEX / NOP` | 0 / 1 / 2 / 3 / 255 |
| `UT_METADATA_REQUEST / DATA / REJECT` | 0 / 1 / 2 |
| `BT_HANDSHAKE_SOURCE` | 2 |

### A.7 ED2K 常量

`ED2K_VERSION=0x3D`；协议字节 `0xE3`(eDonkey)、`0xC5`(eMule)、`0xD4`(packed)、`0xE4`(KAD)、`0xE5`(KAD packed)、`0xD0/D1`(RevConnect)；`.met` 首字节 `0x0E/0x0F`；`IsLowID(id)= id>0 && id<16777216`；客户端 Tag `0x01 NAME, 0x0F PORT, 0x11 VERSION, 0x20 SERVER_FLAGS, 0x55 MODVERSION, 0xED LAN_PEER, 0xEE SUPPORT_VCNT, 0xEF EMULECOMPAT_OPTIONS, 0xF9 UDPPORTS, 0xFA FEATUREVERSIONS, 0xFB SOFTWAREVERSION, 0xFC BUDDYIP, 0xFD BUDDYUDP, 0xFF UNKNOWN3`；eMule Tag `0x20 COMPRESSION, 0x21 UDPPORT, 0x22 UDPVER, 0x23 SOURCEEXCHANGE, 0x24 COMMENTS, 0x25 EXTENDEDREQUEST, 0x26 COMPATIBLECLIENT, 0x27 FEATURES, 0x3E L2HAC, 0x94 OS_INFO, 0x99 MOD_PLUS`；特性版本 `COMPRESSION=1, UDP=2, SOURCEEXCHANGE=2, COMMENTS=1, EXTENDEDREQUEST=2, AICH=0, SECUREID=0`。

### A.8 SGP 哈希与 IPC 常量

```c
IPv4: SGPHostHash = (b1+b2+b3+b4+port+sequence) & 0xff
IPv6: SGPHostHash = (sum(16 bytes)+port+sequence) & 0xff
IPC:  "SIPC" + cmd(4) + token(64) + payloadBytes(4), MAX_PAYLOAD=65536
      IPC_ADDDOWNLOAD=1, IPC_OPEN=2, IPC_SCHEDULER=3, IPC_SHUTDOWN=4
```

### A.9 核心事件与 HTTP 状态页

```c
CORE_SHUTDOWN=1, CORE_SANITY_CHECK=2, CORE_NOW_UPLOADING=3,
CORE_URL=4, CORE_TORRENT=5, CORE_IMPORT=6
HttpPage: httpPageOk, httpPageFileNotFound, httpPageHashMismatch,
          httpPageBusy, httpPageBadRange, httpPageDisabled
```

---

## 附录 B：GGEP 与 G2 包类型全表

### B.1 GGEP 项 ID（`G1Packet.h`）

| ID | 含义 | ID | 含义 |
|---|---|---|---|
| `BH` | Browse Host | `H` | 哈希查询 |
| `DU` | Daily Uptime | `u` | URN 查询 |
| `GUE` | Unicast Support | `LF` | Large File |
| `VC` | Vendor Info | `PR` | Partial Result |
| `UP` | UP Support | `PRU` | Partial Result Unverified |
| `QK` | Query Key Support | `XQ` | Extended Query |
| `SO` | Secure OOB | `RPS/RPH/RPI/RPT` | Return Path 源/跳/本节点/TTL |
| `MCAST` | Multicast Response | `S1` | SHA1 |
| `PUSH` / `PUSH_TLS` | Push Proxy | `TT` | TigerTree Root |
| `ALT` / `ALT_TLS` | Alternate Locations | `SV` | SHA1 Valid |
| `IP` | IP:Port | `TLS` | TLS Support |
| `UDPHC` | UDP Host Cache | `DHT` / `DHTIPP` | DHT Support / IPPorts |
| `SCP` | Support Cache Pongs | `WH` | Feature Query |
| `IPP` / `IPP_TLS` | Packed IPPorts | `NP` | No Proxy |
| `PHC` | Packed HostCaches | `M` | Meta |
| `LOC` | Client Locale | `CT` | Creation Time |
| `FW` | FW Transfer | `SB` / `SIG` | Secure Block / Signature |
`GGEP_HEADER_HASH("H")` 首字节：`0x01 SHA1(20B)`、`0x02 Bitprint(SHA1 20B + Tiger 24B)`、`0x03 MD5(16B)`、`0x04 UUID(16B)`、`0x05 MD4/ED2K(16B)`。

### B.2 G2 包类型（压缩 8 字节映射为 4 字符路径，节选核心）

| 路径 | 常量 | 说明 |
|---|---|---|
| `/PI` `/PO` | `G2_PACKET_PING/PONG` |  ping/pong |
| `/Q2` `/QH2` | `QUERY` / `HIT` | 查询/命中 |
| `/Q2/S` `/Q2/MD` `/Q2/DA` | `QUERY_SEARCH/METADATA/...` | 关键词/元数据 |
| `/QH2/H` `/QH2/H/ID` `/QH2/H/DN` `/QH2/H/SZ` `/QH2/H/ALT` `/QH2/H/MD` `/QH2/H/CT` `/QH2/H/PART` | `HIT_DESCRIPTOR/OBJECT_ID/NAME/.../ALT/METADATA/CREATION_TIME/PARTIAL` | 命中描述符 |
| `/KHL` `/KHLA` `/KHLR` | `KHL/KHL_ANS/KHL_REQ` | 主机缓存交换 |
| `/LNI` `/FW` | `LNI/FW` | 叶节点信息/防火墙标志 |
| `/HAW` | `HAW` | Hub 通告 |
| `/QKA` `/QKR` `/QKY` | `QUERY_KEY_ANS/REQ/QKY` | 查询密钥 |
| `/QHT` | `QHT` | 查询哈希表 |
| `/PUSH` | `PUSH` | 防火墙推送 |
| `/CRAWL*` | `CRAWL_REQ/ANS/REXT/RGPS/RLEAF/RNAME` | 网络爬行 |
| `/UPRO` `/BUP` | `PROFILE/BROWSE_PROFILE` | 用户资料 |
| `/NA` `/GU` `/NH` `/NL` `/HS` | `NODE_ADDRESS/NODE_GUID/NEIGHBOUR_HUB/NEIGHBOUR_LEAF/HUB_STATUS` | 节点与邻居信息 |
| `/S` `/H` `/G` | `HORIZON/HIT_GROUP/GROUP_ID` | 视界与分组 |
| `/BODY` `/BOGUS` | `BODY/BOGUS` | 负载/无效 |

## 16. 逐文件复刻清单（123 个 C++ 翻译单元 → Pascal 单元）

每个 C++ 文件对应一个同名 Pascal 单元（去掉 `.cpp` 加 `.pas`），下表给出该文件必须实现的全部功能，作为逐项勾选清单。

| # | 原始文件 | Pascal 单元 | 必须实现的功能 |
|---|---|---|---|
| 1 | `BENode.cpp` | `uBENode.pas` | BT bencode 节点树（字典/列表/整数/字符串） |
| 2 | `BTClient.cpp` | `uBTClient.pas` | BT PeerWire 客户端、握手、扩展协议、UT-PEX/METADATA |
| 3 | `BTClients.cpp` | `uBTClients.pas` | BT 客户端集合与调度 |
| 4 | `BTInfo.cpp` | `uBTInfo.pas` | .torrent 文件解析/生成、文件校验、tracker 列表 |
| 5 | `BTPacket.cpp` | `uBTPacket.pas` | BT 消息封包、Shareaza 扩展、CDHT KRPC 实现 |
| 6 | `BTTrackerRequest.cpp` | `uBTTrackerRequest.pas` | HTTP/UDP Tracker 请求线程与响应解析 |
| 7 | `Buffer.cpp` | `uBuffer.pas` | 动态字节缓冲 CBuffer |
| 8 | `BufferCompression.cpp` | `uBufferCompression.pas` | zlib/bzip2 压缩辅助 |
| 9 | `Connection.cpp` | `uConnection.pas` | 非阻塞 socket 连接、重叠 I/O、带宽限流基类 |
| 10 | `CrawlSession.cpp` | `uCrawlSession.pas` | G2 网络爬行会话 |
| 11 | `DCClient.cpp` | `uDCClient.pas` | DC++ P2P 客户端、$ADCGET/$ADCSND 与 $Lock/$Key |
| 12 | `DCClients.cpp` | `uDCClients.pas` | DC 客户端集合 |
| 13 | `DCNeighbour.cpp` | `uDCNeighbour.pas` | DC++ Hub 连接、命令分发、文件列表 |
| 14 | `DCPacket.cpp` | `uDCPacket.pas` | DC 文本包（| 分隔）解析与池 |
| 15 | `Datagram.cpp` | `uDatagram.pas` | G2 UDP 入站数据报重组 |
| 16 | `DatagramPart.cpp` | `uDatagramPart.pas` | G2 SGP 出站分片、压缩、确认表 |
| 17 | `Datagrams.cpp` | `uDatagrams.pas` | G2 UDP 监听、发送队列、SGPHostHash 校验 |
| 18 | `DiscoveryServices.cpp` | `uDiscoveryServices.pas` | 引导服务器与 WebCache 更新线程 |
| 19 | `Download.cpp` | `uDownload.pas` | CDownload 主对象、暂停/恢复/分配/合并/移动 |
| 20 | `DownloadBase.cpp` | `uDownloadBase.pas` | 下载基类（名称、大小、状态） |
| 21 | `DownloadGroup.cpp` | `uDownloadGroup.pas` | 下载分组 |
| 22 | `DownloadGroups.cpp` | `uDownloadGroups.pas` | 下载分组集合与持久化 |
| 23 | `DownloadSource.cpp` | `uDownloadSource.pas` | 下载源对象（URL/地址/可用范围/失败次数） |
| 24 | `DownloadTask.cpp` | `uDownloadTask.pas` | 预分配/拷贝/合并后台线程 |
| 25 | `DownloadTransfer.cpp` | `uDownloadTransfer.pas` | 下载传输基类与状态机（dts*） |
| 26 | `DownloadTransferBT.cpp` | `uDownloadTransferBT.pas` | BT 片请求、Bitfield、Endgame 传输 |
| 27 | `DownloadTransferDC.cpp` | `uDownloadTransferDC.pas` | DC $ADCGET 下载、Tiger 元数据 |
| 28 | `DownloadTransferED2K.cpp` | `uDownloadTransferED2K.pas` | ED2K Part 请求、哈希集、队列排名 |
| 29 | `DownloadTransferFTP.cpp` | `uDownloadTransferFTP.pas` | FTP/FTPS/FTPSI 状态机、PASV/REST/TLS |
| 30 | `DownloadTransferHTTP.cpp` | `uDownloadTransferHTTP.pas` | HTTP/HTTPS Range、THEX、deflate 传输 |
| 31 | `DownloadWithExtras.cpp` | `uDownloadWithExtras.pas` | 下载评价与附加信息 |
| 32 | `DownloadWithFile.cpp` | `uDownloadWithFile.pas` | CFragmentedFile 文件片段与 SetSize |
| 33 | `DownloadWithSearch.cpp` | `uDownloadWithSearch.pas` | 下载源搜索周期 |
| 34 | `DownloadWithSources.cpp` | `uDownloadWithSources.pas` | 源管理、PreConnect、AddSource*、排序 |
| 35 | `DownloadWithTiger.cpp` | `uDownloadWithTiger.pas` | TigerTree 元数据与校验 |
| 36 | `DownloadWithTorrent.cpp` | `uDownloadWithTorrent.pas` | BT 种子与 Tracker 事件组合 |
| 37 | `DownloadWithTransfers.cpp` | `uDownloadWithTransfers.pas` | 传输集合与连接调度 |
| 38 | `Downloads.cpp` | `uDownloads.pas` | 下载任务集合、.sd 加载/保存、多键查找 |
| 39 | `EDClient.cpp` | `uEDClient.pas` | ED2K 客户端连接、Hello/FileRequest/Part |
| 40 | `EDClients.cpp` | `uEDClients.pas` | ED2K 客户端集合与合并 |
| 41 | `EDNeighbour.cpp` | `uEDNeighbour.pas` | ED2K 服务器连接、登录、搜索、来源 |
| 42 | `EDPacket.cpp` | `uEDPacket.pas` | ED2K 包封包/解包、CEDTag、Deflate/Inflate |
| 43 | `FragmentedFile.cpp` | `uFragmentedFile.pas` | 虚拟分片文件、稀疏文件、片段读写 |
| 44 | `G1Neighbour.cpp` | `uG1Neighbour.pas` | G1 邻居包分发与路由 |
| 45 | `G1Packet.cpp` | `uG1Packet.pas` | G1 23B 包、GGEP 主机缓存、HUGE/XML、Ping/Pong |
| 46 | `G2Neighbour.cpp` | `uG2Neighbour.pas` | G2 邻居包分发、LNI/KHL/HAW/Query/Push |
| 47 | `G2Packet.cpp` | `uG2Packet.pas` | G2 压缩头、复合包、路径寻址、字符串编解码 |
| 48 | `GGEP.cpp` | `uGGEP.pas` | GGEP 0.5 块与项编解码 |
| 49 | `GProfile.cpp` | `uGProfile.pas` | G2 个人资料 Profile.xml |
| 50 | `Handshake.cpp` | `uHandshake.pas` | Push 主动回连握手 |
| 51 | `Handshakes.cpp` | `uHandshakes.pas` | 被动/主动握手集合 |
| 52 | `HashDatabase.cpp` | `uHashDatabase.pas` | TigerTree.dat 哈希库 |
| 53 | `HeadlessIPC.cpp` | `uHeadlessIPC.pas` | 命名管道 + 令牌 + ACL 单实例 IPC |
| 54 | `HostCache.cpp` | `uHostCache.pas` | G1/G2/ED2K/DC/BT 主机缓存与持久化 |
| 55 | `HttpRequest.cpp` | `uHttpRequest.pas` | HTTP 请求工作线程（发现服务/WebCache） |
| 56 | `HubHorizon.cpp` | `uHubHorizon.pas` | G2 Hub 视界池 |
| 57 | `Kademlia.cpp` | `uKademlia.pas` | eMule KAD 引导与 PING/PONG |
| 58 | `Library.cpp` | `uLibrary.pas` | 媒体库主对象、扫描线程、Load/Save |
| 59 | `LibraryBuilder.cpp` | `uLibraryBuilder.pas` | 哈希与元数据后台线程 |
| 60 | `LibraryBuilderInternals.cpp` | `uLibraryBuilderInternals.pas` | XML 解析与元数据提交内部实现 |
| 61 | `LibraryDictionary.cpp` | `uLibraryDictionary.pas` | 关键词倒排索引 |
| 62 | `LibraryFolders.cpp` | `uLibraryFolders.pas` | 共享文件夹配置 |
| 63 | `LibraryHistory.cpp` | `uLibraryHistory.pas` | 库变更历史 |
| 64 | `LibraryMaps.cpp` | `uLibraryMaps.pas` | 路径/名称/哈希多键索引与命中查询 |
| 65 | `LocalSearch.cpp` | `uLocalSearch.pas` | 本地共享/部分文件命中与发包阈值 |
| 66 | `ManagedSearch.cpp` | `uManagedSearch.pas` | 分布式搜索调度与节流 |
| 67 | `MatchObjects.cpp` | `uMatchObjects.pas` | 搜索匹配对象封装 |
| 68 | `MiniUPnP.cpp` | `uMiniUPnP.pas` | miniupnpc 端口映射线程 |
| 69 | `Neighbour.cpp` | `uNeighbour.pas` | G1/G2 邻居基类、状态机、流量统计 |
| 70 | `Neighbours.cpp` | `uNeighbours.pas` | 邻居集合与按协议计数 |
| 71 | `NeighboursBase.cpp` | `uNeighboursBase.pas` | 邻居集合基础容器 |
| 72 | `NeighboursWithConnect.cpp` | `uNeighboursWithConnect.pas` | 手动/自动连接与 EnableProtocolForManualConnect |
| 73 | `NeighboursWithED2K.cpp` | `uNeighboursWithED2K.pas` | ED2K 相关邻居辅助 |
| 74 | `NeighboursWithG1.cpp` | `uNeighboursWithG1.pas` | G1 相关邻居辅助 |
| 75 | `NeighboursWithG2.cpp` | `uNeighboursWithG2.pas` | G2 Hub/Leaf 能力判定与路由 |
| 76 | `NeighboursWithRouting.cpp` | `uNeighboursWithRouting.pas` | 查询路由与转发 |
| 77 | `Network.cpp` | `uNetwork.pas` | Winsock、监听、DNS、TLS、出站连接与带宽 |
| 78 | `Packet.cpp` | `uPacket.pas` | CPacket 基类与对象池 |
| 79 | `PacketBuffer.cpp` | `uPacketBuffer.pas` | G1 包去重缓存 |
| 80 | `PongCache.cpp` | `uPongCache.pas` | G1 Pong 缓存 |
| 81 | `QueryHashGroup.cpp` | `uQueryHashGroup.pas` | QHT 分组 |
| 82 | `QueryHashMaster.cpp` | `uQueryHashMaster.pas` | QHT 主表 |
| 83 | `QueryHashTable.cpp` | `uQueryHashTable.pas` | 查询哈希表（Bloom 位表） |
| 84 | `QueryHit.cpp` | `uQueryHit.pas` | G1/G2/ED2K/DC 命中解析、GGEP HASH/URN |
| 85 | `QueryKeys.cpp` | `uQueryKeys.pas` | G2 查询密钥管理 |
| 86 | `QuerySearch.cpp` | `uQuerySearch.pas` | 查询构造/解析、GGEP HASH/URN、匹配算法 |
| 87 | `Registry.cpp` | `uRegistry.pas` | reg.xml 注册表模拟、PreConnect 读取 |
| 88 | `ResultFilters.cpp` | `uResultFilters.pas` | 搜索结果过滤器 |
| 89 | `RouteCache.cpp` | `uRouteCache.pas` | G1 路由缓存 |
| 90 | `Scheduler.cpp` | `uScheduler.pas` | 计划任务执行 |
| 91 | `Schema.cpp` | `uSchema.pas` | 元数据 Schema 加载与校验 |
| 92 | `SchemaCache.cpp` | `uSchemaCache.pas` | 46 套 Schema 缓存 |
| 93 | `SchemaMember.cpp` | `uSchemaMember.pas` | Schema 字段定义 |
| 94 | `SearchManager.cpp` | `uSearchManager.pas` | 搜索管理器 |
| 95 | `SecureRule.cpp` | `uSecureRule.pas` | 安全规则对象、匹配、XML |
| 96 | `Security.cpp` | `uSecurity.pas` | 安全规则集合、封禁、miss cache、持久化 |
| 97 | `Settings.cpp` | `uSettings.pas` | 281 项配置描述符与加载/保存 |
| 98 | `ShakeNeighbour.cpp` | `uShakeNeighbour.pas` | Gnutella 0.6 握手、头解析、角色判定 |
| 99 | `Shareaza.cpp` | `uShareaza.pas` | wmain 入口、CShareazaApp、命令行解析、IPC 分发、AddDownload 导出、主线程任务泵 |
| 100 | `ShareazaFile.cpp` | `uShareazaFile.pas` | 文件元数据基类（名称/大小/5 哈希） |
| 101 | `ShareazaThread.cpp` | `uShareazaThread.pas` | 线程辅助 |
| 102 | `ShareazaURL.cpp` | `uShareazaURL.pas` | 全 scheme URL/磁力链解析 |
| 103 | `SharedFile.cpp` | `uSharedFile.pas` | 共享文件对象 |
| 104 | `SharedFolder.cpp` | `uSharedFolder.pas` | 共享文件夹对象 |
| 105 | `StdAfx.cpp` | `uStdAfx.pas` | 公共头、协议表、ShareazaCreateGuid、inline 工具 |
| 106 | `Strings.cpp` | `uStrings.pas` | SplitTokens 等原生字符串工具 |
| 107 | `Transfer.cpp` | `uTransfer.pas` | CTransfer 基类（协议、限流、地址） |
| 108 | `TransferFile.cpp` | `uTransferFile.pas` | 传输文件句柄表 |
| 109 | `Transfers.cpp` | `uTransfers.pas` | libuv 驱动传输集合 |
| 110 | `UVLoop.cpp` | `uUVLoop.pas` | libuv 事件循环与 CUVWakeup 桥 |
| 111 | `UploadFile.cpp` | `uUploadFile.pas` | 上传文件对象 |
| 112 | `UploadFiles.cpp` | `uUploadFiles.pas` | 上传文件集合 |
| 113 | `UploadQueue.cpp` | `uUploadQueue.pas` | 上传队列项 |
| 114 | `UploadQueues.cpp` | `uUploadQueues.pas` | 上传队列调度与持久化 |
| 115 | `UploadTransfer.cpp` | `uUploadTransfer.pas` | 上传传输基类、评分、轮换队列 |
| 116 | `UploadTransferBT.cpp` | `uUploadTransferBT.pas` | BT 上传（ choking/unchoking） |
| 117 | `UploadTransferDC.cpp` | `uUploadTransferDC.pas` | DC $ADCSND 上传 |
| 118 | `UploadTransferED2K.cpp` | `uUploadTransferED2K.pas` | ED2K 上传与队列排名 |
| 119 | `UploadTransferHTTP.cpp` | `uUploadTransferHTTP.pas` | HTTP URI 上传与状态页 |
| 120 | `Uploads.cpp` | `uUploads.pas` | 上传集合 |
| 121 | `VendorCache.cpp` | `uVendorCache.pas` | Vendors.xml 厂商代码表 |
| 122 | `XML.cpp` | `uXML.pas` | XML 读写封装与 LoadXMLDocument |
| 123 | `ZLibWarp.cpp` | `uZLibWarp.pas` | zlib deflate/inflate 原生封装 |

> 另有 `shareaza/Hashes/HashDescriptors.cpp` 与 `HashStringConversion.cpp`（外部库 `Hashes` 一部分，通过 C ABI `.o` 链接，零改动），以及 `HashLib/`、`FileFragments/`、`dht/` 外部库目录。

## 附录 C：281 项配置默认值完整表

来源：`shareaza/Settings.cpp` 的 `CSettings::Load()` 注册表。布尔默认值以 `true/false` 表示；数值后括号为 `(Scale, Min, Max, Suffix)`；`LAN_MODE` 条件项已标注。

| Section | Name | 字段 | 默认值 / 约束 |
|---|---|---|---|
| `` | `DebugBTSources` | `General.DebugBTSources` | `false` |
| `` | `HashIntegrity` | `General.HashIntegrity` | `true` |
| `` | `ItWasLimited` | `General.ItWasLimited` | `false, true` |
| `` | `MinTransfersRest` | `General.MinTransfersRest` | `50, 1, 1, 100, L" ms"` |
| `` | `UnlimitedSettings` | `General.UnlimitedSettings` | `false` |
| `Settings` | `IgnoreXPsp2` | `General.IgnoreXPsp2` | `false` |
| `Settings` | `Language` | `General.Language` | `L"en"` |
| `Library` | `CreateGhosts` | `Library.CreateGhosts` | `true` |
| `Library` | `GhostLimit` | `Library.GhostLimit` | `1000, 1, 0, 100000, L" files"` |
| `Library` | `HighPriorityHash` | `Library.HighPriorityHash` | `false` |
| `Library` | `HighPriorityHashing` | `Library.HighPriorityHashing` | `20, 1, 1, 100, L" MB/s"` |
| `Library` | `HistoryDays` | `Library.HistoryDays` | `3, 1, 0, 365, L" days"` |
| `Library` | `HistoryTotal` | `Library.HistoryTotal` | `32, 1, 0, 100, L" files"` |
| `Library` | `LowPriorityHashing` | `Library.LowPriorityHashing` | `2, 1, 1, 100, L" MB/s"` |
| `Library` | `MarkFileAsDownload` | `Library.MarkFileAsDownload` | `true` |
| `Library` | `PrivateTypes` | `Library.PrivateTypes` | `L"|dtapart|kdbx|ps1|ps1xml|ps2|ps2xml|psc1|psc2|ws|wsf|wsc|wsh|scf|vb|vbs|vbe|js|jse|hta|scr|application|jc!|fb!|bc!|!ut|dbx|part|partial...` |
| `Library` | `QueryRouteSize` | `Library.QueryRouteSize` | `20, 1, 8, 24` |
| `Library` | `SafeExecute` | `Library.SafeExecute` | `L""` |
| `Library` | `ScanAPE` | `Library.ScanAPE` | `true` |
| `Library` | `ScanASF` | `Library.ScanASF` | `true` |
| `Library` | `ScanAVI` | `Library.ScanAVI` | `true` |
| `Library` | `ScanCHM` | `Library.ScanCHM` | `true` |
| `Library` | `ScanEXE` | `Library.ScanEXE` | `true` |
| `Library` | `ScanFLV` | `Library.ScanFLV` | `true` |
| `Library` | `ScanMP3` | `Library.ScanMP3` | `true` |
| `Library` | `ScanMPEG` | `Library.ScanMPEG` | `true` |
| `Library` | `ScanOGG` | `Library.ScanOGG` | `true` |
| `Library` | `ScanPDF` | `Library.ScanPDF` | `true` |
| `Library` | `SourceExpire` | `Library.SourceExpire` | `24*60*60, 60, 60, 7*24*60*60, L" m"` |
| `Library` | `SourceMesh` | `Library.SourceMesh` | `true` |
| `Library` | `TigerHeight` | `Library.TigerHeight` | `9, 1, 1, 64` |
| `Library` | `UseCustomFolders` | `Library.UseCustomFolders` | `true` |
| `Library` | `UseFolderGUID` | `Library.UseFolderGUID` | `true` |
| `Library` | `VirtualFiles` | `Library.VirtualFiles` | `false` |
| `Library` | `WatchFolders` | `Library.WatchFolders` | `true` |
| `Library` | `WatchFoldersTimeout` | `Library.WatchFoldersTimeout` | `5, 1, 1, 60, L" s"` |
| `Search` | `ExpandMatches` | `Search.ExpandMatches` | `false` |
| `Search` | `FilterMask` | `Search.FilterMask` | `0x168` |
| `Search` | `LowestPriorityThrottle` | `Search.LowestPriorityThrottle` | `30000, 1000, 1, 120, L" s"` |
| `Search` | `MediumPriorityThrottle` | `Search.MediumPriorityThrottle` | `800, 1, 100, 5000, L" ms"` |
| `Search` | `GeneralThrottle` | `Search.GeneralThrottle` | `200, 1, 200, 1000, L" ms"` |
| `Search` | `SchemaTypes` | `Search.SchemaTypes` | `true` |
| `Search` | `SpamFilterThreshold` | `Search.SpamFilterThreshold` | `20, 1, 0, 100, L"%"` |
| `Connection` | `ConnectThrottle` | `Connection.ConnectThrottle` | `250, 1, 0, 5000, L" ms"` |
| `Connection` | `DeleteUPnPPorts` | `Connection.DeleteUPnPPorts` | `true` |
| `Connection` | `EnableUPnP` | `Connection.EnableUPnP` | `true` |
| `Connection` | `FailureLimit` | `Connection.FailureLimit` | `3, 1, 1, 512` |
| `Connection` | `FailurePenalty` | `Connection.FailurePenalty` | `300, 1, 30, 3600, L" s"` |
| `Connection` | `FirewallState` | `Connection.FirewallState` | `CONNECTION_AUTO, 1, CONNECTION_AUTO, CONNECTION_OPEN_UDPONLY` |
| `Connection` | `IgnoreLocalIP` | `Connection.IgnoreLocalIP` | `true` |
| `Connection` | `IgnoreOwnIP` | `Connection.IgnoreOwnIP` | `true` |
| `Connection` | `IgnoreOwnUDP` | `Connection.IgnoreOwnUDP` | `true` |
| `Connection` | `InBind` | `Connection.InBind` | `false` |
| `Connection` | `InPort` | `Connection.InPort` | `protocolPorts[ PROTOCOL_G2 ], 1, 1, 65535` |
| `Connection` | `InSpeed` | `Connection.InSpeed` | `40960` |
| `Connection` | `OutSpeed` | `Connection.OutSpeed` | `40960` |
| `Connection` | `InSpeed` | `Connection.InSpeed` | `0xffffffffu` |
| `Connection` | `OutSpeed` | `Connection.OutSpeed` | `0xffffffffu` |
| `Connection` | `RandomPort` | `Connection.RandomPort` | `false` |
| `Connection` | `RequireForTransfers` | `Connection.RequireForTransfers` | `true` |
| `Connection` | `Reuse` | `Connection.Reuse` | `false` |
| `Connection` | `SendBuffer` | `Connection.SendBuffer` | `8*Kilo, 1, 0, 64*Kilo, L" B"` |
| `Connection` | `SlowConnect` | `Connection.SlowConnect` | `false` |
| `Connection` | `TimeoutConnect` | `Connection.TimeoutConnect` | `16*1000, 1000, 1, 2*60, L" s"` |
| `Connection` | `TimeoutHandshake` | `Connection.TimeoutHandshake` | `45*1000, 1000, 1, 5*60, L" s"` |
| `Connection` | `TimeoutTraffic` | `Connection.TimeoutTraffic` | `140*1000, 1000, 10, 60*60, L" s"` |
| `Connection` | `UPnPRefreshTime` | `Connection.UPnPRefreshTime` | `30*60*1000, 60*1000, 5, 24*60, L" m"` |
| `Connection` | `UPnPTimeout` | `Connection.UPnPTimeout` | `5*1000, 1, 0, 60*1000, L" ms"` |
| `Connection` | `ZLibCompressionLevel` | `Connection.ZLibCompressionLevel` | `9, 1, 0, 9, L" level"` |
| `Connection` | `EnableMulticast` | `Connection.EnableMulticast` | `true` |
| `Connection` | `MulticastLoop` | `Connection.MulticastLoop` | `false` |
| `Connection` | `MulticastTTL` | `Connection.MulticastTTL` | `1, 1, 0, 255` |
| `Connection` | `EnableBroadcast` | `Connection.EnableBroadcast` | `true` |
| `Connection` | `EnableBroadcast` | `Connection.EnableBroadcast` | `false` |
| `Bandwidth` | `Downloads` | `Bandwidth.Downloads` | `0` |
| `Bandwidth` | `HubIn` | `Bandwidth.HubIn` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `HubOut` | `Bandwidth.HubOut` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `LeafIn` | `Bandwidth.LeafIn` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `LeafOut` | `Bandwidth.LeafOut` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `PeerIn` | `Bandwidth.PeerIn` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `PeerOut` | `Bandwidth.PeerOut` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `Request` | `Bandwidth.Request` | `32*128, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `UdpOut` | `Bandwidth.UdpOut` | `0, 128, 0, 8192, L" Kb/s"` |
| `Bandwidth` | `Uploads` | `Bandwidth.Uploads` | `0` |
| `Community` | `ServeFiles` | `Community.ServeFiles` | `true` |
| `Community` | `ServeProfile` | `Community.ServeProfile` | `true` |
| `Discovery` | `BootstrapCount` | `Discovery.BootstrapCount` | `10, 1, 0, 20` |
| `Discovery` | `CacheCount` | `Discovery.CacheCount` | `50, 1, 1, 256` |
| `Discovery` | `DefaultUpdate` | `Discovery.DefaultUpdate` | `60*60, 60, 1, 60*24, L" m"` |
| `Discovery` | `FailureLimit` | `Discovery.FailureLimit` | `2, 1, 1, 512` |
| `Discovery` | `Lowpoint` | `Discovery.Lowpoint` | `10, 1, 1, 512` |
| `Discovery` | `AccessPeriod` | `Discovery.AccessPeriod` | `30*60, 60, 1, 60*24, L" m"` |
| `Gnutella` | `ConnectFactor` | `Gnutella.ConnectFactor` | `4, 1, 1, 20, L"x"` |
| `Gnutella` | `ConnectThrottle` | `Gnutella.ConnectThrottle` | `30, 1, 0, 60*60, L" s"` |
| `Gnutella` | `DeflateHub2Hub` | `Gnutella.DeflateHub2Hub` | `true` |
| `Gnutella` | `DeflateHub2Leaf` | `Gnutella.DeflateHub2Leaf` | `true` |
| `Gnutella` | `DeflateLeaf2Hub` | `Gnutella.DeflateLeaf2Hub` | `false` |
| `Gnutella` | `HitsPerPacket` | `Gnutella.HitsPerPacket` | `8, 1, 1, 8, L" files"` |
| `Gnutella` | `HostCacheSize` | `Gnutella.HostCacheSize` | `1024, 1, 32, 16384, L" hosts"` |
| `Gnutella` | `MaxHits` | `Gnutella.MaxHits` | `64, 1, 0, 4096, L" files"` |
| `Gnutella` | `MaximumPacket` | `Gnutella.MaximumPacket` | `64 * Kilo, Kilo, 32, 256, L" KB"` |
| `Gnutella` | `MaxResults` | `Gnutella.MaxResults` | `150, 1, 1, 300, L" hits"` |
| `Gnutella` | `RouteCache` | `Gnutella.RouteCache` | `600, 60, 1, 120, L" m"` |
| `Gnutella` | `SpecifyProtocol` | `Gnutella.SpecifyProtocol` | `true` |
| `Gnutella1` | `ClientMode` | `Gnutella1.ClientMode` | `MODE_LEAF, 1, MODE_AUTO, MODE_HUB` |
| `Gnutella1` | `DefaultTTL` | `Gnutella1.DefaultTTL` | `3, 1, 1, 3` |
| `Gnutella1` | `EnableAlways` | `Gnutella1.EnableAlways` | `true` |
| `Gnutella1` | `EnableGGEP` | `Gnutella1.EnableGGEP` | `true` |
| `Gnutella1` | `EnableOOB` | `Gnutella1.EnableOOB` | `false` |
| `Gnutella1` | `HostCount` | `Gnutella1.HostCount` | `15, 1, 1, 50` |
| `Gnutella1` | `HostExpire` | `Gnutella1.HostExpire` | `2*24*60*60, 24*60*60, 1, 100, L" d"` |
| `Gnutella1` | `MaxHostsInPongs` | `Gnutella1.MaxHostsInPongs` | `10, 1, 5, 30` |
| `Gnutella1` | `MaximumQuery` | `Gnutella1.MaximumQuery` | `256, 1, 32, 262144` |
| `Gnutella1` | `MaximumTTL` | `Gnutella1.MaximumTTL` | `10, 1, 1, 10` |
| `Gnutella1` | `MCastPingRate` | `Gnutella1.MCastPingRate` | `60*1000, 1000, 60, 60*60, L" s"` |
| `Gnutella1` | `NumHubs` | `Gnutella1.NumHubs` | `3, 1, 1, 5` |
| `Gnutella1` | `NumLeafs` | `Gnutella1.NumLeafs` | `50, 1, 5, 1024` |
| `Gnutella1` | `NumPeers` | `Gnutella1.NumPeers` | `32, 1, 15, 64` |
| `Gnutella1` | `PacketBufferSize` | `Gnutella1.PacketBufferSize` | `64, 1, 1, 1024, L" packets"` |
| `Gnutella1` | `PacketBufferTime` | `Gnutella1.PacketBufferTime` | `60000, 1000, 10, 180, L" s"` |
| `Gnutella1` | `PingFlood` | `Gnutella1.PingFlood` | `3000, 1000, 0, 30, L" s"` |
| `Gnutella1` | `PingRate` | `Gnutella1.PingRate` | `30000, 1000, 15, 180, L" s"` |
| `Gnutella1` | `PongCache` | `Gnutella1.PongCache` | `10000, 1000, 1, 180, L" s"` |
| `Gnutella1` | `PongCount` | `Gnutella1.PongCount` | `10, 1, 1, 64` |
| `Gnutella1` | `QueryGlobalThrottle` | `Gnutella1.QueryGlobalThrottle` | `60*1000, 1000, 60, 60*60, L" s"` |
| `Gnutella1` | `QueryHitUTF8` | `Gnutella1.QueryHitUTF8` | `true` |
| `Gnutella1` | `QuerySearchUTF8` | `Gnutella1.QuerySearchUTF8` | `true` |
| `Gnutella1` | `QueryThrottle` | `Gnutella1.QueryThrottle` | `120, 1, 30, 60*60, L" s"` |
| `Gnutella1` | `SearchTTL` | `Gnutella1.SearchTTL` | `3, 1, 1, 3` |
| `Gnutella1` | `TranslateTTL` | `Gnutella1.TranslateTTL` | `2, 1, 1, 2` |
| `Gnutella1` | `VendorMsg` | `Gnutella1.VendorMsg` | `true` |
| `Gnutella2` | `ClientMode` | `Gnutella2.ClientMode` | `MODE_AUTO` |
| `Gnutella2` | `EnableAlways` | `Gnutella2.EnableAlways` | `true` |
| `Gnutella2` | `HAWPeriod` | `Gnutella2.HAWPeriod` | `5*60*1000, 1000, 1, 60*60, L" s"` |
| `Gnutella2` | `HostCurrent` | `Gnutella2.HostCurrent` | `10*60, 60, 1, 24*60, L" m"` |
| `Gnutella2` | `HostCount` | `Gnutella2.HostCount` | `15, 1, 1, 50` |
| `Gnutella2` | `HostExpire` | `Gnutella2.HostExpire` | `2*24*60*60, 24*60*60, 1, 100, L" d"` |
| `Gnutella2` | `HubHorizonSize` | `Gnutella2.HubHorizonSize` | `128, 1, 32, 512` |
| `Gnutella2` | `HubVerified` | `Gnutella2.HubVerified` | `false` |
| `Gnutella2` | `KHLHubCount` | `Gnutella2.KHLHubCount` | `50, 1, 1, 256` |
| `Gnutella2` | `KHLPeriod` | `Gnutella2.KHLPeriod` | `60*1000, 1000, 1, 60*60, L" s"` |
| `Gnutella2` | `LNIPeriod` | `Gnutella2.LNIPeriod` | `60*1000, 1000, 1, 60*60, L" s"` |
| `Gnutella2` | `NumHubs` | `Gnutella2.NumHubs` | `1, 1, 1, 3` |
| `Gnutella2` | `NumLeafs` | `Gnutella2.NumLeafs` | `1024, 1, 50, 1024` |
| `Gnutella2` | `NumPeers` | `Gnutella2.NumPeers` | `1, 1, 0, 64` |
| `Gnutella2` | `NumHubs` | `Gnutella2.NumHubs` | `2, 1, 1, 3` |
| `Gnutella2` | `NumLeafs` | `Gnutella2.NumLeafs` | `300, 1, 50, 0x7FFFFFFF` |
| `Gnutella2` | `NumPeers` | `Gnutella2.NumPeers` | `6, 1, 4, 64` |
| `Gnutella2` | `PingRate` | `Gnutella2.PingRate` | `15000, 1000, 5, 180, L" s"` |
| `Gnutella2` | `PingRelayLimit` | `Gnutella2.PingRelayLimit` | `10, 1, 10, 30` |
| `Gnutella2` | `QueryGlobalThrottle` | `Gnutella2.QueryGlobalThrottle` | `125, 1, 1, 60*1000, L" ms"` |
| `Gnutella2` | `QueryHostDeadline` | `Gnutella2.QueryHostDeadline` | `10*60, 1, 1, 120*60, L" s"` |
| `Gnutella2` | `QueryThrottle` | `Gnutella2.QueryThrottle` | `120, 1, 30, 60*60, L" s"` |
| `Gnutella2` | `RequeryDelay` | `Gnutella2.RequeryDelay` | `4*60*60, 60*60, 1, 24, L" h"` |
| `Gnutella2` | `UdpBuffers` | `Gnutella2.UdpBuffers` | `512, 1, 16, 2048` |
| `Gnutella2` | `UdpInExpire` | `Gnutella2.UdpInExpire` | `30000, 1000, 1, 300, L" s"` |
| `Gnutella2` | `UdpInFrames` | `Gnutella2.UdpInFrames` | `256, 1, 16, 2048` |
| `Gnutella2` | `UdpMTU` | `Gnutella2.UdpMTU` | `500, 1, 16, 10*Kilo, L" B"` |
| `Gnutella2` | `UdpOutExpire` | `Gnutella2.UdpOutExpire` | `26000, 1000, 1, 300, L" s"` |
| `Gnutella2` | `UdpOutFrames` | `Gnutella2.UdpOutFrames` | `256, 1, 16, 2048` |
| `Gnutella2` | `UdpOutResend` | `Gnutella2.UdpOutResend` | `6000, 1000, 1, 300, L" s"` |
| `eDonkey` | `CloseNeighboursOnConnect` | `eDonkey.CloseNeighboursOnConnect` | `true` |
| `eDonkey` | `DefaultServerFlags` | `eDonkey.DefaultServerFlags` | `0xFFFFFFFF` |
| `eDonkey` | `DequeueTime` | `eDonkey.DequeueTime` | `3600, 60, 2, 512, L" m"` |
| `eDonkey` | `EnableAlways` | `eDonkey.EnableAlways` | `true` |
| `eDonkey` | `Endgame` | `eDonkey.Endgame` | `true` |
| `eDonkey` | `ExtendedRequest` | `eDonkey.ExtendedRequest` | `2, 1, 0, 2` |
| `eDonkey` | `FastConnect` | `eDonkey.FastConnect` | `false` |
| `eDonkey` | `ForceHighID` | `eDonkey.ForceHighID` | `true` |
| `eDonkey` | `FrameSize` | `eDonkey.FrameSize` | `10*Kilo, Kilo, 1, Kilo, L" KB"` |
| `eDonkey` | `LargeFileSupport` | `eDonkey.LargeFileSupport` | `true` |
| `eDonkey` | `LearnNewServers` | `eDonkey.LearnNewServers` | `false` |
| `eDonkey` | `LearnNewServersClient` | `eDonkey.LearnNewServersClient` | `false` |
| `eDonkey` | `MagnetSearch` | `eDonkey.MagnetSearch` | `true` |
| `eDonkey` | `MaxLinks` | `eDonkey.MaxLinks` | `200, 1, 1, 2048` |
| `eDonkey` | `MaxShareCount` | `eDonkey.MaxShareCount` | `1000, 1, 25, 20000` |
| `eDonkey` | `MinServerFileSize` | `eDonkey.MinServerFileSize` | `0, 1, 0, 50, L" MB"` |
| `eDonkey` | `NumServers` | `eDonkey.NumServers` | `1, 1, 0, 1` |
| `eDonkey` | `PacketThrottle` | `eDonkey.PacketThrottle` | `500, 1, 1, 5000, L" ms"` |
| `eDonkey` | `QueryFileThrottle` | `eDonkey.QueryFileThrottle` | `60*60*1000, 60*1000, 30, 120, L" m"` |
| `eDonkey` | `QueryGlobalThrottle` | `eDonkey.QueryGlobalThrottle` | `1000, 1, 1000, 20000, L" ms"` |
| `eDonkey` | `QueryThrottle` | `eDonkey.QueryThrottle` | `120, 1, 60, 60*60, L" s"` |
| `eDonkey` | `QueueRankThrottle` | `eDonkey.QueueRankThrottle` | `2*60*1000, 1000, 60, 600, L" s"` |
| `eDonkey` | `ReAskTime` | `eDonkey.ReAskTime` | `29*60, 60, 20, 360, L" m"` |
| `eDonkey` | `RequestPipe` | `eDonkey.RequestPipe` | `3, 1, 1, 10` |
| `eDonkey` | `RequestSize` | `eDonkey.RequestSize` | `90*Kilo, Kilo, 10, Kilo, L" KB"` |
| `eDonkey` | `SendPortServer` | `eDonkey.SendPortServer` | `false` |
| `eDonkey` | `ServerWalk` | `eDonkey.ServerWalk` | `true` |
| `eDonkey` | `SourceThrottle` | `eDonkey.SourceThrottle` | `1000, 1, 1, 5000, L" ms"` |
| `eDonkey` | `StatsServerThrottle` | `eDonkey.StatsServerThrottle` | `4*60*60, 60, 1, 7*24*60, L" m"` |
| `eDonkey` | `AutoDiscovery` | `eDonkey.AutoDiscovery` | `true` |
| `DC` | `DequeueTime` | `DC.DequeueTime` | `5*60*1000, 1000, 2*60, 60*60, L" s"` |
| `DC` | `EnableAlways` | `DC.EnableAlways` | `true` |
| `DC` | `NumServers` | `DC.NumServers` | `1, 1, 0, 5` |
| `DC` | `QueryThrottle` | `DC.QueryThrottle` | `2*60, 1, 30, 60*60, L" s"` |
| `DC` | `ReAskTime` | `DC.ReAskTime` | `60*1000, 1000, 30, 60*60, L" s"` |
| `DC` | `AutoDiscovery` | `DC.AutoDiscovery` | `true` |
| `BitTorrent` | `AutoSeed` | `BitTorrent.AutoSeed` | `true` |
| `BitTorrent` | `BandwidthPercentage` | `BitTorrent.BandwidthPercentage` | `80, 1, 50, 95, L" %"` |
| `BitTorrent` | `ConnectThrottle` | `BitTorrent.ConnectThrottle` | `6*60, 1, 0, 60*60, L" s"` |
| `BitTorrent` | `DefaultTracker` | `BitTorrent.DefaultTracker` | `L"udp://tracker.openbittorrent.com:80"` |
| `BitTorrent` | `DefaultTrackerPeriod` | `BitTorrent.DefaultTrackerPeriod` | `5*60000, 60000, 5, 120, L" m"` |
| `BitTorrent` | `DownloadConnections` | `BitTorrent.DownloadConnections` | `40, 1, 1, 800` |
| `BitTorrent` | `DownloadTorrents` | `BitTorrent.DownloadTorrents` | `3, 1, 1, 10` |
| `BitTorrent` | `EnableAlways` | `BitTorrent.EnableAlways` | `true` |
| `BitTorrent` | `EnableDHT` | `BitTorrent.EnableDHT` | `true` |
| `BitTorrent` | `EnablePromote` | `BitTorrent.EnablePromote` | `true` |
| `BitTorrent` | `Endgame` | `BitTorrent.Endgame` | `true` |
| `BitTorrent` | `HostExpire` | `BitTorrent.HostExpire` | `2*24*60*60, 24*60*60, 1, 100, L" d"` |
| `BitTorrent` | `LinkPing` | `BitTorrent.LinkPing` | `120*1000, 1000, 10, 60*10, L" s"` |
| `BitTorrent` | `LinkTimeout` | `BitTorrent.LinkTimeout` | `180*1000, 1000, 10, 60*10, L" s"` |
| `BitTorrent` | `PeerID` | `BitTorrent.PeerID` | `L""` |
| `BitTorrent` | `PreferenceBTSources` | `BitTorrent.PreferenceBTSources` | `true` |
| `BitTorrent` | `QueryHostDeadline` | `BitTorrent.QueryHostDeadline` | `30, 1, 1, 60*60, L" s"` |
| `BitTorrent` | `RandomPeriod` | `BitTorrent.RandomPeriod` | `30*1000, 1000, 1, 60*5, L" s"` |
| `BitTorrent` | `RequestLimit` | `BitTorrent.RequestLimit` | `128*Kilo, Kilo, 1, 1024, L" KB"` |
| `BitTorrent` | `RequestPipe` | `BitTorrent.RequestPipe` | `4, 1, 1, 10` |
| `BitTorrent` | `RequestSize` | `BitTorrent.RequestSize` | `16*Kilo, Kilo, 8, 128, L" KB"` |
| `BitTorrent` | `SourceExchangePeriod` | `BitTorrent.SourceExchangePeriod` | `10, 1, 1, 60*5, L" m"` |
| `BitTorrent` | `TorrentCodePage` | `BitTorrent.TorrentCodePage` | `0, 1, 0, 9999999` |
| `BitTorrent` | `TrackerKey` | `BitTorrent.TrackerKey` | `true` |
| `BitTorrent` | `UploadCount` | `BitTorrent.UploadCount` | `4, 1, 2, 16` |
| `BitTorrent` | `UtPexPeriod` | `BitTorrent.UtPexPeriod` | `60*1000, 1000, 10, 60*10, L" s"` |
| `Downloads` | `AllowBackwards` | `Downloads.AllowBackwards` | `true` |
| `Downloads` | `AllowFirstAttempt` | `Downloads.AllowUnlimitedFirstAttempt` | `false` |
| `Downloads` | `AutoExpand` | `Downloads.AutoExpand` | `false` |
| `Downloads` | `ChunkSize` | `Downloads.ChunkSize` | `512*Kilo, Kilo, 0, 10*Kilo, L" KB"` |
| `Downloads` | `ChunkStrap` | `Downloads.ChunkStrap` | `128*Kilo, Kilo, 0, 10*Kilo, L" KB"` |
| `Downloads` | `ClearSourcesAfter` | `Downloads.ClearSourcesAfter` | `true` |
| `Downloads` | `ConnectThrottle` | `Downloads.ConnectThrottle` | `250, 1, 0, 5000, L" ms"` |
| `Downloads` | `FilterMask` | `Downloads.FilterMask` | `0xFFFFFFFF` |
| `Downloads` | `CountOnlyWithSources` | `Downloads.CountOnlyWithSources` | `false` |
| `Downloads` | `MaxAllowedFailures` | `Downloads.MaxAllowedFailures` | `10, 1, 3, 40` |
| `Downloads` | `MaxConnectingSources` | `Downloads.MaxConnectingSources` | `28, 1, 5, 50` |
| `Downloads` | `MaxFileSearches` | `Downloads.MaxFileSearches` | `2, 1, 0, 5` |
| `Downloads` | `MaxFileTransfers` | `Downloads.MaxFileTransfers` | `10, 1, 1, 250` |
| `Downloads` | `MaxFiles` | `Downloads.MaxFiles` | `20, 1, 1, 100` |
| `Downloads` | `MaxReviews` | `Downloads.MaxReviews` | `64, 1, 0, 256` |
| `Downloads` | `MaxTransfers` | `Downloads.MaxTransfers` | `100, 1, 1, 250` |
| `Downloads` | `Metadata` | `Downloads.Metadata` | `true` |
| `Downloads` | `MediaBuffer` | `Downloads.MediaBuffer` | `20*1000, 1000, 0, 180, L" s"` |
| `Downloads` | `MinSources` | `Downloads.MinSources` | `3, 1, 0, 6` |
| `Downloads` | `NeverDrop` | `Downloads.NeverDrop` | `false` |
| `Downloads` | `PushTimeout` | `Downloads.PushTimeout` | `45*1000, 1000, 5, 180, L" s"` |
| `Downloads` | `QueueLimit` | `Downloads.QueueLimit` | `0, 1, 0, 20000` |
| `Downloads` | `RenameIfExists` | `Downloads.RenameIfExists` | `false` |
| `Downloads` | `RequestHTTP11` | `Downloads.RequestHTTP11` | `true` |
| `Downloads` | `RequestHash` | `Downloads.RequestHash` | `true` |
| `Downloads` | `RequestURLENC` | `Downloads.RequestURLENC` | `true` |
| `Downloads` | `RetryDelay` | `Downloads.RetryDelay` | `10*60*1000, 1000, 120, 60*60, L" s"` |
| `Downloads` | `SaveInterval` | `Downloads.SaveInterval` | `60*1000, 1000, 1, 120, L" s"` |
| `Downloads` | `SearchPeriod` | `Downloads.SearchPeriod` | `120*1000, 1000, 10, 4*60, L" s"` |
| `Downloads` | `ShowSources` | `Downloads.ShowSources` | `false` |
| `Downloads` | `SortSources` | `Downloads.SortSources` | `true` |
| `Downloads` | `SourcesWanted` | `Downloads.SourcesWanted` | `500, 1, 50, 5000` |
| `Downloads` | `SparseThreshold` | `Downloads.SparseThreshold` | `8*Kilo, Kilo, 0, 256, L" MB"` |
| `Downloads` | `StaggardStart` | `Downloads.StaggardStart` | `false` |
| `Downloads` | `StarveGiveUp` | `Downloads.StarveGiveUp` | `3, 1, 3, 120, L" h"` |
| `Downloads` | `StarveTimeout` | `Downloads.StarveTimeout` | `45*60*1000, 60*1000, 45, 24*60, L" m"` |
| `Downloads` | `VerifyED2K` | `Downloads.VerifyED2K` | `true` |
| `Downloads` | `VerifyFiles` | `Downloads.VerifyFiles` | `true` |
| `Downloads` | `VerifyTiger` | `Downloads.VerifyTiger` | `true` |
| `Downloads` | `VerifyTorrent` | `Downloads.VerifyTorrent` | `true` |
| `Uploads` | `AllowBackwards` | `Uploads.AllowBackwards` | `true` |
| `Uploads` | `BlockAgents` | `Uploads.BlockAgents` | `L"|Mozilla|Foxy|Fake Shareaza|"` |
| `Uploads` | `ClampdownFactor` | `Uploads.ClampdownFactor` | `20, 1, 0, 100, L"%"` |
| `Uploads` | `ClampdownFloor` | `Uploads.ClampdownFloor` | `8*128, 128, 0, 4096, L" Kb/s"` |
| `Uploads` | `FreeBandwidthFactor` | `Uploads.FreeBandwidthFactor` | `15, 1, 0, 100, L"%"` |
| `Uploads` | `FreeBandwidthValue` | `Uploads.FreeBandwidthValue` | `20*128, 128, 0, 4096, L" Kb/s"` |
| `Uploads` | `HubUnshare` | `Uploads.HubUnshare` | `true` |
| `Uploads` | `MaxPerHost` | `Uploads.MaxPerHost` | `2, 1, 1, 64` |
| `Uploads` | `QueuePollMax` | `Uploads.QueuePollMax` | `120*1000, 1000, 30, 180, L" s"` |
| `Uploads` | `QueuePollMin` | `Uploads.QueuePollMin` | `45*1000, 1000, 0, 60, L" s"` |
| `Uploads` | `RewardQueuePercentage` | `Uploads.RewardQueuePercentage` | `10, 1, 0, 99, L"%"` |
| `Uploads` | `RotateChunkLimit` | `Uploads.RotateChunkLimit` | `Mega, Kilo, 0, 10*Kilo, L" KB"` |
| `Uploads` | `ShareHashset` | `Uploads.ShareHashset` | `true` |
| `Uploads` | `ShareMetadata` | `Uploads.ShareMetadata` | `true` |
| `Uploads` | `SharePartials` | `Uploads.SharePartials` | `true` |
| `Uploads` | `ShareTiger` | `Uploads.ShareTiger` | `true` |
| `Uploads` | `ThrottleMode` | `Uploads.ThrottleMode` | `true` |
| `Experimental` | `EnableDIPPSupport` | `Experimental.EnableDIPPSupport` | `false` |
