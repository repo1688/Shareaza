# Debug 记录：release-exit-crash

## 症状

- Release 版 Shareaza.exe 收到 WM_CLOSE 后崩溃，退出码 -1073741819（0xC0000005）
- Windows 事件日志：出错模块 Shareaza.exe，异常代码 0xc0000005，错误偏移 0x0000000000001e60（相对模块基址）
- 后果：ExitInstance 保存序列（Downloads.Save/DownloadGroups.Save/Library.Save/Security.Save/HostCache.Save/UploadQueues.Save/DiscoveryServices.Save/Settings.Save）无法完成
- 对照：Debug 版同一冒烟场景退出码 0（干净退出）
- 基线：MFC 依赖存在时就已崩溃，属既有缺陷，非阶段 3 改动引入（阶段 3 后仍复现）

## 环境

- g:\Shareaza，CMake + clang-cl / NMake，vcpkg x64-windows-static
- Release 构建目录：g:\Shareaza\cmake-build-clean-release
- 复现方式：UserPath 注册表指向沙箱 → 启动 12s → taskkill（发 WM_CLOSE）→ 100% 崩溃
- DEBUG_EVIDENCE_DIR：C:\Users\weiqk\AppData\Local\Temp\trae-debug-shareaza\release-exit-crash
- 证据采集：DBWIN 监听（OutputDebugString 既有通道）→ 本地 ndjson/txt 文件；崩溃函数定位用链接器 map 文件

## 假设（H1–H5，可证伪）

| # | 假设 | 验证手段 |
| --- | --- | --- |
| H1 | 崩溃在 ExitInstance 保存序列的某个 Save（CArchive 序列化悬空对象/空数据） | map 定位 + 阶段插桩 |
| H2 | 崩溃在线程关闭阶段（CloseThread/TerminateThread 后访问已终止线程资源） | 同上 |
| H3 | 崩溃在 ExitInstance 之后的静态析构（全局对象互删乱序） | 同上 |
| H4 | 崩溃在 OLE/COM 终结路径 | 同上 |
| H5 | 崩溃在窗口销毁后异步回调（WSAAsyncGetHostByName 通知 / OnWinsock 悬空句柄） | 同上 |

## 进度

- [x] 假设列表
- [x] 崩溃函数定位：`CAlbumFolder::~CAlbumFolder()`（无打点版偏移 0x1e60=+0xA0；打点版偏移 0x1e90=+0xD0，恒定复现）
- [x] 反汇编：崩溃指令为析构成员清理序列中 `mov rcx,[rsi+88h]; call delete`——m_pFolders 的 CPlex 块释放时堆指针悬空/堆元数据损坏
- [x] 阶段插桩：崩溃发生在 "saved"（8 个 Save 全部完成）之后 → DiscoveryServices/HostCache/Downloads/TrackerRequests.Clear() 均正常 → `Library.Clear()` → `delete m_pAlbumRoot` 递归析构中（约第 2-3 个子 folder）
- [x] E1：删除 Clear 内部打点 → 崩溃恢复（5/5）；恢复 → 稳定（E2 5/5，10/10）→ **Clear 递归删除过程存在时序敏感 UB**
- [x] dbg-threads 插桩：saved 后进程内 4 线程 = 主线程 + 3 个无名系统线程（Transfers/Library 已正常回收）；GetThreadDescription 为空
- [ ] 线程 start address 识别（进行中）
- [ ] 根因确认（候选：GFL 等第三方库线程与主线程堆释放竞争 / 递归析构双重 RemoveAll 的优化暴露 UB）
- [ ] 最小修复
- [ ] post-fix 验证
- [ ] 清理插桩

## 关键证据

1. 保存序列完整执行（"saved"），事件日志"保存无法完成"系早期推断，实为保存后清理阶段崩溃
2. 崩溃点恒定于 ~CAlbumFolder 析构（多处偏移，随打点版式变化，函数不变）
3. dbg-clear 打点（Clear 入口 + subfolders-done）是崩溃抑制的唯一关键因子（E1/E2 对照）
4. 崩溃版 saved 后仍有 3 个非 Shareaza 无名线程存活
5. Debug 版同路径不崩（CRT 堆检查未报警）

## 结论（本轮会话：INCONCLUSIVE，未做修复）

| 假设 | 状态 | 证据 |
| --- | --- | --- |
| H1 崩溃在保存序列 | REJECTED | 插桩证实 8 个 Save 全部完成（"saved" 标记后才崩） |
| H2 线程关闭阶段崩溃 | REJECTED | 三个 threads-stopped 标记全过；Transfers/Library 线程确认正常回收 |
| H3 静态析构乱序 | REJECTED | 崩溃在 ExitInstance 内 Library.Clear() 阶段（"finalized" 未到达） |
| H4 OLE/COM 终结 | REJECTED | 崩溃点反汇编为 ~CAlbumFolder 成员清理，非 COM 路径 |
| H5 窗口销毁后异步回调 | REJECTED | 崩溃点不在消息路径；3 个存活线程为 Windows 线程池 worker，稳定版/崩溃版均存在 |
| H6（新增）~CAlbumFolder 运行于悬空内存（UAF） | CONFIRMED（现象）/ INCONCLUSIVE（制造者） | 崩溃指令 `delete [this+0x88]`（m_pFolders 的 Plex，本应为 NULL）读出悬空指针；UAF 在单一启动会话内制造（无/有 Library.dat 均 100% 崩，Load 路径排除） |

## 关键机制发现

1. **dbg-clear 打点（Clear 入口 + subfolders-done，每层递归 2 次 OutputDebugString）是崩溃的唯一抑制因子**：在→10/10 稳定；删→5/5 崩溃。时序敏感 UAF。
2. UAF 爆发点恒定于 `~CAlbumFolder` 成员清理（多次编译版式下偏移稳定，函数不变）。
3. Debug 版不崩（CRT 堆检查未报警）——Release 优化下的时序敏感 UB。
4. PageHeap 定位制造者的尝试因 HKLM 写权限被拒而中止。

## 收尾状态

- 全部插桩已清理（grep 残留为 0）；/MAP 链接配置已恢复
- 双配置构建通过；冒烟：Release -1073741819（Bug A 仍复现，与清理前一致）、Debug 0
- 遗留取证工具：TEMP\trae-debug-shareaza\release-exit-crash\（dbwin-run.ps1 等，不在工作区）

## 后续路径（需用户决策）

- A（推荐）：用户以管理员执行一次 PageHeap 注册后由我继续定位——命令：
  `reg add "HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\Image File Execution Options\Shareaza.exe" /v GlobalFlag /t REG_DWORD /d 0x02000000 /f` 与
  `reg add ... /v PageHeapFlags /t REG_DWORD /d 0x3 /f`，之后直接复现（无需重启），UAF 将当场 AV 于制造处；定位后需同样管理员权限删除该键清理。
- B：临时保留 dbg-clear 两个打点作为稳定措施，先行继续归档基线收集（工程上可行但不优雅）。
- C：放弃深挖，Bug A 作为已知缺陷记录。
