# 自上次 Git 提交以来的改动清单

- **基线提交**：`ee62e0d74d997d431155e59106dbf4c482a70396`（2026-12-20 18:06:49 +0800）
  `持久化全面 XML 化：整数类型统一 cstdint，移除 CArchive/Serialize 体系`
- **统计**：230 个已跟踪文件修改，+11,848 / −13,631 行；5 个文件删除；7 个新源文件 + 若干未跟踪文档
- **总体目标**：Shareaza 去 MFC 现代化收尾（Unicode 字符串、原生异常与文件 I/O、原生图标与压缩、清理死代码）
- **约束遵守**：保持 Unicode、不使用字符串兼容层、`TorrentWizard/` 未改动、**未 commit**

---

## 1. 字符串类型现代化（改动面最广）

全局以标准 C++ / Win32 宽字符类型替换 MFC 字符串体系：

| 原类型 / 宏 | 替换后 |
|---|---|
| `CString` / `CStringW` / `CStringA` | `std::wstring` |
| `LPCTSTR` / `LPCSTR` | `const wchar_t*` |
| `TCHAR` | `wchar_t` |
| `_T("...")` | `L"..."` |
| `typedef CString StringType` | `typedef std::wstring StringType` |

- 删除 `shareaza/StringCompat.h`，移除 `StdAfx.h` 中的 `CString`/`CStringW`/`CStringA` 宏别名与 `_ATL_CSTRING_EXPLICIT_CONSTRUCTORS`。
- `Strings.h` 增加 `#define _PT(x) _P(L"" x)`；`Shareaza.h` 的 `CLIENT_NAME_T`、`WEB_SITE_T` 拼宽字面量。
- `StdAfx.h` 中 `RazaReportAssert` 参数由 `LPCTSTR` 改为 `const wchar_t*`，格式化字符串改 `L"..."`。
- 活跃代码残留审计：`TCHAR` = 0、`StringCompat.h` = 0、`CString`/`_T`/`LPCTSTR` 的 grep 命中全部位于 `//` 注释或 `/* ... */` 死代码块内（如 `SharedFile.cpp:438` 被整段注释掉的 Metadata 逻辑），活跃代码为零。
- 当前代码规模参考：`std::wstring` 1,797 处、`const wchar_t*` 851 处。

---

## 2. 异常系统原生化

- 删除 `shareaza/ExceptionCompat.h`，新建 `shareaza/NativeException.h`。
- `CRazaException` 改为派生 `std::exception`，异常**以值抛出、以 `const&` 捕获**，由编译器管理生命周期；保留 `CRazaFileException::ThrowOsError` 与 `RazaThrow*` 系列（73 处抛出）。
- 全局改写 52 处 `catch ( CRazaException* pException )` → `catch ( const CRazaException& )`，删除对应的 52 处 `pException->Delete()`；13 处空 catch 补注释说明。

## 3. 文件 I/O 原生化

- 删除 `shareaza/ArchiveCompat.h`，新建 `shareaza/NativeFile.h`。
- 基于 `CreateFile`/`ReadFile`/`WriteFile` 提供 `CRazaFile`、`CRazaStdioFile`、`CRazaMemFile`（RAII 子集，不依赖 MFC）。
- `StdAfx.h` 删除 `CFile`/`CMemFile`/`CStdioFile` 宏别名，改为直接包含 `NativeFile.h`；约 98 处文件类引用改名（`CRazaFile` 62 处、`CRazaStdioFile` 3 处、`CRazaMemFile` 4 处）。

## 4. 容器 POSITION 语义修复

`StdAfx.h` 中 `CListCompat<T>` 的 `POSITION` 由「堆上 `iterator*`」改为「链表元素地址 `T*`」：

- `PosFromIt` 返回 `(POSITION)&(*it)`；`ItFromPos`/`CItFromPos` 用地址匹配查找。
- `GetAt`/`SetAt` 直接解引用 `pos`。
- 修复原实现中 `GetNext` 删除堆指针导致 `POSITION` 拷贝悬空的 Use-After-Free，恢复与 MFC 一致的元素地址稳定语义。

## 5. 启动与运行时缺陷修复

| 文件 | 问题 | 修复 |
|---|---|---|
| `Shareaza.cpp` | MFC `ParseParam(NULL, FALSE, TRUE)` 契约丢失，NULL 赋给 `std::wstring` 致启动 `0xC0000005` | `pszParam == NULL` 时直接 `ParseLast(bLast); return;` |
| `Shareaza.cpp` | `LoadString(std::wstring&, UINT)` 内部自递归，Debug 栈溢出 | 改用 `::LoadStringW(NULL, nID, buffer, capacity)` 动态容量 + 截断重试 |
| `StdAfx.h` | `CListCompat` POSITION 悬空指针，Debug 访问违规 | 见第 4 节 |

---

## 6. 图标系统重构（`CShellIcons` / `CRazaImageList` → `CSystemIcons`）

- 删除 `shareaza/ShellIcons.cpp`、`shareaza/ShellIcons.h`；新建 `shareaza/SystemIcons.cpp`、`shareaza/SystemIcons.h`。
- 类名 `CShellIcons` → `CSystemIcons`，全局对象 `ShellIcons` → `SystemIcons`（`CSystemIcons` 21 处、`SystemIcons.` 14 处）。
- `CRazaImageList` 包装类删除，改为原生 `HIMAGELIST m_h16/m_h32/m_h48` + `ImageList_*` API；保留 `SHI_*` 枚举。
- 行为等价：图标列表 COLOR32/24/16 尝试顺序、locked overlay 仅 16px、RTL 镜像与销毁逻辑均保持。
- 后续安全清理：删除无外部调用方的空壳/死方法 `Lookup()`（恒返 FALSE）、`ExtractIcon()`、`GetTypeString()`、`GetName()`、成员 `m_Name`；`GetMIME()` 中无效的 Lookup 兜底改为直接回退 `application/x-binary`。
- 外部引用文件：`DownloadGroup.cpp`、`LibraryFolders.cpp`、`MatchObjects.cpp`、`Schema.cpp`、`Shareaza.cpp`、`UploadTransferHTTP.cpp`、`CMakeLists.txt`。

## 7. `CShareazaApp` 与空壳死代码清理

删除以下无调用、非虚、无副作用依赖的方法（`Shareaza.cpp` 定义 + `Shareaza.h` 声明）：

- `WinHelp`（空壳 "Suppress F1"）
- `InternalURI`（约 90 行界面命令分发，全是 `ID_VIEW_*`/`ID_TAB_*`）
- `SafeMainWnd`（唯一调用者是 `InternalURI`）
- `SetClipboardText`
- `GetDownloadsFolder`、`GetLocalAppDataFolder`
- `CShareazaApp::LoadIcon(UINT)`、`LoadCursor(UINT)`（MFC `CWinApp` 遗留；与仍在使用的全局 `LoadIcon(文件名, 三个HICON*)` 签名不同，无误伤）
- 空壳函数 `LoadCLSIDIcon`（直接 `return NULL`，无调用）

保留有真实调用的方法，如 `AddToRecentFileList`（3 处）、`DisplayFile`、`Open*` 系列。

## 8. Buffer 压缩逻辑拆分（`RazaCompression`）

原先 `CBuffer` 内含 zlib/bzlib 压缩方法；现将其从 `Buffer.h`/`Buffer.cpp` 移出，集中到新建的 `shareaza/BufferCompression.h`、`shareaza/BufferCompression.cpp`，`CBuffer` 只负责内存缓冲本身。

- 命名空间 `RazaCompression` 提供 10 个自由函数，实现逐字移植自原 `CBuffer`，只使用 `CBuffer` 公开 API：
  `Deflate(CBuffer&, BOOL)`、`Inflate(CBuffer&)`、`Ungzip(CBuffer&)`、`BZip(CBuffer&)`、`UnBZip(CBuffer&)`、`Inflate(z_streamp, int32_t)`、`Deflate(z_streamp, int32_t)`、`InflateStreamTo(...)`、`InflateStreamCleanup(...)`、`DeflateStreamCleanup(...)`。
- `StdAfx.h` 包含新头文件，`CMakeLists.txt` 加入新源文件。
- 迁移 12 个文件共 26 处调用；`CEDPacket`/`CGGEPItem` 的同名自有方法未误改：

| 文件 | 处数 | 协议场景 |
|---|---|---|
| `DownloadTransferED2K.cpp` | 7 | ED2K `OP_COMPRESSEDPART` 压缩分块流式解压 |
| `Neighbour.cpp` | 4 | G2/G1 邻居 TCP 流双向压缩 |
| `HostBrowser.cpp` | 3 | 主机浏览协商 deflate、`.bz2` 文件列表 |
| `DatagramPart.cpp` | 2 | G2 UDP 数据报 SGP 包压缩/解压 |
| `HttpRequest.cpp` | 2 | BT Tracker 响应 `Content-Encoding: deflate/gzip` |
| `UploadTransferDC.cpp` | 2 | DC 上传文件列表（`ZL1` deflate / `files.xml.bz2` bzip2） |
| `Datagram.cpp` | 1 | G2 UDP 数据报接收解压 |
| `DCNeighbour.cpp` | 1 | DC 邻居流解压状态清理 |
| `HostCache.cpp` | 1 | hublist `.bz2` 解压 |
| `QueryHashTable.cpp` | 1 | G2 查询路由表解压 |
| `Shareaza.cpp` | 1 | RT_GZIP 内置资源解压 |
| `UploadTransferHTTP.cpp` | 1 | HTTP 上传按 `Accept-Encoding: deflate` 压缩响应 |

---

## 9. 构建系统调整

- `cmake/toolchains/clang.cmake`：`CMAKE_CXX_STANDARD` 14 → 20。
- `shareaza/CMakeLists.txt`：
  - C++14 → C++20；移除 PCH（`clang-cl` 的 PCH 反序列化会丢失 MSVC intrinsic builtin 属性，致 `wmemchr` SSE2 实现产生未解析 `_mm_*` 符号），仅对非 Clang 编译器启用 PCH。
  - 新增 `BufferCompression.cpp`、`SseIntrinsics.cpp`；`ShellIcons.cpp` → `SystemIcons.cpp`。
- 新建 `shareaza/SseIntrinsics.cpp`：补齐 clang-cl Release 下 5 个未解析 SSE2 intrinsic 符号（`_mm_set1_epi16`、`_mm_loadu_si128`、`_mm_loadl_epi64`、`_mm_cmpeq_epi16`、`_mm_movemask_epi8`）。
- `.gitignore`：新增 `cmake-build-clean-minsizerel`。

## 10. 外围小修

- `HashLib/TigerTree.cpp`：移除 `register` 关键字（C++17 起废弃）。
- `HashLib/Utility.hpp`：补 `f( *first )` 缺失的分号。

---

## 11. 文件增删改汇总

**删除（5）**：`ArchiveCompat.h`、`ExceptionCompat.h`、`StringCompat.h`、`ShellIcons.cpp`、`ShellIcons.h`

**新增源文件（7）**：`NativeException.h`、`NativeFile.h`、`SseIntrinsics.cpp`、`SystemIcons.h`、`SystemIcons.cpp`、`BufferCompression.h`、`BufferCompression.cpp`

**未跟踪文档/目录**：`PHASE0-5-HANDOVER.md`（MFC→STL 迁移交接）、`debug-album-folder-uaf-exit.md`（Debug 记录）、`initial.md`（环境说明）、`AppData/`（测试沙盒）、`.workbuddy/`（工作日志与记忆）

**主要改动文件（按 diff 规模）**：`DCClient.cpp`、`Settings.cpp`、`LibraryBuilderInternals.cpp`、`Shareaza.cpp`、`ShareazaURL.cpp`、`DCClients.cpp`、`Remote.cpp`、`DiscoveryServices.cpp`、`Strings.cpp`、`DownloadTransferHTTP.cpp`、`DownloadTransferHTTPS.cpp`、`EDPacket.cpp`、`Security.cpp`、`UploadTransferHTTP.cpp`、`StdAfx.h` 等 230 个文件。

---

## 12. 验证记录

- **三配置编译**：Debug / Release / MinSizeRel 全量重编链接通过（`cmake-build-clean-{debug,release,minsizerel}`；因 `vcvars64.bat` 内部 `reg.exe` 受策略限制，需手动设置 `PATH`/`INCLUDE`/`LIB` 指向 MSVC 14.52 + Windows Kits 10.0.26100.0）。
- **启动冒烟**：Release 限时 18 秒运行，退出码 124（正常运行至超时被终止），无崩溃、无残留进程。
- **下载复验**（上一轮）：HTTP 1MB 文件 SHA-256 一致、ed2k 生成 `.sd`，退出码 0；真实 AppData/注册表未改动。
- **残留审计**：旧类名 `CShellIcons`/`CRazaImageList`、兼容层头文件、指针异常捕获与 `Delete()`、`CBuffer::` 压缩调用均为 0；`LoadCursor` 全项目 0 引用，剩余 `LoadIcon` 全部为合法全局/类方法。
- 注：最后一次编译验证之后仅有一处注释文字更新（`Shareaza.h`），不影响二进制产物。

---

## 13. 遗留事项

1. **界面相关死代码尚未清理**：全局扫描出约 60 个无调用、非虚、非回调的界面遗留方法（主要在 `MatchObjects.cpp` 搜索结果 UI、`Downloads.cpp` 批量操作；另有 2 个纯死声明 `CLibraryRecent::RunVerify`、`CHostBrowser::StreamContent`，2 段整段注释代码，2 个空壳实现）。已确认非虚接口，`CUploadTransfer::Promote` 为虚函数需保留。
2. `Buffer.h`/`Buffer.cpp` 曾由用户在 IDE 中编辑（删除 `CBuffer` 压缩方法），本轮通过新建 `BufferCompression` 模块承接，未回退该简化方向。
3. 所有改动均未提交，建议按主题拆分 commit 以便回溯。
