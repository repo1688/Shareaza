# 线程与消息泵审计报告（MFC 移除 · 阶段 3 前置）

- 审计对象：Shareaza 无界面核心的线程生命周期与 Windows 消息泵
- 基线提交：`64669d082`（工作区干净）
- 配置：CMake + clang-cl / NMake，Unicode，静态 MFC（`uafxcw`），vcpkg `x64-windows-static`
- 结论级别：**消息泵不构成 MFC 移除的障碍**；阶段 3 风险等级由 *高* 下调为 *中*（第二轮补充发现 3 处硬约束：F12 唤醒事件、F13 线程注册表、F17 退出期 pump，均已定位且局部可控，故维持「中」）

---

## 0. 摘要

| 项目 | 结果 |
| --- | --- |
| 线程实现类 | 12 个，全部派生自 `CThreadImpl` |
| 线程创建点 | 14 处（`CDownloadTask` 独占 3 处） |
| 进入 `CWinThread::Run()` 的线程 | **0 个** |
| 需要真实消息泵的线程 | **1 个**（主线程） |
| 依赖线程消息的跨线程通信 | **0 处**（`PostThreadMessage` 全项目 0 次调用） |
| 使用 `Doze()` 的工作线程 | 4 个（Handshakes / Library / Network / Transfers） |
| 定时器消息（`SetTimer`/`WM_TIMER`）依赖 | 0 |
| 绑定到线程唤醒事件的 socket | **21 处** `WSAEventSelect` |
| `AfxGetMainWnd()` / `AfxGetApp()` / `AfxGetThread()` 调用点 | 6 / 2 / 1 |
| 全局线程注册表 | `CRazaThread::m_ThreadMap`（`CMap`）+ 7 个静态 API（`Add`/`Remove` 为内部接口） |
| 跨线程日志出口 | `CShareazaApp::Message` → `PrintMessage`（`CQuickLock(m_csMessage)` 保护，不依赖主窗口） |
| 真正的工作量所在 | **同步原语**（`CSingleLock` 197，散落 51 个文件 + `CQuickLock` 封装点 + `CCriticalSection` 25 + `CMutex` 22 + `CEvent` 3 个实例） |

关键判断：现行线程模型里 `CWinThread` 只被当作「线程启动器 + 句柄容器」使用，它自带的 `Run()`、消息映射、空闲处理全部没有生效。把这些职责换成 Win32 原生实现不需要改造任何业务代码的通路，但必须逐个复刻 5 项语义：**线程过程包装、`OleInitialize` 成对、对象自释放、唤醒事件保持 Winsock 可等待句柄语义、线程注册表「条目即生命周期」语义**。

---

## 1. 审计范围与方法

### 1.1 范围

- 线程创建 / 启停 / 回收全链路（`CThreadImpl` → `CRazaThread` → `CWinThread`）
- 消息投递与消息泵（隐藏窗口、`PostMainWndMessage`、`SafeMessageLoop`、`Doze`）
- 线程内对 MFC 线程态（`AfxGetApp` / `AfxGetMainWnd` / `TRACE` / `ASSERT` / `CString`）的依赖
- 同步原语的使用面与抽象点

### 1.2 不在范围

- GUI 重建（本项目已无界面）
- 归档格式（`CArchive`）改造 —— 属阶段 4
- 网络协议行为变更

### 1.3 方法

1. **全量静态计数**：对 `shareaza/*.cpp|*.h` 做模式扫描，得到各 MFC 元素的真实用量（见第 4 节）。
2. **逐点阅读**：对 12 个线程类的创建点、`OnRun` 循环、`Doze`/`SafeMessageLoop` 实现逐行确认语义。
3. **运行时取证**：Debug / Release 双配置实际启动退出，确认消息路径在运行期是否被触发。

---

## 2. 线程模型现状

### 2.1 三层结构

```
业务类 (CNetwork, CLibrary, CTransfers, ...)   ← 12 个
    └── CThreadImpl                (ThreadImpl.h)   模板方法：ThreadStart 静态跳板 + CEvent 取消/唤醒
          └── CRazaThread          (ShareazaThread.h) CWinThread 派生，持有 AFX_THREADPROC 外部过程
                └── CWinThread     (MFC)             仅用于 CreateThread 包装 + 句柄/ID 托管
```

`CThreadImpl::BeginThread` 把静态跳板 `ThreadStart` 作为 `AFX_THREADPROC` 传入：

```cpp
// ThreadImpl.h:43-50
inline bool BeginThread(LPCSTR szName = NULL, int nPriority = THREAD_PRIORITY_NORMAL) throw()
{
    m_pCancel.ResetEvent();
    return ( CRazaThread::BeginThread( szName, ThreadStart, this, nPriority, 0, 0, NULL, &m_nThreadID ) != NULL );
}
```

`CRazaThread` 把该函数指针存入 `m_pfnThreadProcExt`（`ShareazaThread.cpp:42`），并在 `Run()` 里优先调用它：

```cpp
// ShareazaThread.cpp:87-99
int CRazaThread::Run()
{
    BOOL bCOM = SUCCEEDED( OleInitialize( NULL ) );
    int ret;
    if ( m_pfnThreadProcExt )
        ret = ( *m_pfnThreadProcExt )( m_pThreadParams );   // ← 12 个线程全部走这条
    else
        ret = CWinThread::Run();                            // ← 从未被执行
    if ( bCOM ) { __try { OleUninitialize(); } __except( EXCEPTION_EXECUTE_HANDLER ) {} }
    ...
}
```

### 2.2 线程清单（12 类 / 14 创建点）

| # | 类 | 线程名 | 创建点 | 调 `Doze()` | 消息泵实际作用 |
| --- | --- | --- | --- | --- | --- |
| 1 | `CNetwork` | `"Network"` | `Network.cpp:365` | 是（100 ms） | 空泵 + 退出探测 |
| 2 | `CTransfers` | `"Transfers"` | `Transfers.cpp:75` | 是（`MinTransfersRest`） | 空泵 + 退出探测 |
| 3 | `CHandshakes` | `"Handshakes"` | `Handshakes.cpp:111` | 是（1000 ms） | 空泵 + 退出探测 |
| 4 | `CLibrary` | `"Library"` | `Library.cpp:311` | 是（1000 ms） | 空泵 + 退出探测 |
| 5 | `CDiscoveryServices` | `"Discovery"` | `DiscoveryServices.cpp:1297` | 否 | 无泵 |
| 6 | `CLibraryBuilder` | `"LibraryBuilder"` | `LibraryBuilder.cpp:89` | 否 | 无泵 |
| 7 | `CBTTrackerRequest` | `"BT Tracker Request"` | `BTTrackerRequest.cpp:350` | 否 | 无泵 |
| 8 | `CHttpRequest` | `"HTTPRequest"` | `HttpRequest.cpp:181` | 否 | 无泵 |
| 9 | `CEDPartImporter` | `"ED Part Importer"` | `EDPartImporter.cpp:42` | 否 | 无泵 |
| 10 | `CMiniUPnP` | `"MiniUPnP"` | `MiniUPnP.cpp:28` | 否 | 无泵 |
| 11 | `CUPnPNAT` | `"UPnPNAT"` | `UPnPNAT.cpp:20` | 否 | 无泵 |
| 12 | `CDownloadTask` | `"Download Task : Allocate"` | `DownloadTask.cpp:56` | 否 | 无泵 |
|   |  | `"Download Task : Copy"` | `DownloadTask.cpp:65` | 否 | 无泵 |
|   |  | `"Download Task : Merge"` | `DownloadTask.cpp:79` | 否 | 无泵 |
| 主线程 | `CShareazaApp` | — | 进程主线程 | 间接（`CloseThread` 等待期） | **唯一真实消息泵** |

### 2.3 两个等待原语

```cpp
// ThreadImpl.h:86-96
inline void Doze(DWORD dwTimeout) throw()
{
    SwitchToThread();
    do { SafeMessageLoop(); }
    while( MsgWaitForMultipleObjects( 1, &m_pWakeup.m_hObject, FALSE, dwTimeout,
        QS_ALLINPUT | QS_ALLPOSTMESSAGE ) == WAIT_OBJECT_0 + 1 );
}
```

`Doze()` 的设计意图是「睡一会儿，同时顺手把本线程消息处理掉」。但全项目没有任何生产者往这 4 个工作线程投递消息（见 F3），因此 `SafeMessageLoop()` 每次都是在空队列上跑一轮 `PeekMessage`/`DispatchMessage`，等效于一个 `WM_QUIT` 探测器。

主线程侧：

```cpp
// Shareaza.cpp:2973-2996（SafeMessageLoop 摘要）
InterlockedIncrement(&theApp.m_bBusy);
__try {
    MSG msg;
    while (PeekMessage(&msg, NULL, NULL, NULL, PM_REMOVE)) { TranslateMessage(&msg); DispatchMessage(&msg); }
    if (GetWindowThreadProcessId(AfxGetMainWnd()->GetSafeHwnd(), NULL) == GetCurrentThreadId()) {
        LONG lIdle = 0;
        while (AfxGetApp()->OnIdle(lIdle++));
    }
} __except(...) {}
InterlockedDecrement(&theApp.m_bBusy);
```

这是本次审计中**唯一真正深度耦合 MFC** 的函数（见 F5）。

---

## 3. 发现（Findings）

### F1 · 所有线程都绕过了 `CWinThread::Run()`

**证据**：`ShareazaThread.cpp:92-93`。12 个线程类全部经 `CThreadImpl::BeginThread` 传入非空 `AFX_THREADPROC`，因此 `m_pfnThreadProcExt` 恒为真。

**影响**：`CWinThread` 的消息循环、消息映射分发、`OnIdle` 回调、`m_bAutoDelete` 之后的线程态维护，对业务线程**全部未生效**。这意味着替换 `CWinThread` 时不必复刻它的消息循环语义。

**结论**：线程基类替换的范围被大幅收窄。

### F2 · `CWinThread::Run()` 回退分支是死代码

**证据**：`ShareazaThread.cpp:92-96` 的 `else` 分支；全项目不存在以 `pfnThreadProc == NULL` 创建 `CRazaThread` 的路径。

**影响**：替换时可以直接删除该分支，不需要保留「原生过程为空则走 MFC 循环」的兼容逻辑。

### F3 · 4 个 `Doze()` 调用点在泵一个永远为空的消息队列

**证据**：
- `PostThreadMessage` 在 `shareaza/*.cpp|*.h` 中调用次数为 **0**。
- 4 个工作线程均无窗口（未 `Create`、`m_hWnd` 为空），不存在 `PostMessage` 到自身窗口的可能。
- 唯一的跨线程投递目标是主窗口（`PostMainWndMessage`，`Shareaza.cpp:2965`）。

**影响**：工作线程里的 `SafeMessageLoop()` 实际只承担两件事：探测 `WM_QUIT`、给 `DispatchMessage` 一个空转机会。替换为 `WaitForSingleObject` 后行为等价。

**结论**：这 4 处可以安全降级为「等待取消事件 / 唤醒事件」，不损失任何功能。

### F4 · 只有主线程需要真实消息泵，且消息集合是封闭的

主线程隐藏窗口 `CShareazaHiddenWnd`（`Shareaza.cpp:48`，类名 `CLIENT_HWND = "ShareazaMainWnd"`）注册的消息处理器构成完整清单：

| 消息 | 处理器 | 语义 |
| --- | --- | --- |
| `WM_WINSOCK` | `OnWinsockMessage` | `WSAAsyncGetHostByName` 的异步 DNS 完成通知 |
| `WM_SANITY_CHECK` | `OnSanityCheckMessage` | 合并重复请求 + `HostCache.SanityCheck()` |
| `WM_URL` | `OnUrlMessage` | 释放 `CShareazaURL*`（界面已剥离） |
| `WM_TORRENT` | `OnTorrentMessage` | 释放 + 记录日志 |
| `WM_IMPORT` | `OnImportMessage` | `HostCache.Import(path)` |
| `WM_NOWUPLOADING` | `OnNowUploadingMessage` | 累加 `m_nUploadsToday/Total` |
| `WM_COPYDATA` | `OnCopyData` | `COPYDATA_SCHEDULER` / `COPYDATA_OPEN`（单实例转发） |
| `WM_QUERYENDSESSION` | `OnQueryEndSession` | 恒返回 `FALSE`（拒绝关机） |
| `WM_ENDSESSION` | `OnEndSession` | 转发为 `WM_CLOSE` |
| `WM_CLOSE` | `OnClose` | 清 `m_pSafeWnd` + `PostQuitMessage(0)` |

**结论**：消息集合封闭、语义单一，用裸窗口过程替换 `ON_MESSAGE` 映射表是一一对应的工作，无隐藏路径。

### F5 · `SafeMessageLoop()` 是最深的 MFC 耦合点

**证据**：`Shareaza.cpp:2973-2996`，其中两处：
- `AfxGetMainWnd()->GetSafeHwnd()` —— 判定「当前线程是否是主窗口线程」
- `AfxGetApp()->OnIdle(lIdle++)` —— 空闲处理

**补充事实**：`CShareazaApp` 既未重写 `Run()`，也未重写 `OnIdle()`；全项目 `OnIdle` 唯一消费者就是这里。故空闲处理**当前无实质工作**。

**替换方案**：
- 用全局 `HWND g_hMainWnd`（或 `theApp.m_pSafeWnd` 的裸句柄）+ `GetWindowThreadProcessId` 替代 `AfxGetMainWnd()`。
- `OnIdle` 循环整块删除（无重写者，零行为损失）。

**注意**：`theApp.m_bBusy` 只被此函数读写（`Shareaza.cpp:280 / 2975 / 2995`），无其他读者，可一并移除。

### F6 · `m_bAutoDelete` 自释放语义必须复刻

`CRazaThread` 在 `CreateThread` 中未显式设置 `m_bAutoDelete`，取默认值 `TRUE`。AFX 在线程过程返回后 `delete` 该对象。替换为 `_beginthreadex` 时，线程过程末尾必须承担对象销毁责任，否则每建一个线程泄露一个堆对象（项目内 `CDownloadTask` 短命线程高频创建，泄露可观测）。

**替换要求**：在包装过程里 `delete pThread`（并在删除前完成 `OleUninitialize`），或改用「handler 自持 + 完成后置空」的等价模型。

### F7 · 每线程 `OleInitialize` / `OleUninitialize` 必须保留

`ShareazaThread.cpp:89` / `:98`。多个线程（`CHttpRequest`、`CBTTrackerRequest`、`CMiniUPnP`、`CUPnPNAT`、`CEDPartImporter`）在工作过程中使用 COM/OLE 组件。替换必须保留「进入时 `OleInitialize(NULL)`，退出时按 `SUCCEEDED` 成对 `OleUninitialize()`」，且 `__try/__except` 保护层要一起搬。

### F8 · 无线程消息与定时器依赖

全项目无 `SetTimer` / `WM_TIMER` 使用；`Doze` 的等待基于 `MsgWaitForMultipleObjects` 而非消息计时器。**影响**：替换后的线程等待不需要 `MsgWaitForMultipleObjects` 的消息能力，可直接用 `WaitForMultipleObjects(2, {cancel, wakeup})`。

### F9 · 真正的工作量在同步原语，不在消息泵

| 元素 | 用量 | 备注 |
| --- | --- | --- |
| `CSingleLock` | 197 | 绝大多数是 `CSingleLock x(&m_pSection, ...)` + `Lock(timeout)` |
| `CQuickLock` | 封装点 | `StdAfx.h:448-462`，构造即锁、析构即解锁 |
| `CCriticalSection` | 25 | |
| `CMutex` | 22 | |
| `CEvent` | 7 | 线程取消/唤醒机制依赖它 |
| `CSemaphore` | 0 | 无需处理 |

**关键抽象缺陷**：`CQuickLock` 的构造函数签名绑定在 MFC 类型上——

```cpp
// StdAfx.h:448-456
class CQuickLock
{
public:
    explicit CQuickLock( CSyncObject& oMutex ) : m_oMutex( oMutex ) { oMutex.Lock(); }
    ~CQuickLock() { m_oMutex.Unlock(); }
private:
    CSyncObject& m_oMutex;
};
```

**结论**：阶段 3 的第一刀必须是把 `CQuickLock` 从 `CSyncObject&` 解绑（改为自有的锁接口或模板），否则后续任何同步原语替换都会被这 197 个调用点反向锁死。这是阶段 3 的**单点最大风险**。

### F10 · 可随阶段 3.0 一并删除的死代码

| 符号 | 位置 | 判定依据 |
| --- | --- | --- |
| `AfxClassForName(LPCTSTR)` | `Shareaza.cpp:1514` | 全项目无调用者；是**唯一**使用 `AfxGetModuleState()` 的地方，删掉即可消除一处 MFC 全局状态依赖 |
| `CSettings::LoadWindow/SaveWindow(LPCTSTR, CWnd*)` | `Settings.cpp:1201 / 1239` | 无调用者，签名实质依赖 `CWnd*` |
| `CMetaList::OnSetCursor(CWnd*)` | `MetaList.cpp:317` | 无调用者 |

另已确认：`SplashAbort()` / `SplashStep(...)`（`Shareaza.cpp:1193-1197`）已是空实现，20 余处调用不构成任何 MFC 依赖，无需处理。

### F11 · 线程过程依赖 MFC 线程态（阶段 1 必须先完成）

线程内仍在大量使用依赖 AFX 线程本地状态的设施：

| 元素 | 用量 |
| --- | --- |
| `CString` | 1962 |
| `ASSERT(` | 520 |
| `VERIFY(` | 95 |
| `TRACE(` | 47 |

**结论**：`ASSERT`/`TRACE`/`VERIFY` 在 MFC 下依赖 `AFX_MODULE_THREAD_STATE`，一旦线程不再由 MFC 创建，这些宏必须已被替换为自有实现。**因此路线图阶段 1（叶子设施替换）必须先于阶段 3 完成**，否则阶段 3 会在运行期崩溃而非编译期报错。

---

## 3bis. 第二轮补充发现（F12–F19）

第一轮以「谁在泵消息」为主线。第二轮针对第一轮未展开的**线程基础设施内部结构**做了补审计，新增 8 条发现，其中 F12、F13、F17 直接改变了阶段 3 的施工方式。

### F12 · `WSAEventSelect` 把 21 个 socket 绑在线程唤醒事件上（硬约束）

**证据**：`m_pWakeup` 经 `GetWakeupEvent()`（`ThreadImpl.h:97-100`，返回 `HANDLE`）被直接传给 Winsock：

| 文件 | 处数 | 绑定对象 |
| --- | --- | --- |
| `Handshakes.cpp` | 4 | `Handshakes.m_pWakeup` |
| `Handshake.cpp` | 2 | `Handshakes.GetWakeupEvent()` |
| `ShakeNeighbour.cpp` | 3 | `Network.GetWakeupEvent()` |
| `Datagrams.cpp` | 4 | `Network.GetWakeupEvent()` |
| `DCNeighbour.cpp` | 2 | `Network.GetWakeupEvent()` |
| `EDNeighbour.cpp` | 2 | `Network.GetWakeupEvent()` |
| `DCClient.cpp` | 1 | `Network.GetWakeupEvent()` |
| `Transfers.cpp` | 2 | 自身 `GetWakeupEvent()` |
| 合计 | **21** | |

**影响**：`m_pWakeup` 不只是「睡醒开关」，它是 Winsock 的 `WSAEVENT`。`WSAEventSelect` 要求一个**可等待的 Win32 事件句柄**，由系统在 `FD_READ/FD_WRITE/FD_CONNECT/FD_CLOSE` 发生时置信号。

**结论（纠偏第一轮映射表）**：`CEvent` 的替换方案**不能**是 `std::condition_variable`。必须用 `CreateEvent`，且必须保留：
- 隐式 `operator HANDLE`（`LibraryBuilder.h:96` 的 `WaitForSingleObject(m_oSkip, 0)` 依赖它）
- **auto-reset 属性**（`WSAEventSelect` 的事件对象在被 `MsgWaitForMultipleObjects` 消费后需自动复位）
- 事件对象在 socket 生命周期内不得被销毁或重建（否则 `WSAEventSelect` 句柄悬空）

### F13 · `CRazaThread` 维护一张全局线程注册表，`IsThreadAlive()` 语义是「注册表有条目」

**证据**：`ShareazaThread.h:41-43`

```cpp
struct CThreadTag { CRazaThread* pThread; LPCSTR pszName; } CThreadTag;
typedef CMap< DWORD, DWORD, CThreadTag, const CThreadTag& > CThreadMap;
```

配套静态 API（全部以 `CSingleLock(&m_ThreadMapSection)` 保护）：`Add` / `Remove` / `IsThreadAlive` / `SetThreadPriority` / `GetHandle` / `DeleteThread` / `DetachThread`。

**关键语义（易被误判）**：`Remove(nThreadID)` 只在 `CRazaThread::CloseThread` 末尾被调用（`ShareazaThread.cpp:262`）。因此：

- `IsThreadAlive()` 返回的是「**该线程已被启动且尚未被 close**」，**不是**「OS 线程仍在运行」。
- 已自然结束但未 `CloseThread` 的线程，`IsThreadAlive()` 仍返回 `true`。
- `BeginThread` 用这个语义做重复启动防护（`ThreadImpl.h:45`）；`DiscoveryServices` / `EDPartImporter` / `HttpRequest` / `MiniUPnP` / `UPnPNAT` / `CDownloadTask` 用它判断「是否还在跑」（6 处）。

**影响**：替换时若改成查询 OS 线程状态（`GetExitCodeThread`），会改变 `BeginThread` 的去重行为。**必须原样复刻「注册表条目 = 生命周期标志」的语义**，注册表本身也要从 `CMap` 换成非 MFC 容器（属阶段 5）。

另：`CThreadImpl` 析构函数调用 `CRazaThread::DetachThread(m_nThreadID)`（`ThreadImpl.h:21`），把 `m_pnOwnerThreadID` 置 NULL —— 这是「宿主对象先于线程销毁」的防护，替换时同样要保留。

### F14 · `CShareazaApp::Message` 是 12 个线程共用的唯一跨线程出口，且不依赖主窗口

**证据**：`Shareaza.cpp:1202-1320`。两个重载都走 `PrintMessage`：

```cpp
void CShareazaApp::PrintMessage(WORD nType, const CString& strLog)
{
    CAutoPtr<CLogMessage> pMsg(new CLogMessage(nType, strLog));
    CQuickLock pLock(m_csMessage);          // m_csMessage 是 CCriticalSection（Shareaza.h:123）
    if (m_oMessages.GetCount() >= 1000)     // 1000 行环形缓冲（CList）
        delete m_oMessages.RemoveHead();
    m_oMessages.AddTail(pMsg.Detach());

    if (!Settings.General.DebugLog) return;
    CFile pFile;                            // 每条消息 open/seek/write/close 一次
    ...
}
```

**结论**：
- 线程安全由 `CQuickLock(m_csMessage)` 提供，**不经过主窗口、不经过消息泵** → 线程模型替换不影响它。
- 但它的实现依赖 `CFile`(101) / `CString`(1962) / `CTime` / `CList`，属阶段 1 与阶段 4/5 的范围。
- **性能隐患（既有问题，非本次改动引入）**：每条 `MSG_*` 都做一次「加锁 + 可能的 `delete` + 文件 open/write/close」，而后台线程日志量很大。移除 MFC 时若顺手改为常开文件句柄，需单独评估。

### F15 · `CEvent` 实际只有 3 个实例，且复位语义各不相同

| 实例 | 位置 | 构造 | 复位语义 | 特殊约束 |
| --- | --- | --- | --- | --- |
| `m_pCancel` | `ThreadImpl.h:25` | `CEvent(FALSE, TRUE)` | **manual-reset**，初值未置位 | `IsThreadEnabled(0)` 靠 `WaitForSingleObject(...,0)==WAIT_TIMEOUT` 判定，必须保持 manual-reset，否则 `Exit()` 后的信号会被第一次查询消耗掉 |
| `m_pWakeup` | `ThreadImpl.h:27` | `CEvent()`（默认 auto-reset） | **auto-reset** | 同时是 21 处 `WSAEventSelect` 的事件对象（见 F12） |
| `m_oSkip` | `LibraryBuilder.h:81` | `CEvent(FALSE, TRUE)` | manual-reset | `IsSkipped()` 依赖隐式 `operator HANDLE`（`LibraryBuilder.h:96`） |

第一轮报告写「`CEvent` 7」是按词频统计，实际是 **3 个实例、7 处文本出现**（余下 4 处是 `GetWakeupEvent()` 附近的注释）。替换时按 3 个实例逐个对齐语义，不要按词频估工。

### F16 · 主线程 OLE 终结钩子挂在 `AfxGetThread()` 上

**证据**：`Shareaza.cpp:399-400`

```cpp
AfxGetThread()->m_lpfnOleTermOrFreeLib = AfxOleTermOrFreeLibSafe;
CoInitializeSecurity( ... );
```

`AfxOleTermOrFreeLibSafe`（`Shareaza.cpp:178`）是 `AfxOleTermOrFreeLib` 的 `__try/__except` 包装。

**影响**：`m_lpfnOleTermOrFreeLib` 是 `CWinThread` 的成员。3.2 替换线程基类、3.3 替换 `CWinApp::Run` 之后，这个钩子不再有宿主，`OLE` 的释放路径会静默丢失。**3.3 必须显式接管**：在退出序列里自己调用 `AfxOleTermOrFreeLib` 的等价实现（或 `OleUninitialize`），并保留异常保护。

### F17 · `CloseThread` 的等待循环必须继续泵主线程消息（3.3 的陷阱）

**证据**：`ShareazaThread.cpp:217-263`

```cpp
while ( GetExitCodeThread(hThread, &dwExitCode) && dwExitCode == STILL_ACTIVE )
{
    if ( ! IsThreadAlive(nThreadID) ) return;
    ::SetThreadPriority( hThread, THREAD_PRIORITY_NORMAL );
    SafeMessageLoop();                                   // ← 泵调用者线程（通常是主线程）的消息
    DWORD res = MsgWaitForMultipleObjects( 1, &hThread, FALSE, dwTimeout, QS_ALLINPUT | QS_ALLPOSTMESSAGE );
    if ( res == WAIT_OBJECT_0 + 1 ) continue;            // 有消息 → 回到循环顶部
    else if ( res != WAIT_TIMEOUT ) break;               // 已退出或出错
    else { if ( TerminateThread(...) ) { ...警告... DeleteThread(nThreadID); } break; }
}
```

调用者几乎总是主线程（`ExitInstance` 里的 `DiscoveryServices.Stop()` / `Network.Disconnect()` / `Transfers.StopThread()` 等）。

**陷阱**：如果 3.3 把 `SafeMessageLoop()` 简化成纯 `WaitForSingleObject`，那么在主线程等待工作线程退出的这段时间里，主线程的消息队列不再被处理。此时若工作线程的退出依赖主线程回应（典型：`Network` 线程正在等 `WSAAsyncGetHostByName` 的 `WM_WINSOCK` 完成通知，而该通知只能由主线程的 `OnWinsockMessage` 消费），就会出现**退出期死等 → 超时 → `TerminateThread` → 注释里已警告的 "100% unrecoverable TLS leaks/deadlocks"**。

**结论**：3.3 必须保留「主线程在等待期间 pump 自己的消息」这一行为，只把 `AfxGetMainWnd()->OnIdle` 部分删掉。

### F18 · 同步点分布极度分散，施工必须靠机械批处理

`CSingleLock` 197 处分布在 **51 个文件**，单文件最多只有 13 处（`DiscoveryServices.cpp`）：

| 文件 | 处数 |
| --- | --- |
| `DiscoveryServices.cpp` | 13 |
| `Downloads.cpp` | 11 |
| `UploadTransferHTTP.cpp` | 10 |
| `Handshakes.cpp` / `MatchObjects.cpp` / `HashDatabase.cpp` | 9 |
| `TransferFile.cpp` / `BTPacket.cpp` / `DCClients.cpp` | 8 |
| `ShareazaThread.cpp` | 7 |
| 其余 43 个文件 | ≤ 6 |

**结论**：不存在「集中在几个文件、可以逐文件手工改造」的可能。阶段 3.1 必须采用「改一处抽象 + 编译错误驱动的机械替换」，否则漏改会以「锁没加」的形式静默通过编译。

### F19 · UI 残留类仍在构建，且被核心逻辑引用（不计入阶段 3，但需记账）

第一轮把 `CMetaList::OnSetCursor` 列为死代码，容易误读为「`CMetaList` 整个类没人用」。补查后必须修正：**类本身是活的**。

| 类 | 是否在构建 | 核心引用 | UI 残留成员 |
| --- | --- | --- | --- |
| `CLiveList` | 是（`CMakeLists.txt:124`） | `CLiveList::SortProc` 被 `MatchObjects.cpp:1902` 调用；`CSecureRule::ToList(CLiveList*)`；`CSecurity::GetList()` | `Apply(CListCtrl*)`、`Sort(CListCtrl*)`、`CreateDragImage`、`CWnd::FromHandle`（`LiveList.cpp:379`） |
| `CMetaList` | 是（`CMakeLists.txt:129`） | `CMatchFile::AddHitsToMetadata(CMetaList&)`（`MatchObjects.cpp:2084`） | `ComputeWidth/Layout/Paint(CDC*)`、`HitTest/OnClick`、`OnSetCursor(CWnd*)` |

**结论**：只有 `OnSetCursor` 这一个**成员函数**是无调用者的死代码；`CLiveList`/`CMetaList` 的其它 UI 成员是「编译期存在、运行期不可达」的残留，属于独立的 UI 剥离工单，不在阶段 3 范围内，但应在 MFC 移除总账里单列。

---

## 4. 替换映射表

| MFC 元素 | 语义 | 替换方案 | 阶段 |
| --- | --- | --- | --- |
| `CWinThread`（`CRazaThread` 基类） | 线程启动 + 句柄/ID 托管 + 自释放 | `_beginthreadex` + 自持 `HANDLE` + 过程末尾 `delete` | 3.2 |
| `AFX_THREADPROC` 外部过程跳板 | 静态 `ThreadStart` 转成员调用 | 保留同构跳板，改签名即可 | 3.2 |
| `CWinThread::Run()` 回退分支 | 死代码 | 删除 | 3.0 |
| `CWinApp::Run()`（主线程） | `GetMessage` + `AfxInternalPumpMessage` + `OnIdle` | 裸 `GetMessage/TranslateMessage/DispatchMessage` | 3.3 |
| `CWnd`（`CShareazaHiddenWnd`） | 隐藏窗口 + 消息映射 | `RegisterClassEx` + 裸 `WNDPROC` + `switch(uMsg)` | 3.3 |
| `ON_MESSAGE` 映射表（6 条 + 4 条 WM_*） | 消息分发 | 窗口过程内 `switch` 一一对应 | 3.3 |
| `AfxGetMainWnd()` / `AfxGetApp()`（`SafeMessageLoop`） | 主窗口线程判定 + 空闲 | 全局 `HWND` + 删除 `OnIdle` 循环（保留等待期 pump，见 F17） | 3.3 |
| `AfxGetThread()->m_lpfnOleTermOrFreeLib` | 主线程 OLE 终结钩子 | 退出序列显式接管 + 保留 `__try/__except` | 3.3 |
| `CRazaThread::m_ThreadMap` + `CMap` | 全局线程注册表；`IsThreadAlive()` = 条目存在 | 复刻「条目即生命周期标志」语义，容器去 MFC 化 | 3.2 / 5 |
| `CEvent`（`m_pCancel`） | manual-reset 取消事件 | `CreateEvent(NULL, TRUE, FALSE, ...)`；**必须 manual-reset** | 3.1 |
| `CEvent`（`m_pWakeup`） | **auto-reset** 唤醒事件 + Winsock `WSAEVENT` | `CreateEvent(NULL, FALSE, FALSE, ...)`；**禁止**换 `std::condition_variable`（F12） | 3.1 |
| `CEvent`（`m_oSkip`） | manual-reset + 隐式 `HANDLE` 转换 | `CreateEvent` + 显式句柄访问 | 3.1 |
| `CSingleLock` / `CCriticalSection` / `CMutex` | 互斥（51 文件 197 处） | `SRWLOCK` / `std::mutex` + `std::unique_lock`；编译错误驱动机械替换 | 3.1 |
| `CQuickLock(CSyncObject&)` | 作用域锁 | **先解绑签名**，再换实现 | 3.1（首要） |
| `CShareazaApp::Message` → `PrintMessage` | 12 线程共用日志出口（`CQuickLock(m_csMessage)`） | 无需改线程模型；`CFile`/`CList` 随阶段 1/4/5 处理 | 1 / 4 / 5 |
| `AfxClassForName` | 死代码 | 删除 | 3.0 |
| `CLiveList` / `CMetaList` 的 `CDC`/`CWnd` 成员 | 编译期存在、运行期不可达 | 独立 UI 剥离工单（不计入阶段 3） | 独立 |

---

## 5. 结论与阶段 3 执行顺序

### 5.1 结论

1. **消息泵不是障碍**。除主线程外没有任何线程依赖消息，`CWinThread` 的消息循环在现行代码里从未执行。
2. **主线程泵是 10 条封闭消息的一一映射工作**，无隐藏分支。
3. **风险重心在同步原语**（`CSingleLock` 197 处散落 51 个文件 + `CQuickLock` 的 `CSyncObject&` 绑定），且必须先从 `CQuickLock` 解绑；施工只能靠编译错误驱动，无法逐文件手工过。
4. **前置条件**：阶段 1（`TRACE`/`ASSERT`/`VERIFY`/`CString` 等叶子设施）必须先完成，否则阶段 3 会由编译期问题退化为运行期未定义行为。
5. **两个必须原样复刻的隐式语义**（第二轮新增，最容易被忽略）：
   - `m_pWakeup` 是 Winsock 的 `WSAEVENT`（21 处 `WSAEventSelect`），必须 auto-reset 且句柄稳定（F12）；
   - `IsThreadAlive()` 的语义是「注册表有条目」而非「OS 线程存活」，直接决定 `BeginThread` 的去重行为（F13）。
6. **一处必须保留的「多余」行为**：主线程在 `CloseThread` 等待期间仍要 pump 自己的消息，否则退出期异步 DNS 完成通知会饿死，退化为 `TerminateThread`（F17）。

### 5.2 建议执行顺序

**3.0 预处理（低风险，可独立提交）**
- 删除死代码：`AfxClassForName`、`CSettings::LoadWindow/SaveWindow`、`CMetaList::OnSetCursor`、`CWinThread::Run()` 回退分支
- 引入全局主窗口句柄（`HWND`），供 `PostMainWndMessage` / `SafeMessageLoop` 使用
- 确认阶段 1 的 `TRACE`/`ASSERT`/`VERIFY` 替换已落地

**3.1 同步原语（风险最高，单独提交 + 单独回归）**
- 第一刀：`CQuickLock` 解绑 `CSyncObject&`，改为不依赖 MFC 类型的锁句柄
- 其次：`CCriticalSection`(25) → `SRWLOCK`；`CMutex`(22) → `std::mutex`
- 最后：`CSingleLock`(197，51 文件) 的调用点机械替换，以编译错误为驱动
- `CEvent` → `CreateEvent`，**按 3 个实例逐个对语义**（F15）：`m_pCancel` manual-reset、`m_pWakeup` auto-reset + 句柄稳定、`m_oSkip` manual-reset + 保留句柄访问方式

**3.2 线程基类（中风险）**
- `CRazaThread` 改 `_beginthreadex`，保留：`OleInitialize`/`OleUninitialize` 成对 + `__try/__except` 保护 + **对象自释放**
- **同时复刻全局线程注册表**（F13）：`Add/Remove/IsThreadAlive/SetThreadPriority/GetHandle/DeleteThread/DetachThread` 七个 API 与「条目即生命周期标志」语义，容器先从 `CMap` 换为非 MFC 实现或保留 `CMap` 待阶段 5
- `CThreadImpl` 的 `BeginThread/Exit/Doze/IsThreadEnabled/Wait/Wakeup` 语义保持不变（仅底层实现换），析构里的 `DetachThread` 保留
- `CloseThread` 的「等待 + 超时 `TerminateThread` + 告警日志」逻辑原样保留

**3.3 主线程泵（中低风险）**
- `CShareazaApp::Run()` 重写为裸 `GetMessage` 循环
- `CShareazaHiddenWnd` → `RegisterClassEx` + `WNDPROC` `switch`
- `SafeMessageLoop()` 去 `AfxGetMainWnd()` / 去 `OnIdle`，`m_bBusy` 一并移除；**但必须保留等待期 pump 消息的能力**（F17）
- 显式接管主线程 OLE 终结（`AfxGetThread()->m_lpfnOleTermOrFreeLib` 失效，F16）

### 5.3 验收清单

| # | 验收项 | 判据 |
| --- | --- | --- |
| 1 | Debug + Release 双配置构建通过 | 零新增告警 |
| 2 | 12 类线程全部正常启停 | 启动/关闭无 `TerminateThread` 告警日志（`MSG_DEBUG` "timed out"） |
| 3 | 线程注册表语义 | 已自然结束但未 `CloseThread` 的线程，`IsThreadAlive()` 仍为真；重复 `BeginThread` 不产生第二个线程 |
| 4 | `WSAEventSelect` 通路 | 21 处绑定全部仍生效：TCP 连入、UDP 数据报、下载/上传传输均能在唤醒事件上触发 |
| 5 | `WM_NOWUPLOADING` 计数通路 | 上传一次后 `m_nUploadsToday/Total` 递增 |
| 6 | 异步 DNS 通路 | `WSAAsyncGetHostByName` 完成通知仍被 `OnWinsockMessage` 接收；**退出期不出现线程超时强杀** |
| 7 | 单实例 `WM_COPYDATA` | 第二个进程启动时第一条命令被转发执行 |
| 8 | 跨线程日志 | 多线程并发 `Message()` 无丢失、无死锁，`Data\<CLIENT_NAME>.log` 行序合理 |
| 9 | `WM_CLOSE` 优雅退出 | 进程以 0 退出（**依赖第 6 节 Bug A 先修复**） |
| 10 | 上传/下载数据通路无回归 | 一次完整下载 + 一次完整上传成功 |

---

## 6. 与本次审计无因果关系、但阻塞后续基线收集的两个运行时缺陷

审计过程中为建立运行期基线实际启动了两个配置，暴露两个**在 MFC 存在时就已存在**的独立缺陷。二者与「是否移除 MFC」无因果关系，属既有缺陷，但会阻塞阶段 4 归档基线的采集。

### Bug A · Release 版 `WM_CLOSE` 后崩溃，保存序列无法完成

- **现象**：进程收到 `WM_CLOSE` 后崩溃，退出码 `-1073741819`（`0xC0000005`）。
- **证据**：Windows 事件日志 —— 出错模块 `Shareaza.exe` 版本 `2.7.10.6`，异常代码 `0xc0000005`，错误偏移 `0x0000000000001e60`。
- **后果**：`ExitInstance()` 的落盘序列（`Downloads.Save()` / `DownloadGroups.Save()` / `Library.Save()` / `Security.Save()` / `HostCache.Save()` / `UploadQueues.Save()` / `DiscoveryServices.Save()` / `Settings.Save(TRUE)`，见 `Shareaza.cpp:535` 起）无法完成，**无界面版永远不会把状态写入磁盘**。
- **影响范围**：这是无界面化的头号阻塞项；即使 MFC 完全移除，只要此崩溃存在，产品行为仍然不可用。

### Bug B · Debug 版启动即触发断言

- **现象**：弹出 `Microsoft Visual C++ Runtime Library / Debug Assertion Failed!`。
- **断言点**：`SharedFile.cpp:982` — `ASSERT(m_sName.GetLength())`，位于 `CSharedFile::Serialize` 的反序列化分支。
- **后果**：Debug 配置无法进入可用的运行态，Debug 侧的功能回归全部被阻断。

**建议**：优先修 Bug A（影响 Release 与落盘），再修 Bug B（影响 Debug 回归能力），之后重启归档基线采集。两者都不属于阶段 3 的改动范围。

---

## 7. 附录：取证命令

```powershell
# 线程创建点（14 处）
Select-String -Path shareaza\*.cpp -Pattern 'BeginThread\s*\('

# CThreadImpl 派生类（12 个）
Select-String -Path shareaza\*.h -Pattern 'CThreadImpl'

# 线程消息投递（结果 0）
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'PostThreadMessage'

# Doze 调用点（4 处）
Select-String -Path shareaza\*.cpp -Pattern '\bDoze\s*\('

# MFC 元素用量
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'CString' | Measure-Object

# --- 第二轮补充取证 ---

# Winsock 事件绑定（21 处）
Select-String -Path shareaza\*.cpp -Pattern 'WSAEventSelect'

# 唤醒事件句柄出口
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'GetWakeupEvent'

# 全局线程注册表
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'CThreadTag|IsThreadAlive|DetachThread'

# AFX 全局访问点（6 / 2 / 1）
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'AfxGetMainWnd'
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'AfxGetApp'
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'AfxGetThread'

# 同步点分布（51 个文件）
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern 'CSingleLock' |
    Group-Object Filename | Sort-Object Count -Descending

# CEvent 实例（3 个）
Select-String -Path shareaza\*.cpp,shareaza\*.h -Pattern '\bCEvent\b'
```

### 第二轮补充的方法说明

第一轮以「谁在泵消息」为线索做自顶向下追踪，覆盖了线程创建、消息投递、消息处理三大块。第二轮改用「沿数据流反向追踪一个具体内核对象」的方式：选定 `m_pWakeup` 这个事件句柄，反向找出所有把它传给系统 API 的地方，从而发现 `WSAEventSelect`(21) 这条第一轮完全没覆盖的耦合（F12）。

同一手法用于 `m_nThreadID`（→ 发现全局线程注册表 F13）与 `m_csMessage`（→ 发现跨线程日志出口 F14）。

**未被本手法覆盖、仍建议后续单独审计的两条线**：
- `CArchive` / `CFile` 在线程内的并发使用（属阶段 4，与本文档主题正交）
- `CSettings` / `CSchemaCache` 的并发读写：已核实这两个类**没有成员锁对象**（`Settings.h` / `SchemaCache.h` 中无 `CCriticalSection`/`CMutex`/`CSingleLock` 成员），而 12 个工作线程大量读 `Settings.*`。这不属于线程泵范围，但属于同一批 MFC 退场时要一并定级的并发风险，建议单独立项。

