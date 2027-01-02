#include "StdAfx.h"
#include "Shareaza.h"

#include "BTClients.h"
#include "BTInfo.h"
#include "BTTrackerRequest.h"
#include "DCClients.h"
#include "DiscoveryServices.h"
#include "Download.h"
#include "DownloadGroups.h"
#include "Downloads.h"
#include "EDClients.h"
#include "GProfile.h"
#include "HeadlessIPC.h"
#include "HostCache.h"
#include "Library.h"
#include "LibraryBuilder.h"
#include "ManagedSearch.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHashMaster.h"
#include "QuerySearch.h"
#include "Registry.h"
#include "Scheduler.h"
#include "SchemaCache.h"
#include "Security.h"
#include "Settings.h"
#include "ShareazaURL.h"
#include "SharedFile.h"
#include "Transfers.h"
#include "UVLoop.h"
#include "UploadQueues.h"
#include "Uploads.h"
#include "VendorCache.h"

#include "revision.h"		// to update build time

const wchar_t* const RT_BMP = L"BMP";
const wchar_t* const RT_JPEG = L"JPEG";
const wchar_t* const RT_PNG = L"PNG";
const wchar_t* const RT_GZIP = L"GZIP";
const wchar_t* const RT_XSL = L"XSL";
// double scaleX = 1;
// double scaleY = 1;

/////////////////////////////////////////////////////////////////////////////
// Headless URL handling / AddDownload API (definitions near the end of this file)
static bool AddParsedDownload(CShareazaURL* pURL, const wchar_t* pszDestDir);
static bool AddDownloadString(const std::wstring& strURL, const std::wstring& strDestDir);

/////////////////////////////////////////////////////////////////////////////
// CRazaCommandLineInfo（MFC CCommandLineInfo 的最小等价实现，语义见 Shareaza.h）

CRazaCommandLineInfo::CRazaCommandLineInfo()
	: m_bShowSplash		( true )
	, m_bRunEmbedded	( false )
	, m_bRunAutomated	( false )
{
	m_nShellCommand = FileNew;
}

void CRazaCommandLineInfo::ParseParam(const wchar_t* pszParam, bool bFlag, bool bLast)
{
	// MFC 的 CCommandLineInfo::ParseParam(NULL, FALSE, TRUE) 只触发 ParseLast，
	// 不会把 NULL 当作 C 字符串使用；这里必须保留该契约。
	if ( pszParam == nullptr )
	{
		ParseLast( bLast );
		return;
	}

	if ( bFlag )
	{
		std::string sFlag( AnsiEncode( pszParam ) );
		ParseParamFlag( sFlag.c_str() );
	}
	else
	{
		ParseParamNotFlag( pszParam );
	}
	ParseLast( bLast );
}

void CRazaCommandLineInfo::ParseParamFlag(const char* pszParam)
{
	if ( std::strcmp( pszParam, "pt" ) == 0 )
		m_nShellCommand = FilePrintTo;
	else if ( std::strcmp( pszParam, "p" ) == 0 )
		m_nShellCommand = FilePrint;
	else if ( RazaStrNICmp( pszParam, "RestartByRestartManager", 23 ) == 0 )
	{
		std::wstring strParam( WideFromAscii( pszParam ) );
		if ( strParam.length() == 23 + 36 )
		{
			m_nShellCommand = RestartByRestartManager;
		}
	}
	else if ( std::strcmp( pszParam, "ddenoshow" ) == 0 )
		m_nShellCommand = FileDDENoShow;
	else if ( std::strcmp( pszParam, "dde" ) == 0 )
		m_nShellCommand = FileDDE;
	else if ( RazaStrICmp( pszParam, "Embedding" ) == 0 )
	{
		m_bRunEmbedded = true;
		m_bShowSplash = false;
	}
	else if ( RazaStrICmp( pszParam, "Automation" ) == 0 )
	{
		m_bRunAutomated = true;
		m_bShowSplash = false;
	}
}

void CRazaCommandLineInfo::ParseParamNotFlag(const wchar_t* pszParam)
{
	if ( m_strFileName.empty() )
		m_strFileName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strPrinterName.empty() )
		m_strPrinterName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strDriverName.empty() )
		m_strDriverName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strPortName.empty() )
		m_strPortName = pszParam;
}

void CRazaCommandLineInfo::ParseLast(bool bLast)
{
	if ( bLast )
	{
		if ( m_nShellCommand == FileNew && ! m_strFileName.empty() )
			m_nShellCommand = FileOpen;
		m_bShowSplash = ! m_bRunEmbedded && ! m_bRunAutomated;
	}
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaCommandLineInfo

CShareazaCommandLineInfo::CShareazaCommandLineInfo()
	: m_bNoSplash		( false )
	, m_bHelp			( false )
	, m_bWait			( false )
	, m_bHashing		( false )
{
}

void CShareazaCommandLineInfo::ParseParam(const wchar_t* pszParam, bool bFlag, bool bLast)
{
	if ( bFlag )
	{
		if ( ! RazaStrICmp( pszParam, L"tray" ) || ! RazaStrICmp( pszParam, L"nosplash" ) )
		{
			m_bNoSplash = true;
			return;
		}
		else if ( ! RazaStrICmp( pszParam, L"nowarn" ) )
		{
			return;
		}
		else if ( ! RazaStrICmp( pszParam, L"?" ) )
		{
			m_bHelp = true;
			return;
		}
		else if ( ! RazaStrNICmp( pszParam, L"task", 4 ) )
		{
			m_sTask = pszParam + 4;
			return;
		}
		else if ( ! RazaStrICmp( pszParam, L"wait" ) )
		{
			m_bWait = true;
			return;
		}
		else if ( ! RazaStrICmp( pszParam, L"hash" ) ||
				  ! RazaStrICmp( pszParam, L"starthash" ) )
		{
			m_bHashing = true;
			return;
		}
	}
	CRazaCommandLineInfo::ParseParam( pszParam, bFlag, bLast );
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp
// MFC 移除 phase 0：IMPLEMENT_DYNAMIC / BEGIN_MESSAGE_MAP / END_MESSAGE_MAP 全部去除
// CShareazaApp 不再继承 CWinApp，改为普通类

CShareazaApp		theApp;
int32_t				g_nArgc = 0;
wchar_t**			g_pArgv = nullptr;

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp construction

CShareazaApp::CShareazaApp()
	:	m_bInteractive			( false )
	,	m_bLive					( false )
	,	m_bClosing				( false )
	,	m_bHashing				( false )
	,	m_bIsVistaOrNewer		( false )
	,	m_bLimitedConnections	( false )
	,	m_bShutdownRequested						( false )
	,	m_bSanityRequested							( false )

{
	// Modern platforms have no XP-era half-open connection limit.
	m_bIsVistaOrNewer = true;
	m_bLimitedConnections = false;

	std::memset( m_nVersion, 0,  sizeof( m_nVersion ) );
	std::memset( m_pBTVersion, 0,  sizeof( m_pBTVersion ) );

}

CShareazaApp::~CShareazaApp()
{
	if ( m_pMutex >= 0 )
	{
		{ uv_fs_t oFs83 = {}; if ( (m_pMutex) >= 0 ) { uv_fs_close( nullptr, &oFs83, m_pMutex, nullptr ); uv_fs_req_cleanup( &oFs83 ); } }
		{ uv_fs_t oFs84 = {}; if ( ( GetShareazaAppDataPath() + L"\\Shareaza.lock" ).c_str() ) { uv_fs_unlink( nullptr, &oFs84, RazaUtf16ToUtf8( ( GetShareazaAppDataPath() + L"\\Shareaza.lock" ).c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs84 ); } }
		m_pMutex = -1;
	}
}

bool CShareazaApp::InitInstance()
{
	// libuv 事件循环底座：供 DNS 解析、传输事件与定时器使用
	UVLoop.Start();

	// MFC 移除 phase 0：不再调 CWinApp 基类。SetRegistryKey() 改自己实现（见 InitResources 底部）。
	// CWinApp::InitInstance();

	// MFC 移除 phase 0：SetRegistryKey 是 CWinApp 成员，自己实现。
	// 下面在 InitResources() 之后自己调 _tWinRegCreate(HKEY_CURRENT_USER, ...)

	InitResources();			// Loads theApp settings.
	Settings.Load();			// Loads settings. Depends on InitResources().

	if ( ! ParseCommandLine() )
		return false;

	// MFC 移除 phase 0：MRU/Shell open 是 UI 功能，headless 不需要。

	if ( m_cmdInfo.m_bHelp )
	{
		std::fputs( "Command-line options:\n\n-? : Display this help\n-nosplash : Suppress startup splash step\n-nowarn : Ignore alpha (daily builds) version warning\n-wait : Wait for other application instance exit\n-hash / -starthash : Start with library hashing\n-task<action> : Pass a scheduler task to the running instance\n", stderr );
		return false;
	}

	ShowStartupText();

#if ! RELEASE_BUILD
#endif // RELEASE_BUILD

	m_bInteractive = true;

	SplashStep( L"Network", ( ( m_cmdInfo.m_bNoSplash || ! m_cmdInfo.m_bShowSplash ) ? 0 : 16 ), false );
		if ( ! Network.Init() )
		{
			SplashAbort();
			std::fputs( "Failed to initialize network sockets.\n", stderr );
			return false;
		}
	SplashStep( L"Database" );
		PurgeDeletes();
	SplashStep( L"Metadata Schemas" );
		if ( SchemaCache.Load() < 46 )
		{
			SplashAbort();
			std::fputs( "Failed to load metadata schemas. Please reinstall application.\n", stderr );
			return false;
		}
		if ( ! Settings.Library.SafeExecute.size() )
		{
			std::wstring sTypeFilter;
			static const wchar_t* szTypes[] =
			{
				CSchema::uriArchive,
				CSchema::uriAudio,
				CSchema::uriVideo,
				CSchema::uriBook,
				CSchema::uriCollection,
				CSchema::uriImage,
				CSchema::uriBitTorrent,
				nullptr
			};
			for ( int32_t i = 0; szTypes[ i ]; ++ i )
				if ( CSchemaPtr pSchema = SchemaCache.Get( szTypes[ i ] ) )
					sTypeFilter += pSchema->GetFilterSet().c_str();
			CSettings::LoadSet( &Settings.Library.SafeExecute, sTypeFilter.c_str() );
		}
	SplashStep( L"Vendor Data" );
		VendorCache.Load();
	SplashStep( L"Profile" );
		MyProfile.Load();
	SplashStep( L"Security Services" );
		Security.Load();
	SplashStep( L"Query Manager" );
		QueryHashMaster.Create();
	SplashStep( L"Host Cache" );
		HostCache.Load();
	SplashStep( L"Discovery Services" );
		DiscoveryServices.Load();
	SplashStep( L"Download Manager" );
		Downloads.Load();
	SplashStep( L"Upload Manager" );
		UploadQueues.Load();
	SplashStep( L"Library" );
		Library.Load();
	SplashStep();

	m_bLive = true;

	// 深度去 GUI 阶段 3：启动无窗口单实例 IPC（命名管道 + 令牌）
	HeadlessIPCStartServer();

	// MFC 移除 phase 0：ProcessShellCommand 已移除，自己处理命令行文件打开
	// 正常启动 ShellCommand == FileNew 或 FileNewNoUI（什么都不做，等用户打开）
	// 如果是 FileOpen，打开命令行传入的文件
	if ( m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::FileOpen && ! m_cmdInfo.m_strFileName.empty() )
	{
		// 命令行带 -destdir 时直接按 URL 下载（磁力链/HTTP/ed2k 等），否则沿用原有 Open 流程
		if ( m_cmdInfo.m_sDestDir.empty() ||
			 ! AddDownloadString( m_cmdInfo.m_strFileName.c_str(), m_cmdInfo.m_sDestDir.c_str() ) )
		{
			Open( m_cmdInfo.m_strFileName.c_str(), true, false );
		}
	}

	Settings.Save();

	return true;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp termination

int32_t CShareazaApp::ExitInstance()
{
	// 停止单实例 IPC，防止退出序列期间再收到新命令
	HeadlessIPCStopServer();

	if ( m_bInteractive )
	{
		// Bug A 修复：headless 模式下不需要等待光标 UI 反馈，直接移除。
		// Release 下 MFC CWaitCursor 构造函数依赖 CWinApp 状态，phase 0 后崩溃。
		// CWaitCursor pCursor;

		SplashStep( L"Disconnecting" );
		DiscoveryServices.Stop();
		Network.Disconnect();

		SplashStep( L"Stopping Library Tasks" );
		LibraryBuilder.CloseThread();
		Library.CloseThread();

		SplashStep( L"Stopping Transfers" );
		Transfers.StopThread();
		Downloads.CloseTransfers();

		SplashStep( L"Clearing Clients" );
		Uploads.Clear( false );
		BTClients.Clear();
		DCClients.Clear();
		EDClients.Clear();

		SplashStep( L"Saving" );
		if ( m_bLive )
		{
			Downloads.Save();
			DownloadGroups.Save();
			Library.Save();
			Security.Save();
			HostCache.Save();
			UploadQueues.Save();
			DiscoveryServices.Save();
			Settings.Save();
		}

		SplashStep( L"Finalizing" );
		DiscoveryServices.Clear();
		HostCache.Clear();
		Downloads.Clear( true );
		TrackerRequests.Clear();
		Network.Clear();

		SplashStep();
	}

	Library.Clear();

	// 不手动清 SchemaCache：进程退出时 OS 回收所有内存，
	// 避免静态析构顺序问题。
	// SchemaCache.Clear();

	UVWakeup.Clear();
	UVLoop.Stop();

	// MFC 移除 phase 0：不再调 CWinApp 基类清理
	return 0;
}

bool CShareazaApp::ParseCommandLine()
{
	// MFC 移除 phase 0：自己遍历命令行参数，代替 CWinApp::ParseCommandLine
	// MFC 版只是遍历 argc/argv，对每个参数调 ParseParam——和我们一样。
	// CWinApp::ParseCommandLine( m_cmdInfo );
	m_cmdInfo.ParseParam( nullptr, false, true );

	// 预扫描 -destdir/-dest <folder>：从参数序列中剥离，避免文件夹被当成文件名。
	std::vector< int32_t > oArgs;
	for ( int32_t i = 1 ; i < g_nArgc ; i++ )
	{
		if ( ! RazaStrICmp( g_pArgv[i], L"-destdir" ) ||
			 ! RazaStrICmp( g_pArgv[i], L"--destdir" ) ||
			 ! RazaStrICmp( g_pArgv[i], L"-dest" ) )
		{
			if ( i + 1 < g_nArgc )
				m_cmdInfo.m_sDestDir = g_pArgv[ ++i ];
			continue;
		}
		oArgs.push_back( i );
	}
	for ( size_t k = 0 ; k < oArgs.size() ; k++ )
	{
		const wchar_t* pszArg = g_pArgv[ oArgs[ k ] ];
		const bool bFlag = ( pszArg[0] == L'-' || pszArg[0] == L'/' );
		// MFC 的 ParseParam 收到的是去掉前导 '-' 或 '/' 之后的参数名
		m_cmdInfo.ParseParam( bFlag ? pszArg + 1 : pszArg, bFlag, ( k + 1 == oArgs.size() ) );
	}
	m_cmdInfo.ParseParam( nullptr, false, true );

	// -hash / -starthash: enable automatic library hashing (incl. on startup)
	m_bHashing = ( m_cmdInfo.m_bHashing != false );

	bool bFirst = false;
	for (;;)
	{
		// Unified single-instance PID lock file (libuv, no OS-specific mutex).
		const std::wstring sLockPath = GetShareazaAppDataPath() + L"\\Shareaza.lock";
		const std::string sLockUtf8 = RazaUtf16ToUtf8( sLockPath.c_str() );
		uv_fs_t oReq = {};
		int hLock = uv_fs_open( nullptr, &oReq, sLockUtf8.c_str(),
			UV_FS_O_CREAT | UV_FS_O_EXCL | UV_FS_O_RDWR, 0600, nullptr );
		uv_fs_req_cleanup( &oReq );
		if ( hLock >= 0 )
		{
			const std::string sPid = std::to_string( uv_os_getpid() );
			uv_buf_t oBuf = uv_buf_init( const_cast< char* >( sPid.c_str() ),
				static_cast< unsigned int >( sPid.size() ) );
			uv_fs_t oWrite = {};
			uv_fs_write( nullptr, &oWrite, hLock, &oBuf, 1, 0, nullptr );
			uv_fs_req_cleanup( &oWrite );
			m_pMutex = hLock;
			bFirst = true;
		}
		else
		{
			// Check whether the recorded owner process is still alive.
			uv_fs_t oOpen = {};
			const int hExisting = uv_fs_open( nullptr, &oOpen, sLockUtf8.c_str(), UV_FS_O_RDONLY, 0, nullptr );
			uv_fs_req_cleanup( &oOpen );
			int nOwnerPid = -1;
			if ( hExisting >= 0 )
			{
				char szBuf[ 64 ] = {};
				uv_buf_t oBuf = uv_buf_init( szBuf, sizeof( szBuf ) - 1 );
				uv_fs_t oRead = {};
				const int64_t nRead = uv_fs_read( nullptr, &oRead, hExisting, &oBuf, 1, 0, nullptr );
				uv_fs_req_cleanup( &oRead );
				{ uv_fs_t oFs85 = {}; if ( (hExisting) >= 0 ) { uv_fs_close( nullptr, &oFs85, hExisting, nullptr ); uv_fs_req_cleanup( &oFs85 ); } }
				if ( nRead > 0 )
				{
					szBuf[ nRead ] = '\0';
					nOwnerPid = atoi( szBuf );
				}
			}
			if ( nOwnerPid <= 0 || uv_kill( nOwnerPid, 0 ) < 0 )
			{
				{ uv_fs_t oFs86 = {}; if ( sLockPath.c_str() ) { uv_fs_unlink( nullptr, &oFs86, RazaUtf16ToUtf8( sLockPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs86 ); } }
				continue;
			}
		}

		if ( ! m_cmdInfo.m_bWait || bFirst )
			break;

		// Wait for first instance exit
		RazaSleep( 250 );
	}

	if ( ! m_cmdInfo.m_sTask.empty() )
	{
		// Pass scheduler task to existing instance over authenticated named pipe
		if ( ! bFirst )
			HeadlessIPCSend( IPC_SCHEDULER, m_cmdInfo.m_sTask );
		return false;
	}

	if ( ! bFirst )
	{
		if ( m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::FileOpen )
		{
			m_cmdInfo.m_strFileName.erase( 0, m_cmdInfo.m_strFileName.find_first_not_of( L" \t\r\n\"" ) ), m_cmdInfo.m_strFileName.erase( m_cmdInfo.m_strFileName.find_last_not_of( L" \t\r\n\"" ) + 1 );
			if ( ! m_cmdInfo.m_sDestDir.empty() )
			{
				// url\0destdir\0
				const int32_t nLen1 = m_cmdInfo.m_strFileName.length() + 1;
				const int32_t nLen2 = m_cmdInfo.m_sDestDir.length() + 1;
				std::wstring oData( nLen1 + nLen2, L'\0' );
				memcpy( &oData[0], m_cmdInfo.m_strFileName.c_str(), nLen1 * sizeof( wchar_t ) );
				memcpy( &oData[0] + nLen1, m_cmdInfo.m_sDestDir.c_str(), nLen2 * sizeof( wchar_t ) );
				HeadlessIPCSend( IPC_ADDDOWNLOAD, oData );
			}
			else
			{
				HeadlessIPCSend( IPC_OPEN, m_cmdInfo.m_strFileName );
			}
		}
		// Don't start second instance
		return false;
	}

	if ( m_cmdInfo.m_bWait )
		// Wait for other instance complete exit
		RazaSleep( 1000 );

	// Continue Shareaza execution
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// GetProfileString / WriteProfileString：读写 AppData\reg.xml 中
// HKEY_CURRENT_USER\Software\Shareaza\Shareaza\<section> 下的值

std::wstring CShareazaApp::GetProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszDefault)
{
	std::wstring strResult = CRegistry::GetString( lpszSection, lpszEntry, L"" );
	if ( strResult.empty() && lpszDefault != nullptr )
		strResult = lpszDefault;
	return strResult;
}

bool CShareazaApp::WriteProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszValue)
{
	if ( lpszValue == nullptr )
		return CRegistry::DeleteValue( lpszSection, lpszEntry );
	return CRegistry::SetString( lpszSection, lpszEntry, lpszValue );
}

std::wstring GetShareazaAppDataPath()
{
	static std::wstring s_strAppData;

	if ( ! s_strAppData.empty() )
		return s_strAppData;

	std::wstring strDir = RazaGetModuleFileName();
	const size_t nSlash = RazaFindPathSep( strDir );
	if ( nSlash != std::wstring::npos )
		strDir = strDir.substr( 0,  nSlash  );

	// 从可执行文件目录向上查找包含 Data 与 reg.xml 的 AppData 目录
	std::wstring strCur = strDir;
	for ( int32_t i = 0 ; i < 8 ; i++ )
	{
		const std::wstring strCandidate = RazaJoinPath( strCur, L"AppData" );
		if ( RazaPathFileExists( RazaJoinPath( strCandidate, L"Data" ).c_str() ) &&
			 RazaPathFileExists( RazaJoinPath( strCandidate, L"reg.xml" ).c_str() ) )
		{
			s_strAppData = strCandidate;
			return s_strAppData;
		}

		const size_t nPos = RazaFindPathSep( strCur );
		if ( nPos == std::wstring::npos )
			break;
		strCur = strCur.substr( 0,  nPos  );
	}

	s_strAppData = RazaJoinPath( strDir, L".." ) + RazaPathSep + L".." + RazaPathSep + L"AppData";
	return s_strAppData;
}

// MFC 移除 phase 0：OpenDocumentFile 已移除（CWinApp 文档/视图入口），
// ProcessShellCommand 替换为内联 switch 后无调用方。

bool CShareazaApp::Open(const wchar_t* lpszFileName, bool bDoIt, bool bDisplay)
{
	size_t nLength = wcslen( lpszFileName );
	if (      nLength > 8  && ! RazaStrICmp( lpszFileName + nLength - 8,  L".torrent" ) )
		return OpenTorrent( lpszFileName, bDoIt );
	else if ( nLength > 3  && ! RazaStrICmp( lpszFileName + nLength - 3,  L".sd" ) )
		return OpenDownload( lpszFileName, bDoIt );
	else if ( nLength > 15 && ! RazaStrICmp( lpszFileName + nLength - 15, L"hublist.xml.bz2" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! RazaStrICmp( lpszFileName + nLength - 4,  L".url" ) )
		return OpenInternetShortcut( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! RazaStrICmp( lpszFileName + nLength - 4,  L".met" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! RazaStrICmp( lpszFileName + nLength - 4,  L".dat" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( bDisplay && DisplayFile( lpszFileName, bDoIt ) )
		return true;

	return OpenURL( lpszFileName, bDoIt );
}

bool CShareazaApp::DisplayFile(const wchar_t* lpszFileName, bool bDoIt)
{
	std::unique_lock< decltype(Library.m_pSection) > pLibraryLock( Library.m_pSection );
	if ( LibraryMaps.LookupFileByPath( lpszFileName ) != nullptr )
		return true;

	return false;
}

bool CShareazaApp::OpenImport(const wchar_t* lpszFileName, bool bDoIt)
{
	if ( ! bDoIt )
		return true;

	const size_t nLen = wcslen( lpszFileName ) + 1;
	wchar_t* pszPath = new wchar_t[ nLen ];
	wcscpy( pszPath, lpszFileName );
	if ( PostCoreEvent( CORE_IMPORT, (uintptr_t)pszPath ) )
	{
		pszPath = nullptr;	// Ownership handed off to the core thread
		return true;
	}

	delete [] pszPath;
	return false;
}

bool CShareazaApp::OpenInternetShortcut(const wchar_t* lpszFileName, bool bDoIt)
{
	std::wstring sURL;
	if ( lpszFileName )
	{
		std::ifstream oFile( RazaUtf16ToUtf8( lpszFileName ) );
		std::string sLine;
		bool bInSection = false;
		while ( std::getline( oFile, sLine ) )
		{
			while ( ! sLine.empty() && ( sLine.back() == '\r' || sLine.back() == '\n' ) )
				sLine.pop_back();
			const size_t nFirst = sLine.find_first_not_of( " \t" );
			if ( nFirst == std::string::npos ) continue;
			if ( sLine[ nFirst ] == '[' )
			{
				const size_t nEnd = sLine.find( ']', nFirst );
				bInSection = ( nEnd != std::string::npos ) &&
					( sLine.compare( nFirst + 1, nEnd - nFirst - 1, "InternetShortcut" ) == 0 );
				continue;
			}
			if ( ! bInSection || sLine.compare( nFirst, 4, "URL=" ) != 0 ) continue;
			sURL = RazaUtf8ToUtf16( sLine.substr( nFirst + 4 ).c_str() );
			break;
		}
	}
	if ( sURL.empty() )
		return false;

	return OpenURL( sURL.c_str(), bDoIt );
}

bool CShareazaApp::OpenTorrent(const wchar_t* lpszFileName, bool bDoIt)
{
	if ( ! bDoIt )
		return true;

	// Open torrent
	const size_t nLen = wcslen( lpszFileName ) + 1;
	wchar_t* pszPath = new wchar_t[ nLen ];
	wcscpy( pszPath, lpszFileName );
	if ( PostCoreEvent( CORE_TORRENT, (uintptr_t)pszPath ) )
	{
		pszPath = nullptr;	// Ownership handed off to the core thread
		return true;
	}

	delete [] pszPath;
	return false;
}

bool CShareazaApp::OpenURL(const wchar_t* lpszFileName, bool bDoIt, bool bSilent)
{

	CShareazaURL* pURL = new CShareazaURL();
	if ( pURL && pURL->Parse( lpszFileName ) )
	{
		if ( bDoIt )
		{
			if ( pURL->m_nAction == CShareazaURL::uriCommand )
			{
				delete pURL;
				return false;	// Headless: no command dialog or WM_COMMAND handler
			}
			PostCoreEvent( CORE_URL, (uintptr_t)pURL );
		}
		else
		{
			delete pURL;
		}
		return true;
	}
	delete pURL;

	return false;
}

bool CShareazaApp::OpenDownload(const wchar_t* lpszFileName, bool bDoIt)
{
	if ( ! bDoIt )
		return true;

	std::wstring strFileName = lpszFileName;

	const std::wstring strSDName = RazaPathFindFileName( strFileName.c_str() );

	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	// Check for already loaded file
	if ( Downloads.FindBySDName( strSDName ) == nullptr )
	{
		// Load a new one
		if ( CDownload* pDownload = Downloads.Load( lpszFileName ) )
		{
			// Save download to Incomplete folder
			pDownload->m_sPath = Settings.Downloads.IncompletePath + L"\\" + strSDName;
			if ( pDownload->Save( true ) )
			{
				// Rename old file
				{ uv_fs_t oFs87 = {}; uv_fs_rename( nullptr, &oFs87, RazaUtf16ToUtf8( ( strFileName ).c_str() ).c_str(), RazaUtf16ToUtf8( ( strFileName + L".sav" ).c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs87 ); }

			}
		}
	}

	return true;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp resources

void CShareazaApp::InitResources()
{
	// Get .exe-file name and version (single source shared by both platforms).
	m_strBinaryPath = RazaGetModuleFileName();
	m_nVersion[0] = 2;
	m_nVersion[1] = 7;
	m_nVersion[2] = 10;
	m_nVersion[3] = 6;

	m_sVersion = std::format( L"{}.{}.{}.{}", 
		m_nVersion[0],  m_nVersion[1], 
		m_nVersion[2],  m_nVersion[3]  );

	m_sVersionLong = m_sVersion +
#ifdef _DEBUG
		( sizeof( void* ) == 8 ? L" Debug 64-bit" : L" Debug 32-bit" )
#else
		( sizeof( void* ) == 8 ? L" Release 64-bit" : L" Release 32-bit" )
#endif
#ifdef LAN_MODE
		L" LAN"
#endif
		+ L" (commit " STRINGIZE(__REVISION__) L" of " STRINGIZE(__REVISION_DATE__) L")";

	m_sSmartAgent = L"iShareaza";
	m_sSmartAgent += L" ";
	m_sSmartAgent += m_sVersion;

	m_pBTVersion[ 0 ] = BT_ID1;
	m_pBTVersion[ 1 ] = BT_ID2;
	m_pBTVersion[ 2 ] = (uint8_t)m_nVersion[ 0 ];
	m_pBTVersion[ 3 ] = (uint8_t)m_nVersion[ 1 ];

	// 深度去 GUI 阶段 3：单实例 IPC 已改为受当前用户 ACL 保护的命名管道，
	// 不再需要 ChangeWindowMessageFilter 放行低完整性进程的 WM_COPYDATA/WM_CLOSE。

	srand( uv_hrtime() );
}

/////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////
// CShareazaApp main loop (deep de-GUI: event-driven, no window/message pump)

int32_t CShareazaApp::Run()
{
	// 深度去 GUI 阶段 4：无窗口、无消息泵。主线程只等待唤醒事件，
	// 处理内部任务（HostCache 去抖、命名管道 IPC 命令）与优雅退出信号。
	while ( ! IsShutdownRequested() )
	{
		{
			std::unique_lock< std::mutex > oLock( m_oMainWakeupMutex );
			m_oMainWakeupCond.wait( oLock, [ this ] { return m_bMainWakeup || IsShutdownRequested(); } );
			m_bMainWakeup = false;
		}
		if ( IsShutdownRequested() )
			break;
		DrainMainTasks();
	}

	return ExitInstance();
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp message

void CShareazaApp::ShowStartupText()
{
	std::wstring strBody;
	strBody = L"!Welcome to Shareaza (version) !\n.\nShareaza is completely free software.\nPlease use it responsibly and respect intellectual property law.\n.";

	const std::wstring sPlaceholder = L"(version)";
	const std::wstring sVersion = theApp.m_sVersion;
	for ( size_t rpos = 0; ( rpos = strBody.find( sPlaceholder, rpos ) ) != std::wstring::npos; )
	{
		strBody.replace( rpos, sPlaceholder.size(), sVersion );
		rpos += sVersion.size();
	}

	for ( strBody += '\n' ; strBody.length() ; )
	{
		std::wstring strLine = strBody.substr( 0, strBody.find_first_of( L"\r\n" ) );
		strBody = strBody.substr( std::min( size_t(  strLine.length() + 1  ), strBody.size() ) );

		strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
		strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( strLine.empty() ) continue;

		if ( strLine == L"." ) strLine.clear();

		if ( RazaStrNICmp( strLine.c_str(), L"!", 1 ) == 0 )
			wprintf( L"%s\n", strLine.c_str() + 1 );
	}


}

void CShareazaApp::SplashAbort()
{
}

void CShareazaApp::SplashStep(const wchar_t* pszMessage, int32_t /*nMax*/, bool /*bClosing*/)
{
	#ifndef NDEBUG
	fprintf( stderr, "Step: %s\n", pszMessage ? pszMessage : L"Done" );
	#else
	;
	#endif
}

std::wstring GetErrorString(uint32_t dwError)
{
	const char* pszText = uv_strerror( uv_translate_sys_error( static_cast< int >( dwError ) ) );
	return pszText ? RazaUtf8ToUtf16( pszText ) : std::wstring();
}

/////////////////////////////////////////////////////////////////////////////
// String functions

bool LoadSourcesString(std::wstring& str, uint32_t num, bool bFraction)
{
	if ( bFraction )
		str = L"sources";
	else if ( num == 0 )
		str = L"(No Sources)";
	else if ( num == 1 )
		str = L"source";
	else
		str = L"sources";
	return true;
}

/////////////////////////////////////////////////////////////////////////////
// Time Management Functions (C-runtime)

uint32_t TimeFromString(const wchar_t* pszTime)
{
	// 2002-04-30T08:30Z

	if ( wcslen( pszTime ) != 17 ) return 0;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return 0;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return 0;

	const wchar_t* psz;
	int32_t nTemp;

	tm pTime = {};

	if ( std::swscanf( pszTime, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_year = nTemp - 1900;
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_mon = nTemp - 1;
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_mday = nTemp;
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_hour = nTemp;
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_min = nTemp;

	time_t tGMT = mktime( &pTime ), tSub;
	tm pGM = {};
	if ( tGMT == -1 ||
		RazaGmtime( &pGM, &tGMT ) != 0 ||
		( tSub = mktime( &pGM ) ) == -1 )
	{
		return 0;
	}

	return uint32_t( 2 * tGMT - tSub );
}

std::wstring TimeToString(time_t tVal)
{
	tm time = {};
	std::wstring str;
	if ( RazaGmtime( &time, &tVal ) == 0 )
	{
		str = std::format( L"{:04}-{:02}-{:02}T{:02}:{:02}Z", 
			time.tm_year + 1900,  time.tm_mon + 1,  time.tm_mday, 
			time.tm_hour,  time.tm_min  );
	}
	return str;
}

/////////////////////////////////////////////////////////////////////////////
// Time Management Functions (std::chrono::system_clock::time_point)

bool TimeFromString(const wchar_t* pszTime, std::chrono::system_clock::time_point* pTime)
{
	// 2002-04-30T08:30Z

	if ( wcslen( pszTime ) != 17 ) return false;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return false;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return false;

	const wchar_t* psz;
	int32_t nTemp;

	std::tm pOut = {};

	if ( std::swscanf( pszTime, L"%i", &nTemp ) != 1 ) return false;
	pOut.tm_year = int( nTemp ) - 1900;
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return false;
	pOut.tm_mon = int( nTemp ) - 1;
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return false;
	pOut.tm_mday = int( nTemp );
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return false;
	pOut.tm_hour = int( nTemp );
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( std::swscanf( psz, L"%i", &nTemp ) != 1 ) return false;
	pOut.tm_min = int( nTemp );

	const std::time_t tVal = RazaMkGmTime( &pOut );
	if ( tVal == static_cast< std::time_t >( -1 ) ) return false;
	*pTime = std::chrono::system_clock::from_time_t( tVal );
	return true;
}

std::wstring	TimeToString(std::chrono::system_clock::time_point* pTime)
{
	std::wstring str;
	if ( ! pTime ) return str;
	const std::time_t tVal = std::chrono::system_clock::to_time_t( *pTime );
	std::tm pOut = {};
	if ( RazaGmtime( &pOut, &tVal ) != 0 ) return str;

	str = std::format( L"{:04}-{:02}-{:02}T{:02}:{:02}Z",
		pOut.tm_year + 1900,  pOut.tm_mon + 1,  pOut.tm_mday,
		pOut.tm_hour,  pOut.tm_min  );

	return str;
}

std::wstring CShareazaApp::GetAppDataFolder() const
{
	return GetShareazaAppDataPath();
}

void CShareazaApp::OnRename(const wchar_t* pszSource, const wchar_t* pszTarget)
{
	LibraryBuilder.Remove( pszSource );

	Uploads.OnRename( pszSource, pszTarget );

	Downloads.OnRename( pszSource, pszTarget );
}

std::wstring SafeFilename(std::wstring strName, bool bPath)
{
	// Restore spaces
	/* Replace */ for ( size_t rpos = 0; ( rpos = strName.find(  L"%20", rpos ) ) != std::wstring::npos; ) { strName.replace( rpos, wcslen(  L"%20" ),  L" "  ); rpos += wcslen(  L" "  ); };

	// Replace incompatible symbols
	for ( ;; )
	{
		int32_t nChar = strName.find_first_of( bPath ? L"/:*?\"<>|" : L"\\/:*?\"<>|" );

		if ( nChar == -1 )
			break;

		strName[  nChar ] =  L'_' ;
	}

	// Path length not limited since "\\?\" prefix used everywhere

	return strName;
}

bool CreateDirectory(const wchar_t* szPath)
{
	if ( ! szPath || ! szPath[ 0 ] )
	{
		errno = static_cast< int >( static_cast< uint32_t >( UV_EINVAL ) );
		return false;
	}
	{
		uv_fs_t oStat = {};
		const int nStat = uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( szPath ).c_str(), nullptr );
		const bool bDir = ( nStat == 0 ) && ( ( oStat.statbuf.st_mode & 0x4000 ) != 0 );
		uv_fs_req_cleanup( &oStat );
		if ( bDir ) return true;
	}
	int nResult = 0;
	{
		const std::string sUtf8 = RazaUtf16ToUtf8( szPath );
		std::string sCur;
		for ( size_t i = 0 ; i < sUtf8.size() ; ++i )
		{
			const char c = sUtf8[ i ];
			if ( c == '/' || c == '\\' )
			{
				if ( ! sCur.empty() )
				{
					uv_fs_t oReq = {};
					const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), 0755, nullptr );
					uv_fs_req_cleanup( &oReq );
					if ( nRes < 0 && nRes != -UV_EEXIST ) { nResult = nRes; break; }
				}
			}
			sCur.push_back( c );
		}
		if ( nResult == 0 && ! sCur.empty() )
		{
			uv_fs_t oReq = {};
			const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), 0755, nullptr );
			uv_fs_req_cleanup( &oReq );
			if ( nRes < 0 && nRes != -UV_EEXIST ) nResult = nRes;
		}
	}
	if ( nResult < 0 ) errno = static_cast< int >( static_cast< uint32_t >( -nResult ) );
	return nResult == 0 ? true : false;
}

bool DeleteFileEx(const wchar_t* szFileName, bool bShared, bool bToRecycleBin, bool bEnableDelayed)
{
	( void )bToRecycleBin;
	if ( ! szFileName || ! szFileName[ 0 ] ) return false;
	if ( bShared ) theApp.OnRename( szFileName, nullptr );
	{
		uv_fs_t oStat = {};
		const int nStat = uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( szFileName ).c_str(), nullptr );
		const bool bDir = ( nStat == 0 ) && ( ( oStat.statbuf.st_mode & 0x4000 ) != 0 );
		uv_fs_req_cleanup( &oStat );
		if ( nStat < 0 ) return true;
		if ( bDir ) return false;
	}
	uv_fs_t oFsM7 = {}; const int nResM7 = ( szFileName != nullptr ) ? uv_fs_unlink( nullptr, &oFsM7, RazaUtf16ToUtf8( szFileName ).c_str(), nullptr ) : -1; uv_fs_req_cleanup( &oFsM7 ); if ( nResM7 != 0 )
	{
		if ( bEnableDelayed )
		{
			const std::wstring sJob = std::format( L"{}{}", bShared, bToRecycleBin );
			theApp.WriteProfileString( L"Delete", szFileName, sJob.c_str() );
		}
		return false;
	}
	theApp.WriteProfileString( L"Delete", szFileName, nullptr );
	return true;
}

void PurgeDeletes()
{
	std::list< std::wstring > pNames;
	CRegistry::GetValueNames( L"Delete", pNames );

	for ( const std::wstring& strPath : pNames )
	{
		std::wstring strMode = theApp.GetProfileString( L"Delete", strPath.c_str() );
		bool bShared = ( strMode.length() > 0 ) && ( strMode[ 0 ] == L'1' );
		bool bToRecycleBin = ( strMode.length() > 1 ) && ( strMode[ 1 ] == L'1' );
		if ( DeleteFileEx( strPath.c_str(), bShared, bToRecycleBin, true ) )
			theApp.WriteProfileString( L"Delete", strPath.c_str(), nullptr );
	}
}

const HttpResponse& HttpPageResponse(HttpPage nPage)
{
	static const HttpResponse pPages[] =
	{
		{ L"HTTP/1.1 200 OK\r\n",                           L"" },
		{ L"HTTP/1.1 404 File Not Found\r\n",                L"The requested object could not be found.\r\n" },
		{ L"HTTP/1.1 404 URN Mismatch\r\n",                  L"The requested object does not match its URN.\r\n" },
		{ L"HTTP/1.1 503 Busy\r\n",                          L"The server is busy. Please try again later.\r\n" },
		{ L"HTTP/1.1 416 Requested Range Unavailable\r\n",   L"The requested range is unavailable.\r\n" },
		{ L"HTTP/1.1 503 Service Unavailable\r\n",           L"The network is currently disabled.\r\n" }
	};
	return pPages[ nPage ];
}

bool MarkFileAsDownload(const std::wstring& sFilename)
{
#if ! RAZA_HAS_ADS
	// Alternate data streams are a filesystem capability, not an OS API choice.
	( void )sFilename;
	return false;
#endif
	bool bSuccess = false;

	if ( Settings.Library.MarkFileAsDownload )
	{
		uv_fs_t oOrigStat = {};
		const int nOrigStat = uv_fs_stat( nullptr, &oOrigStat, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), nullptr );
		const bool bWasReadonly = ( nOrigStat == 0 ) && ( ( oOrigStat.statbuf.st_mode & 0x0100 ) == 0 );
		uv_fs_req_cleanup( &oOrigStat );
		if ( bWasReadonly )
		{
			uv_fs_t oChmod = {};
			uv_fs_chmod( nullptr, &oChmod, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), 0644, nullptr );
			uv_fs_req_cleanup( &oChmod );
		}

		const std::wstring sStream = sFilename + L":Zone.Identifier";
		uv_file hStream;
		{ uv_fs_t oFs88 = {}; hStream = uv_fs_open( nullptr, &oFs88, RazaUtf16ToUtf8( sStream.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs88 ); }
		{ uv_fs_t oFs89 = {}; if ( (hStream) >= 0 ) { uv_fs_close( nullptr, &oFs89, hStream, nullptr ); uv_fs_req_cleanup( &oFs89 ); } }

		if ( hStream == -1 )
		{
			uv_file hFile;
			{ uv_fs_t oFs90 = {}; hFile = uv_fs_open( nullptr, &oFs90, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), UV_FS_O_RDWR | UV_FS_O_CREAT, 0644, nullptr ); uv_fs_req_cleanup( &oFs90 ); }
			if ( hFile != -1 )
			{
				{ uv_fs_t oFs91 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs91, hFile, nullptr ); uv_fs_req_cleanup( &oFs91 ); } }
				{ uv_fs_t oFs92 = {}; hStream = uv_fs_open( nullptr, &oFs92, RazaUtf16ToUtf8( sStream.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs92 ); }
			}
		}

		if ( hStream != -1 )
		{
			const char szZone[] = "[ZoneTransfer]\r\nZoneID=3\r\n";
			int64_t nZoneWritten = 0;
			{ uv_fs_t oFsM8 = {}; uv_buf_t oBufM8 = uv_buf_init( const_cast< char* >( szZone ), static_cast< unsigned int >( sizeof( szZone ) - 1 ) ); nZoneWritten = ( (hStream) < 0 ) ? -1 : uv_fs_write( nullptr, &oFsM8, hStream, &oBufM8, 1, 0, nullptr ); uv_fs_req_cleanup( &oFsM8 ); }
			bSuccess = ( nZoneWritten == static_cast< int64_t >( sizeof( szZone ) - 1 ) );
			{ uv_fs_t oFs93 = {}; if ( (hStream) >= 0 ) { uv_fs_close( nullptr, &oFs93, hStream, nullptr ); uv_fs_req_cleanup( &oFs93 ); } }
		}
		else
			#ifndef NDEBUG
			fprintf( stderr, "MarkFileAsDownload() : open ADS error %d\n", static_cast< uint32_t >( errno ) );
			#else
			;
			#endif

		if ( bWasReadonly )
		{
			uv_fs_t oChmod = {};
			uv_fs_chmod( nullptr, &oChmod, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), 0444, nullptr );
			uv_fs_req_cleanup( &oChmod );
		}
	}
	return bSuccess;
}

bool LoadGUID(const std::wstring& sFilename, Hashes::Guid& oGUID)
{
#if ! RAZA_HAS_ADS
	( void )sFilename; ( void )oGUID;
	return false;
#endif
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		uv_file hFile;
		{ uv_fs_t oFs94 = {}; hFile = uv_fs_open( nullptr, &oFs94, RazaUtf16ToUtf8( ( sFilename + L":Shareaza.GUID" ).c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs94 ); }
		if ( hFile != -1 )
		{
			Hashes::Guid oTmpGUID;
			int64_t nGuidRead = 0;
			{ uv_fs_t oFsM9 = {}; uv_buf_t oBufM9 = uv_buf_init( reinterpret_cast< char* >( &*oTmpGUID.begin() ), static_cast< unsigned int >( oTmpGUID.byteCount ) ); nGuidRead = ( (hFile) < 0 ) ? -1 : uv_fs_read( nullptr, &oFsM9, hFile, &oBufM9, 1, 0, nullptr ); uv_fs_req_cleanup( &oFsM9 ); }
			bSuccess = ( nGuidRead == static_cast< int64_t >( oTmpGUID.byteCount ) );
			if ( bSuccess )
			{
				oTmpGUID.validate();
				oGUID = oTmpGUID;
			}
			{ uv_fs_t oFs95 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs95, hFile, nullptr ); uv_fs_req_cleanup( &oFs95 ); } }
		}
	}
	return bSuccess;
}

bool SaveGUID(const std::wstring& sFilename, const Hashes::Guid& oGUID)
{
#if ! RAZA_HAS_ADS
	( void )sFilename; ( void )oGUID;
	return false;
#endif
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		Hashes::Guid oCurrentGUID;
		if ( LoadGUID( sFilename, oCurrentGUID ) && oCurrentGUID == oGUID )
			return true;

		uv_fs_t oOrigStat = {};
		const int nOrigStat = uv_fs_stat( nullptr, &oOrigStat, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), nullptr );
		const bool bWasReadonly = ( nOrigStat == 0 ) && ( ( oOrigStat.statbuf.st_mode & 0x0100 ) == 0 );
		uv_fs_req_cleanup( &oOrigStat );
		if ( bWasReadonly )
		{
			uv_fs_t oChmod = {};
			uv_fs_chmod( nullptr, &oChmod, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), 0644, nullptr );
			uv_fs_req_cleanup( &oChmod );
		}

		const std::wstring sStream = sFilename + L":Shareaza.GUID";
		uv_file hStream;
		{ uv_fs_t oFs96 = {}; hStream = uv_fs_open( nullptr, &oFs96, RazaUtf16ToUtf8( sStream.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs96 ); }
		{ uv_fs_t oFs97 = {}; if ( (hStream) >= 0 ) { uv_fs_close( nullptr, &oFs97, hStream, nullptr ); uv_fs_req_cleanup( &oFs97 ); } }

		if ( hStream == -1 )
		{
			uv_file hFile;
			{ uv_fs_t oFs98 = {}; hFile = uv_fs_open( nullptr, &oFs98, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), UV_FS_O_RDWR | UV_FS_O_CREAT, 0644, nullptr ); uv_fs_req_cleanup( &oFs98 ); }
			if ( hFile != -1 )
			{
				{ uv_fs_t oFs99 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs99, hFile, nullptr ); uv_fs_req_cleanup( &oFs99 ); } }
				{ uv_fs_t oFs100 = {}; hStream = uv_fs_open( nullptr, &oFs100, RazaUtf16ToUtf8( sStream.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs100 ); }
			}
		}

		if ( hStream != -1 )
		{
			int64_t nGuidWritten = 0;
			{ uv_fs_t oFsM10 = {}; uv_buf_t oBufM10 = uv_buf_init( const_cast< char* >( reinterpret_cast< const char* >( &*oGUID.begin() ) ), static_cast< unsigned int >( oGUID.byteCount ) ); nGuidWritten = ( (hStream) < 0 ) ? -1 : uv_fs_write( nullptr, &oFsM10, hStream, &oBufM10, 1, 0, nullptr ); uv_fs_req_cleanup( &oFsM10 ); }
			bSuccess = ( nGuidWritten == static_cast< int64_t >( oGUID.byteCount ) );
			{ uv_fs_t oFs101 = {}; if ( (hStream) >= 0 ) { uv_fs_close( nullptr, &oFs101, hStream, nullptr ); uv_fs_req_cleanup( &oFs101 ); } }
		}

		if ( bWasReadonly )
		{
			uv_fs_t oChmod = {};
			uv_fs_chmod( nullptr, &oChmod, RazaUtf16ToUtf8( sFilename.c_str() ).c_str(), 0444, nullptr );
			uv_fs_req_cleanup( &oChmod );
		}
	}
	return bSuccess;
}

void CShareazaApp::SignalMainThread()
{
	{
		std::lock_guard< std::mutex > oLock( m_oMainWakeupMutex );
		m_bMainWakeup = true;
	}
	m_oMainWakeupCond.notify_one();
}

void CShareazaApp::RequestShutdown()
{
	m_bShutdownRequested.store( true );
	m_bClosing = true;
	SignalMainThread();
}

void CShareazaApp::ScheduleSanityCheck()
{
	// 多次触发合并为一次，等价于原 WM_SANITY_CHECK 队列去抖
	m_bSanityRequested.store( true );
	SignalMainThread();
}

void CShareazaApp::DrainMainTasks()
{
	if ( m_bSanityRequested.exchange( false ) )
		HostCache.SanityCheck();

	// 线程安全地取出命名管道 IPC 命令，在主线程执行以复用原有锁顺序
	uint32_t nCmd = 0;
	std::wstring sPayload;
	while ( HeadlessIPCPop( nCmd, sPayload ) )
	{
		switch ( nCmd )
		{
		case IPC_ADDDOWNLOAD:
		{
			const size_t nPos = sPayload.find( L'\0' );
			if ( nPos != std::wstring::npos )
			{
				const std::wstring strURL = sPayload.substr( 0, nPos );
				const std::wstring strDest = ( nPos + 1 < sPayload.size() ) ?
					std::wstring( sPayload.c_str() + nPos + 1 ) : std::wstring();
				AddDownloadString( strURL, strDest );
			}
			break;
		}
		case IPC_OPEN:
			Open( sPayload.c_str(), true );
			break;
		case IPC_SCHEDULER:
			CScheduler::Execute( sPayload );
			break;
		}
	}
}

void CShareazaApp::OnNowUploading(const std::wstring& sPath)
{
	if ( sPath.empty() )
		return;

	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );
	if ( CLibraryFile* pFile = LibraryMaps.LookupFileByPath( sPath.c_str() ) )
	{
		pFile->m_nUploadsToday++;
		pFile->m_nUploadsTotal++;
	}
}

void CShareazaApp::HandleURL(CShareazaURL* pURL)
{
	// 无界面：原 CURLActionDlg 对话框已移除，直接执行 URL 的默认动作（下载 / 搜索等）。
	if ( pURL != nullptr )
	{
		AddParsedDownload( pURL, nullptr );
		delete pURL;
	}
}

void CShareazaApp::HandleTorrent(const std::wstring& sPath)
{
}

void CShareazaApp::HandleImport(const std::wstring& sPath)
{
	HostCache.Import( sPath.c_str() );
}

bool PostCoreEvent(CoreEvent eEvent, uintptr_t wParam, uintptr_t lParam)
{
	switch ( eEvent )
	{
	case CORE_SHUTDOWN:
		theApp.RequestShutdown();
		return true;

	case CORE_SANITY_CHECK:
		theApp.ScheduleSanityCheck();
		return true;

	case CORE_NOW_UPLOADING:
	{
		std::wstring* pFilename = (std::wstring*)lParam;
		if ( pFilename )
		{
			theApp.OnNowUploading( *pFilename );
			delete pFilename;
		}
		return true;
	}

	case CORE_URL:
		theApp.HandleURL( (CShareazaURL*)wParam );
		return true;

	case CORE_TORRENT:
	case CORE_IMPORT:
	{
		wchar_t* pszPath = (wchar_t*)wParam;
		if ( pszPath )
		{
			std::wstring strPath( pszPath );
			delete [] pszPath;
			if ( eEvent == CORE_TORRENT )
				theApp.HandleTorrent( strPath );
			else
				theApp.HandleImport( strPath );
		}
		return true;
	}
	}
	return false;
}

uint64_t GetRandomNum(uint64_t min, uint64_t max)
{
	uint64_t nRandom = 0;
	if ( RAND_bytes( (unsigned char*)&nRandom, sizeof( nRandom ) ) == 1 )
		return (uint64_t)( (double)nRandom * ( (double)max - (double)min + 1 ) / ( (double)UINT64_MAX + 1 ) + min );

	// Fallback to non-secure method
	return (uint64_t)( (double)rand() * ( (double)max - (double)min + 1 ) / ( (double)RAND_MAX + 1 ) + min );
}

/////////////////////////////////////////////////////////////////////////////
// Headless URL handling and AddDownload API
// 原 MFC 版 WM_URL 由 CURLActionDlg 弹窗询问用户“下载/搜索/打开”；无界面版直接执行默认动作。

static bool PrepareTargetFolder(std::wstring& strDir)
{
	if ( strDir.empty() ) return false;
	if ( RazaPathIsDirectory( strDir.c_str() ) ) return true;
	const std::string sUtf8 = RazaUtf16ToUtf8( strDir.c_str() );
	std::string sCur;
	int nResult = 0;
	for ( size_t i = 0 ; i < sUtf8.size() ; ++i )
	{
		const char c = sUtf8[ i ];
		if ( c == '/' || c == '\\' )
		{
			if ( ! sCur.empty() )
			{
				uv_fs_t oReq = {};
				const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), 0755, nullptr );
				uv_fs_req_cleanup( &oReq );
				if ( nRes < 0 && nRes != -UV_EEXIST ) { nResult = nRes; break; }
			}
		}
		sCur.push_back( c );
	}
	if ( nResult == 0 && ! sCur.empty() )
	{
		uv_fs_t oReq = {};
		const int nRes = uv_fs_mkdir( nullptr, &oReq, sCur.c_str(), 0755, nullptr );
		uv_fs_req_cleanup( &oReq );
		if ( nRes < 0 && nRes != -UV_EEXIST ) nResult = nRes;
	}
	return nResult == 0;
}

static bool AddParsedDownload(CShareazaURL* pURL, const wchar_t* pszDestDir)
{
	if ( pURL == nullptr )
		return false;

	switch ( pURL->m_nAction )
	{
	case CShareazaURL::uriDownload:
	case CShareazaURL::uriSource:
		{
			std::wstring strTarget;
			if ( pszDestDir != nullptr && *pszDestDir != 0 )
			{
				strTarget = pszDestDir;
				if ( ! PrepareTargetFolder( strTarget ) )
				{
					strTarget.clear();
				}
			}

			if ( ! Network.IsWellConnected() )
				Network.Connect( true );

			CDownload* pDownload = Downloads.Add( *pURL, true,
				strTarget.empty() ? nullptr : strTarget.c_str() );
			if ( pDownload == nullptr )
			{
				return false;
			}

			wprintf( L"AddDownload: \"%s\"\n", pDownload->GetDisplayName().c_str() );
			return true;
		}

	case CShareazaURL::uriSearch:
		{
			CQuerySearchPtr pQuery = pURL->ToQuery();
			if ( ! pQuery )
				return false;

			CSearchPtr pSearch = new CManagedSearch( pQuery );
			if ( ! pSearch )
				return false;

			pSearch->Start();
			return true;
		}

	case CShareazaURL::uriDiscovery:
		DiscoveryServices.Add( pURL->m_sURL.c_str(), (CDiscoveryService::Type)(int32_t)pURL->m_nSize, pURL->m_nProtocol );
		return true;

	case CShareazaURL::uriHost:
		Network.ConnectTo( pURL->m_sName.c_str(), pURL->m_nPort, pURL->m_nProtocol );
		return true;

	default:
		break;
	}

	return false;
}

static bool AddDownloadString(const std::wstring& strURL, const std::wstring& strDestDir)
{
	if ( strURL.empty() )
		return false;

	CShareazaURL* pURL = new CShareazaURL();
	if ( ! pURL->Parse( strURL.c_str() ) )
	{
		delete pURL;
		return false;
	}

	const bool bResult = AddParsedDownload( pURL, strDestDir.empty() ? nullptr : strDestDir.c_str() );
	delete pURL;
	return bResult;
}

static std::wstring NativeStringFromAnsiOrUtf8(const char* pszText)
{
	std::wstring strResult;
	if ( pszText == nullptr || *pszText == 0 )
		return strResult;

	const int32_t nLength = static_cast< int32_t >( strlen( pszText ) );
	strResult = RazaUtf8ToUtf16( pszText, nLength, true );
	if ( strResult.empty() )
		strResult = RazaUtf8ToUtf16( pszText, nLength, false );
	return strResult;
}

extern "C" bool AddDownload(const char* url, const char* destdir)
{
	if ( url == nullptr || *url == 0 )
		return false;

	const std::wstring strURL = NativeStringFromAnsiOrUtf8( url );
	if ( strURL.empty() )
		return false;

	const std::wstring strDestDir = NativeStringFromAnsiOrUtf8( destdir );
	return AddDownloadString( strURL, strDestDir );
}

/////////////////////////////////////////////////////////////////////////////
// MFC 移除 phase 0：进程入口
// 原由 MFC 静态库的 AfxWinMain 提供（依赖 CWinApp 继承和 CRuntimeClass 链表）。
// CShareazaApp 不再继承 CWinApp 后，需要自己提供入口。
//
// 调用序列：InitInstance() → Run()（内部自己会在 WM_QUIT 时调 ExitInstance）

static void RazaSignalHandler(int /*nSignal*/)
{
	theApp.RequestShutdown();
}

int main(int32_t argc, char** argv)
{
	std::vector< std::wstring > oWideArgs;
	oWideArgs.reserve( argc );
	for ( int32_t i = 0; i < argc; ++i )
		oWideArgs.push_back( RazaUtf8ToUtf16( argv[ i ] ) );
	std::vector< wchar_t* > oArgvPtrs;
	oArgvPtrs.reserve( argc );
	for ( std::wstring& sArg : oWideArgs )
		oArgvPtrs.push_back( const_cast< wchar_t* >( sArg.c_str() ) );
	g_nArgc = argc;
	g_pArgv = oArgvPtrs.data();
	setvbuf( stdout, nullptr, _IONBF, 0 );	// 无缓冲日志：便于无界面模式下实时查看状态
	std::signal( SIGINT, RazaSignalHandler );
	std::signal( SIGTERM, RazaSignalHandler );

	const int32_t nResult = theApp.InitInstance() ? theApp.Run() : theApp.ExitInstance();

	// 所有持久化已在 ExitInstance 完成。跳过 CRT 全局析构：
	// 后台线程超时结束时可能遗留 std::mutex 锁，全局对象析构会与之死锁，
	// 使无界面进程在退出后仍挂起直至门禁强杀。资源由 OS 直接回收。
	std::_Exit( nResult );
}
