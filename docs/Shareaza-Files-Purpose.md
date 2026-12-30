# Shareaza 文件用途清单（含下载/上传核心判定）

> 扫描基线：`shareaza/` 下全部 `.cpp`/`.h`/`.hpp`/`.inl` 共 261 个文件，另附外部库与资源目录。
> 仅做静态归属判定，未改动任何源码。

## 判定标准

| 标记 | 含义 | 是否下载/上传核心 |
| --- | --- | --- |
| `核心·下载` | 直接参与下载数据通路（下载对象、任务、源、分片、写盘、各协议下载传输） | 是 |
| `核心·上传` | 直接参与上传数据通路（上传队列/传输、文件读取、共享文件与库响应） | 是 |
| `核心·双向` | 连接、传输、邻居会话等下载与上传共用的双向通道 | 是 |
| `核心支撑` | 不直接搬数据，但下载/上传核心运行时强依赖（协议编解码、缓冲、哈希、事件循环、握手） | 否 |
| `非核心` | 媒体库外围、搜索、设置、安全规则、界面/入口/诊断等，不影响数据搬运 | 否 |

判定原则：按「数据是否真的被搬运」划线。

- **核心**：直接构建、调度、执行下载/上传数据搬运，或构成下载与上传共用双向通道。
- **核心支撑**：本身不搬数据，但核心运行缺它就不通（如 G2 包编解码、CBuffer、连接握手、UVLoop、HttpRequest）。
- **非核心**：改坏它最多影响搜索、显示、规则、配置或诊断，下载与上传主链路仍能跑。

## 统计

| 分类 | 文件数 |
| --- | --- |
| 核心·下载 | 40 |
| 核心·上传 | 24 |
| 核心·双向 | 42 |
| 核心支撑 | 73 |
| 非核心 | 88 |
| 合计 | 267 |

## 核心·下载（40）

| 文件 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `BTTrackerRequest.cpp` | BT tracker announce/scrape 请求线程与定时重发（peer 源发现） | 核心·下载 |
| `BTTrackerRequest.h` | CBTTrackerRequest / CBTTrackerRequests 声明 | 核心·下载 |
| `Download.cpp` | CDownload 主体：下载对象状态机、分片完成合并、完成校验与持久化、上/下传入口 | 核心·下载 |
| `Download.h` | CDownload / CDownloads / CDownloadTransfer 前置声明与接口 | 核心·下载 |
| `DownloadBase.cpp` | 下载基类：公共字段、XML 序列化/反序列化 | 核心·下载 |
| `DownloadBase.h` | CDownloadBase 声明 | 核心·下载 |
| `Downloads.cpp` | CDownloads 全局下载表：查找/新增/删除、事件分发、定时保存、启动恢复 | 核心·下载 |
| `Downloads.h` | CDownloads 类声明与下载事件常量 | 核心·下载 |
| `DownloadSource.cpp` | 单个下载源：地址/协议/客户端标识、连接状态、失败计数与超时淘汰 | 核心·下载 |
| `DownloadSource.h` | CDownloadSource 声明及按时间排序的比较器 | 核心·下载 |
| `DownloadTask.cpp` | 下载任务线程：挑源、请求分片、接收数据、校验、写盘、重试（BeginThread 调用点） | 核心·下载 |
| `DownloadTask.h` | CDownloadTask 声明（继承 CThreadImpl，自带取消/唤醒事件） | 核心·下载 |
| `DownloadTransfer.cpp` | 下载传输基类：速率统计、窗口/计数、与任务和源的绑定 | 核心·下载 |
| `DownloadTransfer.h` | CDownloadTransfer 声明 | 核心·下载 |
| `DownloadTransferBT.cpp` | BitTorrent 分片下载：piece 请求、choke/unchoke、块重组与 TTH 校验 | 核心·下载 |
| `DownloadTransferBT.h` | CDownloadTransferBT 声明 | 核心·下载 |
| `DownloadTransferDC.cpp` | DC++ 文件下载：$ADCGET 请求、位置偏移、分块接收 | 核心·下载 |
| `DownloadTransferDC.h` | CDownloadTransferDC 声明 | 核心·下载 |
| `DownloadTransferED2K.cpp` | eDonkey2000 下载：分段请求、块接收、SHA1 分块校验 | 核心·下载 |
| `DownloadTransferED2K.h` | CDownloadTransferED2K 声明 | 核心·下载 |
| `DownloadTransferFTP.cpp` | FTP/FTPS/FTPSI 下载：REST 断点续传、SIZE、TLS 会话、数据通道 | 核心·下载 |
| `DownloadTransferFTP.h` | CDownloadTransferFTP 声明 | 核心·下载 |
| `DownloadTransferHTTP.cpp` | HTTP/HTTPS 下载：Range 续传、重定向、gzip、断点恢复（含 HTTPS 实现） | 核心·下载 |
| `DownloadTransferHTTP.h` | CDownloadTransferHTTP 声明 | 核心·下载 |
| `DownloadTransferHTTPBase.h` | HTTP/HTTPS/FTP 共用的 HTTP 风格下载基类（头解析、Range、状态行） | 核心·下载 |
| `DownloadTransferHTTPS.h` | CDownloadTransferHTTPS 声明（实现与 HTTP 共用） | 核心·下载 |
| `DownloadWithFile.cpp` | 下载落盘层：稀疏文件分配、分片区间读写、文件句柄缓存 | 核心·下载 |
| `DownloadWithFile.h` | CDownloadWithFile 声明 | 核心·下载 |
| `DownloadWithSearch.cpp` | 下载过程中自动/定时补充搜索源（G2/G1/ED2K） | 核心·下载 |
| `DownloadWithSearch.h` | CDownloadWithSearch 声明 | 核心·下载 |
| `DownloadWithSources.cpp` | 源管理：添加/匹配查询命中、失败源记录、源列表持久化 | 核心·下载 |
| `DownloadWithSources.h` | CDownloadWithSources / CFailedSource 声明 | 核心·下载 |
| `DownloadWithTiger.cpp` | TigerTree 校验：收集 TTH 根/块池、逐块验证、触发完成判定 | 核心·下载 |
| `DownloadWithTiger.h` | CDownloadWithTiger 声明 | 核心·下载 |
| `DownloadWithTorrent.cpp` | BT 下载附属：tracker 列表、web seed、peer 列表、.torrent 保存与恢复 | 核心·下载 |
| `DownloadWithTorrent.h` | CDownloadWithTorrent 声明 | 核心·下载 |
| `DownloadWithTransfers.cpp` | 多传输并行调度：按协议/源创建传输、限速、汇总进度 | 核心·下载 |
| `DownloadWithTransfers.h` | CDownloadWithTransfers 声明 | 核心·下载 |
| `QueryHit.cpp` | 查询命中包解析：GGEP/URN 提取哈希、文件信息 → 可加入下载的源 | 核心·下载 |
| `QueryHit.h` | CQueryHit 声明 | 核心·下载 |

## 核心·上传（24）

| 文件 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `Library.cpp` | CLibrary 共享文件库主对象：共享文件索引、查询命中生成、上传取文件入口 | 核心·上传 |
| `Library.h` | CLibrary / CLibraryFolder 声明 | 核心·上传 |
| `SharedFile.cpp` | 共享文件对象：元数据、哈希集合、查询命中应答字段 | 核心·上传 |
| `SharedFile.h` | CSharedSource / CLibraryFile 共享侧接口声明 | 核心·上传 |
| `UploadFile.cpp` | 上传文件：按字节范围读盘、上传进度、校验数据块 | 核心·上传 |
| `UploadFile.h` | CUploadFile 声明 | 核心·上传 |
| `UploadFiles.cpp` | 上传文件集合：为共享文件生成上传条目、枚举与会话统计 | 核心·上传 |
| `UploadFiles.h` | CUploadFiles 声明 | 核心·上传 |
| `UploadQueue.cpp` | 上传队列：排队、槽位分配、限速、公平轮转 | 核心·上传 |
| `UploadQueue.h` | CUploadQueue 声明 | 核心·上传 |
| `UploadQueues.cpp` | 上传队列集合：按来源/带宽模式（全速/限速/停止）管理队列 | 核心·上传 |
| `UploadQueues.h` | CUploadQueues 声明 | 核心·上传 |
| `Uploads.cpp` | CUploads 全局上传管理：总带宽预算、上传总数、会话统计与事件 | 核心·上传 |
| `Uploads.h` | CUploads 声明 | 核心·上传 |
| `UploadTransfer.cpp` | 上传传输基类：分片发送、读盘衔接、限速、进度回调 | 核心·上传 |
| `UploadTransfer.h` | CUploadTransfer 声明 | 核心·上传 |
| `UploadTransferBT.cpp` | BT 上传：piece 分块响应、choke/unchoke、upload-only 逻辑 | 核心·上传 |
| `UploadTransferBT.h` | CUploadTransferBT 声明 | 核心·上传 |
| `UploadTransferDC.cpp` | DC++ 上传：$ADCGET 响应、TTH 校验、大小限制 | 核心·上传 |
| `UploadTransferDC.h` | CUploadTransferDC 声明 | 核心·上传 |
| `UploadTransferED2K.cpp` | eDonkey2000 上传：文件请求、分段响应、队列等待 | 核心·上传 |
| `UploadTransferED2K.h` | CUploadTransferED2K 声明 | 核心·上传 |
| `UploadTransferHTTP.cpp` | HTTP / Gnutella-over-HTTP 文件服务式上传（Range、hashset、TigerTree 头） | 核心·上传 |
| `UploadTransferHTTP.h` | CUploadTransferHTTP 声明 | 核心·上传 |

## 核心·双向（42）

| 文件 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `BTClient.cpp` | CBTClient：BT peer 会话（握手、位图、interested/choke、piece 收发） | 核心·双向 |
| `BTClient.h` | CBTClient 声明 | 核心·双向 |
| `BTClients.cpp` | CBTClients：BT 客户端连接池与遍历 | 核心·双向 |
| `BTClients.h` | CBTClients 声明 | 核心·双向 |
| `Connection.cpp` | CConnection：TCP socket 生命周期、非阻塞连接、收发缓冲与事件回调 | 核心·双向 |
| `Connection.h` | CConnection 声明 | 核心·双向 |
| `DCClient.cpp` | CDCClient：DC 会话（$MyNick/$Lock/$ConnectToMe/搜索/文件传输） | 核心·双向 |
| `DCClient.h` | CDCClient 声明 | 核心·双向 |
| `DCClients.cpp` | CDCClients：DC 客户端连接池 | 核心·双向 |
| `DCClients.h` | CDCClients 声明 | 核心·双向 |
| `DCNeighbour.cpp` | DC hub 邻居连接：hub 登录与转发消息 | 核心·双向 |
| `DCNeighbour.h` | CDCNeighbour 声明 | 核心·双向 |
| `EDClient.cpp` | CEDClient：ED2K 客户端会话状态（用户哈希、连接、文件请求/应答） | 核心·双向 |
| `EDClient.h` | CEDClient 声明 | 核心·双向 |
| `EDClients.cpp` | CEDClients：ED2K 客户端连接池 | 核心·双向 |
| `EDClients.h` | CEDClients 声明 | 核心·双向 |
| `EDNeighbour.cpp` | ED2K 邻居：服务器登录/peer 会话、上下传与源交换消息 | 核心·双向 |
| `EDNeighbour.h` | CEDNeighbour 声明 | 核心·双向 |
| `FragmentedFile.cpp` | CFragmentedFile 分片文件：区间完成表、稀疏布局、读写分派（下载写/上传读） | 核心·双向 |
| `FragmentedFile.h` | CFragmentedFile / CVirtualFilePart 声明 | 核心·双向 |
| `G1Neighbour.cpp` | G1 邻居：握手后 ping/query/queryhit/push 处理 | 核心·双向 |
| `G1Neighbour.h` | CG1Neighbour 声明 | 核心·双向 |
| `G2Neighbour.cpp` | G2 邻居：包分派、查询、路由、push、UDP 引导 | 核心·双向 |
| `G2Neighbour.h` | CG2Neighbour 声明 | 核心·双向 |
| `Neighbour.cpp` | 邻居基类：连接收发、查询哈希表、路由、请求转发 | 核心·双向 |
| `Neighbour.h` | CNeighbour 声明 | 核心·双向 |
| `Neighbours.cpp` | 邻居集合：连接建立/断开的统一管理、按协议枚举、统计 | 核心·双向 |
| `Neighbours.h` | CNeighbours 声明 | 核心·双向 |
| `NeighboursWithED2K.cpp` | ED2K 邻居扩展：服务器/peer 连接与消息 | 核心·双向 |
| `NeighboursWithED2K.h` | CNeighboursWithED2K 声明 | 核心·双向 |
| `NeighboursWithG1.cpp` | Gnutella1 邻居扩展：G1 邻居接入与消息 | 核心·双向 |
| `NeighboursWithG1.h` | CNeighboursWithG1 声明 | 核心·双向 |
| `NeighboursWithG2.cpp` | Gnutella2 邻居扩展：hub 邻居接入与 G2 包 | 核心·双向 |
| `NeighboursWithG2.h` | CNeighboursWithG2 声明 | 核心·双向 |
| `Network.cpp` | CNetwork 全局网络核心：监听/连接、邻居表、握手、收包分派、带宽计数 | 核心·双向 |
| `Network.h` | CNetwork 声明 | 核心·双向 |
| `Transfer.cpp` | CTransfer 传输基类：共享缓冲、流量统计、状态与回调 | 核心·双向 |
| `Transfer.h` | CTransfer 声明 | 核心·双向 |
| `TransferFile.cpp` | CTransferFile：传输用文件句柄、范围读写、稀疏/追加写 | 核心·双向 |
| `TransferFile.h` | CTransferFile / CTransferFiles 声明 | 核心·双向 |
| `Transfers.cpp` | CTransfers 传输集合：定时器关闭、批量停止、统计 | 核心·双向 |
| `Transfers.h` | CTransfers 声明 | 核心·双向 |

## 核心支撑（73）

| 文件 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `BENode.cpp` | Bencode 解码/编码（.torrent、tracker 响应、DHT 报文） | 核心支撑 |
| `BENode.h` | CBENode 声明 | 核心支撑 |
| `BTInfo.cpp` | CBTInfo/CBTFile：.torrent 解析与生成、文件到分片的偏移映射 | 核心支撑 |
| `BTInfo.h` | CBTInfo / CBTFile / CBTTracker 声明 | 核心支撑 |
| `BTPacket.cpp` | BitTorrent peer-wire 报文封装/解析/池 | 核心支撑 |
| `BTPacket.h` | CBTPacket 声明 | 核心支撑 |
| `Buffer.cpp` | CBuffer：字节缓冲读写、追加、查找、指针推进、基础转码 | 核心支撑 |
| `Buffer.h` | CBuffer 声明与内联存取 | 核心支撑 |
| `BufferCompression.cpp` | zlib/bzip2/gzip 压缩解压实现（拆自 CBuffer） | 核心支撑 |
| `BufferCompression.h` | RazaCompression 压缩函数声明 | 核心支撑 |
| `Datagram.cpp` | G2 UDP 数据报封装（分片、序列号、确认） | 核心支撑 |
| `Datagram.h` | CDatagramIn 声明 | 核心支撑 |
| `DatagramPart.cpp` | G2 数据报分片重组与重传 | 核心支撑 |
| `DatagramPart.h` | CDatagramOut 声明 | 核心支撑 |
| `Datagrams.cpp` | CDatagrams：UDP 数据报收发调度与已完成分派 | 核心支撑 |
| `Datagrams.h` | CDatagrams 声明 | 核心支撑 |
| `DCPacket.cpp` | DC 报文封装/解析/对象池 | 核心支撑 |
| `DCPacket.h` | CDCPacket 声明 | 核心支撑 |
| `EDPacket.cpp` | ED2K 报文封装/解析（协议头、tag、包池） | 核心支撑 |
| `EDPacket.h` | CEDPacket / CEDTag 声明 | 核心支撑 |
| `FileFragments.hpp` | 外部 FileFragments 聚合头（区间集合库） | 核心支撑 |
| `G1Packet.cpp` | Gnutella1 报文：描述符、TTL、路由、GGEP 附件编解码 | 核心支撑 |
| `G1Packet.h` | CG1Packet 声明 | 核心支撑 |
| `G2Packet.cpp` | Gnutella2 包编解码：类型/序列/片段/子包树 | 核心支撑 |
| `G2Packet.h` | CG2Packet 声明 | 核心支撑 |
| `GGEP.cpp` | GGEP 扩展块解析与构造 | 核心支撑 |
| `GGEP.h` | CGGEPBlock / CGGEPItem 声明 | 核心支撑 |
| `GProfile.cpp` | G2 profile：能力位、统计信息交换 | 核心支撑 |
| `GProfile.h` | CGProfile 声明 | 核心支撑 |
| `Handshake.cpp` | 各协议握手消息实现 | 核心支撑 |
| `Handshake.h` | CHandshake 声明 | 核心支撑 |
| `Handshakes.cpp` | CHandshakes：握手管理器（接受/发起、线程与事件、按协议分发） | 核心支撑 |
| `Handshakes.h` | CHandshakes 声明 | 核心支撑 |
| `HashDatabase.cpp` | CHashDatabase：ED2K/TTH 哈希库索引（查找共享文件哈希） | 核心支撑 |
| `HashDatabase.h` | CHashDatabase 声明 | 核心支撑 |
| `Hashes.hpp` | 外部 Hashes 聚合头（哈希与策略库） | 核心支撑 |
| `HttpRequest.cpp` | CHttpRequest：HTTP/HTTPS 请求线程、重定向、分块/gzip、TLS | 核心支撑 |
| `HttpRequest.h` | CHttpRequest 声明 | 核心支撑 |
| `LibraryBuilder.cpp` | CLibraryBuilder：磁盘扫描、哈希计算、入库构建线程 | 核心支撑 |
| `LibraryBuilder.h` | CLibraryBuilder 声明 | 核心支撑 |
| `LibraryMaps.cpp` | CLibraryMaps：哈希→库文件映射、共享文件查找 | 核心支撑 |
| `LibraryMaps.h` | CLibraryMaps 声明 | 核心支撑 |
| `MiniUPnP.cpp` | CMiniUPnP：UPnP/NAT-PMP 端口映射（入站连接） | 核心支撑 |
| `MiniUPnP.h` | CMiniUPnP 声明 | 核心支撑 |
| `NeighboursBase.cpp` | 邻居容器基类：增删、查找、地址比较 | 核心支撑 |
| `NeighboursBase.h` | CNeighboursBase 声明 | 核心支撑 |
| `NeighboursWithConnect.cpp` | 可主动连接邻居扩展（连接建立流程） | 核心支撑 |
| `NeighboursWithConnect.h` | CNeighboursWithConnect 声明 | 核心支撑 |
| `NeighboursWithRouting.cpp` | 带路由表邻居扩展（转发、路由查询） | 核心支撑 |
| `NeighboursWithRouting.h` | CNeighboursWithRouting 声明 | 核心支撑 |
| `Packet.cpp` | CPacket 协议包公共基类：包头、缓冲、水位、读写校验 | 核心支撑 |
| `Packet.h` | CPacket 声明 | 核心支撑 |
| `PacketBuffer.cpp` | C packet 缓冲与收包分派（连接读缓冲 → 协议包） | 核心支撑 |
| `PacketBuffer.h` | CPacketBuffer 声明 | 核心支撑 |
| `ShakeNeighbour.cpp` | 握手前协议识别与 Shake 连接（含超长行截断保护） | 核心支撑 |
| `ShakeNeighbour.h` | CShakeNeighbour 声明 | 核心支撑 |
| `ShareazaFile.cpp` | CShareazaFile：哈希集合、大小、URN、序列化 | 核心支撑 |
| `ShareazaFile.h` | CShareazaFile 声明 | 核心支撑 |
| `ShareazaThread.cpp` | 原生 _beginthreadex 线程入口与全局线程注册表自由函数（句柄/优先级/关闭/回收） | 核心支撑 |
| `ShareazaThread.h` | 原生线程入口与注册表函数声明 | 核心支撑 |
| `ShareazaURL.cpp` | ShareazaURL/magnet/ed2k/gnutella 链接解析与生成 | 核心支撑 |
| `ShareazaURL.h` | CShareazaURL 声明 | 核心支撑 |
| `StdAfx.cpp` | 协议名称表 protocolNames、默认端口表 protocolPorts 及少量全局实现 | 核心支撑 |
| `StdAfx.h` | 公共头、PROTOCOLID 枚举、平台声明、内联工具、锁/临界区断言调试设施 | 核心支撑 |
| `Strings.cpp` | 字符分类、编码转换、词典排序、字符串工具 | 核心支撑 |
| `Strings.h` | 字符串工具声明与内联 | 核心支撑 |
| `ThreadImpl.h` | CThreadImpl / CThreadRunner：Doze 等待、取消标志、唤醒事件、消息泵 | 核心支撑 |
| `UPnP.h` | UPnP 抽象接口 | 核心支撑 |
| `UVLoop.cpp` | CUVLoop libuv 事件循环线程、异步任务投递、DNS、定时器、socket 就绪回调 | 核心支撑 |
| `UVLoop.h` | CUVLoop / CUVWakeup / UVTask 声明 | 核心支撑 |
| `ZLibWarp.cpp` | CZLib：zlib 压缩/解压/校验包装 | 核心支撑 |
| `ZLibWarp.h` | CZLib 声明 | 核心支撑 |

## 非核心（88）

| 文件 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `CMakeLists.txt` | shareaza 编译目标、源文件清单、依赖库与 MinSizeRel/Debug 优化选项 | 非核心 |
| `ComObject.h` | 引用计数基类（搜索对象生命周期） | 非核心 |
| `compatibility.manifest` | Windows 兼容性清单（DPI/权限） | 非核心 |
| `CrawlSession.cpp` | G2 网络拓扑爬行会话（诊断性节点遍历） | 非核心 |
| `CrawlSession.h` | CCrawlSession 声明 | 非核心 |
| `DiscoveryServices.cpp` | GWebCache 等服务发现：HTTP 拉取主机列表 | 非核心 |
| `DiscoveryServices.h` | CDiscoveryServices 声明 | 非核心 |
| `DownloadGroup.cpp` | 下载分组（分类标签）对象与 XML 存取 | 非核心 |
| `DownloadGroup.h` | CDownloadGroup 声明 | 非核心 |
| `DownloadGroups.cpp` | 下载分组集合管理 | 非核心 |
| `DownloadGroups.h` | CDownloadGroups 声明 | 非核心 |
| `DownloadWithExtras.cpp` | 下载评星/评论（G2 review、ED2K comment）存取 | 非核心 |
| `DownloadWithExtras.h` | CDownloadReview / CDownloadWithExtras 声明 | 非核心 |
| `HeadlessIPC.cpp` | 单实例命名管道 IPC、ACL 令牌、命令行转发与退出通知 | 非核心 |
| `HeadlessIPC.h` | IPC 命令常量与接口声明 | 非核心 |
| `HostCache.cpp` | 主机缓存：地址可用性统计与 XML 持久化 | 非核心 |
| `HostCache.h` | CHostCache 声明 | 非核心 |
| `HubHorizon.cpp` | G2 hub 视野：已知 hub 地址缓存 | 非核心 |
| `HubHorizon.h` | CHubHorizon* 声明 | 非核心 |
| `Kademlia.cpp` | Kademlia DHT：节点表、查找、源/关键词发布 | 非核心 |
| `Kademlia.h` | CKademlia 声明 | 非核心 |
| `LibraryBuilderInternals.cpp` | 元数据解析内部实现（FLV/ID3/XML 等） | 非核心 |
| `LibraryBuilderInternals.h` | CLibraryBuilderInternals 声明 | 非核心 |
| `LibraryDictionary.cpp` | 媒体库关键词词典（供 G2 查询哈希与搜索使用） | 非核心 |
| `LibraryDictionary.h` | CLibraryDictionary 声明 | 非核心 |
| `LibraryFolders.cpp` | 共享文件夹集合管理与遍历 | 非核心 |
| `LibraryFolders.h` | CLibraryFolders 声明 | 非核心 |
| `LibraryHistory.cpp` | 最近完成/下载历史记录 | 非核心 |
| `LibraryHistory.h` | CLibraryHistory / CLibraryRecent 声明 | 非核心 |
| `LocalSearch.cpp` | 本地共享，文件搜索与库内查询 | 非核心 |
| `LocalSearch.h` | CLocalSearch 声明 | 非核心 |
| `ManagedSearch.cpp` | 托管搜索对象：发起/停止查询、结果收集、G1/G2/ED2K/DC 分发 | 非核心 |
| `ManagedSearch.h` | CManagedSearch 声明 | 非核心 |
| `MatchObjects.cpp` | 搜索结果匹配：CMatchFile / CMatchList 过滤与聚合 | 非核心 |
| `MatchObjects.h` | CMatchFile / CMatchList 声明 | 非核心 |
| `NativeException.h` | 标准 C++ 异常类型替代 MFC 异常 | 非核心 |
| `PongCache.cpp` | G1 pong 缓存（防路由回环） | 非核心 |
| `PongCache.h` | CPongCache 声明 | 非核心 |
| `QueryHashGroup.cpp` | 查询哈希分组 | 非核心 |
| `QueryHashGroup.h` | CQueryHashGroup 声明 | 非核心 |
| `QueryHashMaster.cpp` | 全局查询哈希主控（定时重建/合并） | 非核心 |
| `QueryHashMaster.h` | CQueryHashMaster 声明 | 非核心 |
| `QueryHashTable.cpp` | 查询哈希表（关键词集合、压缩、合并） | 非核心 |
| `QueryHashTable.h` | CQueryHashTable 声明 | 非核心 |
| `QueryKeys.cpp` | 查询关键词哈希表计算与命中测试 | 非核心 |
| `QueryKeys.h` | CQueryKeys 声明 | 非核心 |
| `QuerySearch.cpp` | 查询对象：关键词、过滤条件、序列化为各协议查询包 | 非核心 |
| `QuerySearch.h` | CQuerySearch / CQuerySearchPtr 声明 | 非核心 |
| `RegExpHelper.h` | std::regex 内联正则匹配辅助 | 非核心 |
| `Registry.cpp` | 注册表模拟（AppData/reg.xml 读写、<PreConnect>） | 非核心 |
| `Registry.h` | CRegistry / CPreConnectItem 声明 | 非核心 |
| `Res/Shareaza.ico` | 应用图标资源 | 非核心 |
| `resource.h` | 资源 ID 定义 | 非核心 |
| `ResultFilters.cpp` | 搜索结果过滤器（类型/大小/名称正则） | 非核心 |
| `ResultFilters.h` | CResultFilters 声明 | 非核心 |
| `revision.h` | 版本号定义 | 非核心 |
| `revision.js` | 版本/构建信息脚本片段 | 非核心 |
| `RouteCache.cpp` | G2 路由缓存（按哈希记录邻居） | 非核心 |
| `RouteCache.h` | CRouteCache 声明 | 非核心 |
| `Scheduler.cpp` | 调度器：带宽模式切换、退出/关机计划任务 | 非核心 |
| `Scheduler.h` | ScheduleTask 枚举与 CScheduler 声明 | 非核心 |
| `Schema.cpp` | G2 XML schema 定义解析 | 非核心 |
| `Schema.h` | CSchema 声明 | 非核心 |
| `SchemaCache.cpp` | schema 缓存与按名查找 | 非核心 |
| `SchemaCache.h` | CSchemaCache 声明 | 非核心 |
| `SchemaMember.cpp` | schema 成员/类型/值语义 | 非核心 |
| `SchemaMember.h` | CSchemaMember 声明 | 非核心 |
| `SearchManager.cpp` | 搜索管理器：搜索会话表、事件与生命周期 | 非核心 |
| `SearchManager.h` | CSearchManager 声明 | 非核心 |
| `SecureRule.cpp` | 安全规则：IP/哈希/文件名/协议匹配 | 非核心 |
| `SecureRule.h` | CSecureRule / CSecureRuleList 声明 | 非核心 |
| `Security.cpp` | 安全管理器：规则集合、封禁、导入导出与持久化 | 非核心 |
| `Security.h` | CSecurity 声明 | 非核心 |
| `Settings.cpp` | 281 项配置描述符、默认值、读写与变更通知 | 非核心 |
| `Settings.h` | CSettings 与各配置分组结构声明 | 非核心 |
| `Shareaza.cpp` | wmain 入口、CShareazaApp、命令行解析、主线程任务泵、AddDownload 导出 | 非核心 |
| `Shareaza.h` | CShareazaApp / 命令行 / CoreEvent 声明 | 非核心 |
| `Shareaza.rc` | 资源脚本（图标、版本信息；已移除内嵌 Web 管理页面） | 非核心 |
| `Shareaza.snk` | 程序集强命名密钥文件 | 非核心 |
| `SharedFolder.cpp` | 共享目录监视（FindFirstChangeNotification）与扫描 | 非核心 |
| `SharedFolder.h` | CSharedFolder 声明 | 非核心 |
| `targetver.h` | 目标 Windows 版本宏（SDKDDKVer） | 非核心 |
| `ValueConv.h` | UTF-8/Base64/时间/三态值转换辅助 | 非核心 |
| `VendorCache.cpp` | 客户端厂商标识码（vendor code）查表 | 非核心 |
| `VendorCache.h` | CVendor / CVendorCache 声明 | 非核心 |
| `XML.cpp` | 旧 CXMLNode/CXMLAttribute 封装（转调 tinyxml2） | 非核心 |
| `XML.h` | XML 封装声明 | 非核心 |
| `XML.inl` | XML 模板/内联辅助 | 非核心 |

## 外部目录与资源

| 路径 | 用途 | 下载/上传核心 |
| --- | --- | --- |
| `HashLib/CMakeLists.txt` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/ED2K.cpp` | eDonkey2000 分块 MD4 哈希（eMule 兼容） | 核心支撑 |
| `HashLib/ED2K.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/HashLib.cpp` | 哈希库公共调度与初始化 | 核心支撑 |
| `HashLib/HashLib.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/HashLib.rc` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/MD4.cpp` | MD4 实现（ED2K 哈希基础） | 核心支撑 |
| `HashLib/MD4.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/MD4_asm.asm` | MD4 汇编加速实现 | 核心支撑 |
| `HashLib/MD5.cpp` | MD5 实现（Gnutella/元数据哈希） | 核心支撑 |
| `HashLib/MD5.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/MD5_asm.asm` | MD5 汇编加速实现 | 核心支撑 |
| `HashLib/SHA.cpp` | SHA1 实现（G1/G2 与 ED2K 校验） | 核心支撑 |
| `HashLib/SHA.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/SHA_asm.asm` | SHA 汇编加速实现 | 核心支撑 |
| `HashLib/TigerTree.cpp` | TigerTree 哈希树计算与校验（BT/G2/DC 分片校验基础） | 核心支撑 |
| `HashLib/TigerTree.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/Tiger_asm.asm` | Tiger 汇编加速实现 | 核心支撑 |
| `HashLib/Utility.hpp` | 哈希库字节交换/端序辅助 | 核心支撑 |
| `HashLib/resource.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/stdafx.cpp` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `HashLib/stdafx.h` | 外部哈希库：MD4/MD5/SHA/TigerTree/ED2K 计算（不修改） | 核心支撑 |
| `FileFragments/List.hpp` | 外部 FileFragments 区间集合库（下载/上传分片区间依赖，不修改） | 核心支撑 |
| `FileFragments/Queue.hpp` | 外部 FileFragments 区间集合库（下载/上传分片区间依赖，不修改） | 核心支撑 |
| `FileFragments/Range.hpp` | 外部 FileFragments 区间集合库（下载/上传分片区间依赖，不修改） | 核心支撑 |
| `FileFragments/Ranges.hpp` | 外部 FileFragments 区间集合库（下载/上传分片区间依赖，不修改） | 核心支撑 |
| `Hashes/CheckingPolicies.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/Hash.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/HashDescriptors.cpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/HashDescriptors.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/HashStringConversion.cpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/HashStringConversion.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/Hashes.dox` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/StoragePolicies.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `Hashes/ValidationPolicies.hpp` | 外部 Hashes 哈希/策略库（不修改） | 核心支撑 |
| `TorrentWizard/BENode.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/BENode.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/Buffer.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/Buffer.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/CmdLine.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/CmdLine.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageComment.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageComment.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageFinished.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageFinished.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageOutput.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageOutput.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PagePackage.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PagePackage.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageSingle.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageSingle.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageTracker.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageTracker.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageWelcome.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/PageWelcome.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/StdAfx.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/StdAfx.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/Strings.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/Strings.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentBuilder.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentBuilder.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentWizard.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentWizard.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentWizard.rc` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentWizard_141.vcxproj` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/TorrentWizard_141.vcxproj.filters` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/WizardSheet.cpp` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/WizardSheet.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/resource.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `TorrentWizard/targetver.h` | 独立的 .torrent 制作向导工程（保留跟踪源码，不接入主程序） | 非核心 |
| `dht/dht.c` | 外部 Kademlia DHT 实现（C 语言，节点查找/路由表，不修改） | 非核心 |
| `dht/dht.h` | 外部 Kademlia DHT 接口声明（不修改） | 非核心 |
| `dht/README` | 外部 dht 库说明文档 | 非核心 |
| `Schemas/**` | G2 协议 XML schema / XSD 数据文件（46 个 .xml + 46 个 .xsd + 图标与说明），共 92 个文件：.xml×46、.xsd×46 | 非核心 |
| `Data/**` | 静态数据文件（客户端标识、图标等），共 9 个文件：.dat×8、.xml×1 | 非核心 |

## 一页速查：下载/上传核心链路

- 下载主链：`ShareazaURL` → `CDownloads` → `CDownload`（`Download.cpp` + `DownloadWith*`）→ `CDownloadTask` → `CDownloadSource` → `CDownloadTransfer*`（BT/ED2K/DC/HTTP(S)/FTP(S)）→ `CFragmentedFile`/`CDownloadWithFile` → 落盘。
- 上行入口：`CNetwork`/`CNeighbour`（G1/G2/ED2K/DC/BT 邻居）→ `CUploads` → `CUploadQueues`/`CUploadQueue` → `CUploadTransfer*` → `CUploadFile`/`CTigerTree` → 读共享文件。
- 共享源：`CLibrary`/`CLibraryMaps`/`CSharedFile` 提供可上传文件；`CQueryHit` 把查询命中转成 `CDownloadSource`。
- 共用底座：`Connection`、`Transfer*`、`Network`、`UVLoop`、`ThreadImpl`、`ShareazaThread`、协议包编解码、`CBuffer`、`HashLib`、`FileFragments`、`Hashes`。

> 结论：直接属于下载/上传核心的文件共 **106** 个（下载 40、上传 24、双向 42），核心支撑 73 个，非核心 88 个。
