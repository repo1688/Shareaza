# 归档基线（CArchive 落盘格式）· 阶段 4 前置

- 目的：在替换 MFC `CArchive` 之前，固定各 `.dat` 归档文件的格式基线，供阶段 4 逐文件对照与回归校验。
- 采集方式：打点版 Release / Debug 各跑一次完整「启动 → 扫描 → taskkill 关闭」会话，收集沙箱内落盘的原始 `.dat`。
- 基线样本：`cmake-build-clean-debug\migration-sandbox\archive-baseline\release\` 与 `...\debug\`（两配置文件大小逐字节一致）。
- 环境：clang-cl / NMake，Unicode；`CArchive` 当前仍来自 MFC（StdAfx.h `afxwin.h`，尚未替换）。
- 日期：2026-12-18

## UserPath 注册表键位（已修复）

此前 `Settings.cpp:71` 用空 section 注册 `UserPath`（`Add( _T(""), _T("UserPath"), ... )`），而 `CRegistry` 对空 section 不追加 `\General`，导致读写落在根键：

```
HKCU\Software\Shareaza\Shareaza\UserPath             ← 修复前
```

现已改为 `Add( _T("General"), _T("UserPath"), ... )`，读写统一到：

```
HKCU\Software\Shareaza\Shareaza\General\UserPath     ← 修复后（唯一键位）
```

本次基线样本采集于修复前（使用根键）；修复后已验证写 `General\UserPath` 可使沙箱生效，且程序不会在根键写入 `UserPath`。

## 采样会话与稳定性

- Release 打点版（含 AlbumFolder.cpp 的 dbg-clear 两处打点，Bug A 临时稳定措施）：沙箱环境下 3/3 关闭码 0；采集首跑出现一次 -1073741819（偶发，Bug A 时序敏感），复跑 3 次全部干净退出后采样的文件有效。
- Debug 版：退出码 0。

## CArchive 编码要点（阶段 4 需逐项复刻）

MFC `CArchive`（VS2026 14.52，arccore.cpp）：

| 元素 | 编码 |
| --- | --- |
| `int/BOOL/DWORD`（`ar <<`） | 4 字节小端 |
| `QWORD/ULARGE_INTEGER` | 8 字节小端 |
| `WriteCount(n)` | n < 0xFFFF：WORD 小端；否则 WORD 0xFFFF + DWORD（_WIN64 下 ≥0xFFFFFFFF 再加 QWORD） |
| `CString`（Unicode 构建） | BYTE 0xFF + WORD 0xFFFE + 长度：<255 单字节；<0xFFFE：BYTE 0xFF + WORD；否则 BYTE 0xFF + WORD 0xFFFF + DWORD；随后为 UTF-16LE 字符数据（无 NUL） |
| `ar.Write(buf, n)` | 原始字节，无包装 |
| `SerializeOut(hash)`（Hashes 系列） | 先 `WriteCount` 存储标志（0=空，1=有效），再写固定长度摘要字节（见 StdAfx.h `SerializeOut/SerializeIn`） |
| 文件缓冲 | Library 用 256KB，其余默认 4KB（仅性能，不影响格式） |

## 各文件格式

### Library1.dat / Library2.dat（双文件轮换）

- 写入：`CLibrary::Save()`（Library.cpp:319）——先写 8 字节 FILETIME 占位，再 CArchive 存 `CLibrary::Serialize`，完成后回写真实 FILETIME 到文件头（轮换加载时按该时间取最新者，Library.cpp:236-280）。
- 头 16 字节（基线样本）：`B8 8F 8D 2C 70 8E DD 01`（FILETIME）+ `1F 00 00 00`（LIBRARY_SER_VERSION=31，Library.h:12）。
- `CLibrary::Serialize`（Library.cpp:389）顺序：
  1. `nVersion`（int=31）
  2. `LibraryDictionary.Serialize`（LibraryDictionary.cpp:336）—— DWORD 词数
  3. `LibraryMaps.Serialize1` / `Serialize2`
  4. `LibraryFolders.Serialize`（LibraryFolders.cpp:701）—— WriteCount(顶层文件夹数) + 逐个 `CLibraryFolder::Serialize`（SharedFolder.cpp，嵌套子文件夹/文件列表），随后 `m_pAlbumRoot->Serialize`（AlbumFolder.cpp:995 附近：WriteCount(m_pXML!=NULL) + 元数据/子 folder/文件引用树）
  5. `LibraryHistory.Serialize`（LibraryHistory.cpp:222）
- 单文件 `CLibraryFile::Serialize`（SharedFile.cpp:927）字段序：名称、Index、Size、FILETIME、Shared、VirtualSize[+VirtualBase]、SHA1/Tiger/MD5/ED2K/BTH 五组哈希、Verify、SchemaURI+元数据 XML、Rating、Comments、ShareTags、MetadataAuto、MetadataTime、Hits/Uploads 计数、Bogus、WriteCount(源数)+源列表。
- 基线样本 4,832,134 字节——显著大于沙箱 3 个样本文件：首次运行（无旧 Library.dat）时 Library.cpp:283-287 默认加入 `CompletePath`（d:\weiqk\Downloads）与 TorrentPath 并扫描索引，故含真实用户下载目录条目（头中可见 `d:\weiqk\Downloads`）。只作格式基线使用，不迁移内容。

### DownloadGroups.dat

- 写入：`CDownloadGroups::Save`（DownloadGroups.cpp:251），.tmp 临时文件 + 换名策略实际为直接写 .dat（写 .tmp 后 CopyFile/Move 的路径见源码）。
- 结构（DownloadGroups.cpp:319）：DWORD GROUPS_SER_VERSION=7 → WriteCount(下载 SID 数) + 逐个 DWORD m_nSerID → WriteCount(组数) + 逐组 `[BYTE 是否超级组][组 Serialize]`。
- 基线头：`07 00 00 00 | 00 00 | 05 00 | 01 FF FE FF 03 "All" ...`（0 下载、5 组、首组为超级组、名称 "All"）。

### HostCache.dat

- 写入：`CHostCache::Save`（HostCache.cpp:99，.tmp→.dat）。
- 结构（HostCache.cpp:151）：DWORD HOSTCACHE_SER_VERSION=21 → WriteCount(协议缓存数) + 逐个 `[DWORD PROTOCOLID][CHostCacheList::Serialize]`。
- 基线头：`15 00 00 00 | 07 00 | 01 00 00 00 ...`（ver 21、7 个协议缓存、首个 G1）。

### Discovery.dat

- 写入：`CDiscoveryServices::Save`（DiscoveryServices.cpp:458，.tmp→.dat）。
- 结构（DiscoveryServices.cpp:513）：DWORD 版本=7 → WriteCount(服务数) + 逐服务 16 字段（DiscoveryServices.cpp:2134）：Type(int)、Address(CString)、G2/G1(BOOL)、Created/Accessed/Updated(DWORD 时间)、Accesses/Updates/Failures/Hosts/TotalHosts/URLs/TotalURLs(DWORD)、AccessPeriod/UpdatePeriod(DWORD)、Pong(CString)。
- 基线头：`07 00 00 00 | 4A 00 | 02 00 00 00 | FF FE FF 29 "http://au.gnutella..."`（ver 7、74 服务、首服务 type=2、URL 41 字符）。

### Security.dat

- 写入：`CSecurity::Save`（Security.cpp:874，.tmp→.dat）。
- 结构（Security.cpp:929）：DWORD SECURITY_SER_VERSION=6 → BOOL m_bDenyPolicy → WriteCount(规则数) + 逐规则 `CSecureRule::Serialize`（SecureRule.cpp:299：int Type、DWORD Action、CString Comment、GUID 16B、Expire/Ever(DWORD)、按类型 Address(IP+Mask 4+4B)/IPv6(16B+前缀)/Content(CString)）。
- 基线样本 10 字节 = `06 00 00 00 | 00 00 00 00 | 00 00`（ver 6、策略拒绝=0、0 规则）——注意空规则表时 WriteCount(0) 占 2 字节。

### UploadQueues.dat

- 写入：`CUploadQueues::Save`（UploadQueues.cpp:457，.tmp→.dat）。
- 结构（UploadQueues.cpp:512）：DWORD 版本=6 → WriteCount(队列数) + 逐队列 `CUploadQueue::Serialize`（名称 CString、各 DWORD 参数、IP/Hash 掩码等）。
- 基线头：`06 00 00 00 | 06 00 | FF FE FF 10 "eDonkey Partials" ...`（ver 6、6 队列、首队列名 16 字符）。

### TigerTree.dat

- 非归档，固定布局哈希库（HashDatabase.cpp:29-109）：
  - magic `"HFDB1001"`（8B）→ DWORD m_nOffset（索引区偏移）→ DWORD m_nIndex（条目数）→ 数据区（TigerTree 块）→ 偏移处 HASHDB_INDEX 数组。兼容读旧版 `HFDB1000`。
- 基线样本 16 字节 = 空库：`"HFDB1001" + 10 00 00 00（offset=16）+ 00 00 00 00（0 条）`。

### 其余落盘文件（非 CArchive）

- `Shareaza.db3`（SQLite，GetDatabase，Shareaza.cpp:2182）、`Default.m3u`、`ChatChanlist.dat`（0 字节）、`Profile.xml`、`DefaultServers.dat`/`DefaultServices.dat`（随安装目录，只读种子）——阶段 4 范围外，仅登记。

## 与冒烟脚本的耦合提醒

1. `UserPath` 写 `HKCU\Software\Shareaza\Shareaza\General\UserPath`（修复后唯一键位）；若该值为空或 `Data` 子目录创建失败，程序回退到 `%APPDATA%\Shareaza`。
2. 程序退出时**不会回写** `UserPath` 到注册表（实测退出后原值保持不变），脚本需自行删除恢复。
3. Library 双文件轮换：只删一个 Library*.dat 时会取较新的另一个，采集干净基线需把 `Data\Library*.dat` 全部清掉。
