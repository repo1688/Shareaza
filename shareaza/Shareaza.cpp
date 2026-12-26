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
static BOOL AddParsedDownload(CShareazaURL* pURL, const wchar_t* pszDestDir);
static BOOL AddDownloadString(const std::wstring& strURL, const std::wstring& strDestDir);

/////////////////////////////////////////////////////////////////////////////
// CRazaCommandLineInfo（MFC CCommandLineInfo 的最小等价实现，语义见 Shareaza.h）

CRazaCommandLineInfo::CRazaCommandLineInfo()
	: m_bShowSplash		( TRUE )
	, m_bRunEmbedded	( FALSE )
	, m_bRunAutomated	( FALSE )
{
	m_nShellCommand = FileNew;
}

void CRazaCommandLineInfo::ParseParam(const wchar_t* pszParam, BOOL bFlag, BOOL bLast)
{
	// MFC 的 CCommandLineInfo::ParseParam(NULL, FALSE, TRUE) 只触发 ParseLast，
	// 不会把 NULL 当作 C 字符串使用；这里必须保留该契约。
	if ( pszParam == NULL )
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
	if ( lstrcmpA( pszParam, "pt" ) == 0 )
		m_nShellCommand = FilePrintTo;
	else if ( lstrcmpA( pszParam, "p" ) == 0 )
		m_nShellCommand = FilePrint;
	else if ( _strnicmp( pszParam, "RestartByRestartManager", 23 ) == 0 )
	{
		std::wstring strParam( WideFromAscii( pszParam ) );
		if ( strParam.length() == 23 + 36 )
		{
			m_nShellCommand = RestartByRestartManager;
		}
	}
	else if ( lstrcmpA( pszParam, "ddenoshow" ) == 0 )
		m_nShellCommand = FileDDENoShow;
	else if ( lstrcmpA( pszParam, "dde" ) == 0 )
		m_nShellCommand = FileDDE;
	else if ( _stricmp( pszParam, "Embedding" ) == 0 )
	{
		m_bRunEmbedded = TRUE;
		m_bShowSplash = FALSE;
	}
	else if ( _stricmp( pszParam, "Automation" ) == 0 )
	{
		m_bRunAutomated = TRUE;
		m_bShowSplash = FALSE;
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

void CRazaCommandLineInfo::ParseLast(BOOL bLast)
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
	: m_bNoSplash		( FALSE )
	, m_bHelp			( FALSE )
	, m_bWait			( FALSE )
{
}

void CShareazaCommandLineInfo::ParseParam(const wchar_t* pszParam, BOOL bFlag, BOOL bLast)
{
	if ( bFlag )
	{
		if ( ! _tcsicmp( pszParam, L"tray" ) )
		{
			m_bNoSplash = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"nosplash" ) )
		{
			m_bNoSplash = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"nowarn" ) )
		{
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"?" ) )
		{
			m_bHelp = TRUE;
			return;
		}
		else if ( ! _tcsncicmp( pszParam, L"task", 4 ) )
		{
			m_sTask = pszParam + 4;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"wait" ) )
		{
			m_bWait = TRUE;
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
OSVERSIONINFOEX		Windows = { sizeof( OSVERSIONINFOEX ) };
SYSTEM_INFO			System = {};

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp construction

CShareazaApp::CShareazaApp()
	:	m_pMutex				( NULL )
	,	m_bInteractive			( false )
	,	m_bLive					( false )
	,	m_bClosing				( false )
	,	m_bIsVistaOrNewer		( false )
	,	m_bLimitedConnections	( false )
	,	m_hCryptProv			( NULL )
	,	m_pRegisterApplicationRestart( NULL )
	,	m_hMainWakeup								( NULL )
	,	m_bShutdownRequested						( false )
	,	m_bSanityRequested							( false )

{
	m_hMainWakeup = CreateEvent( NULL, TRUE, FALSE, NULL );
	// Determine the version of Windows
	OSVERSIONINFOEX osvi = { sizeof( osvi ) };
	const uint64_t dwlMajorMinorPack = VerSetConditionMask( VerSetConditionMask( VerSetConditionMask( 0, VER_MAJORVERSION, VER_GREATER_EQUAL ),
		VER_MINORVERSION, VER_GREATER_EQUAL ), VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL );

	// Windows Vista
	osvi.dwMajorVersion = 6;
	osvi.dwMinorVersion = 0;
	m_bIsVistaOrNewer = VerifyVersionInfo( &osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlMajorMinorPack ) != FALSE;

	// Half-Open limit from Windows XP SP2 to Windows Vista SP1
	bool bCanBeRegistryPatched = false;
	osvi.dwMajorVersion = 5;
	osvi.dwMinorVersion = 1;
	osvi.wServicePackMajor = 2;
	if ( VerifyVersionInfo( &osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlMajorMinorPack ) )
	{
		// >= Windows XP SP2
		osvi.dwMajorVersion = 6;
		osvi.dwMinorVersion = 0;
		osvi.wServicePackMajor = 2;
		if ( VerifyVersionInfo( &osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlMajorMinorPack ) )
			// >= Windows Vista SP2
			bCanBeRegistryPatched = true;
		else
			// < Windows Vista SP2
			m_bLimitedConnections = true;
	}
	// No limit on Windows Server
	osvi.wProductType = VER_NT_WORKSTATION;
	if ( ! VerifyVersionInfo( &osvi, VER_PRODUCT_TYPE, VerSetConditionMask( 0, VER_PRODUCT_TYPE, VER_EQUAL ) ) )
	{
		m_bLimitedConnections = false;
	}
	// 不再读取 HKLM 注册表判断连接数限制，统一使用系统版本默认判断
	(void)bCanBeRegistryPatched;

	GetSystemInfo( (SYSTEM_INFO*)&System );

	ZeroMemory( m_nVersion, sizeof( m_nVersion ) );
	ZeroMemory( m_pBTVersion, sizeof( m_pBTVersion ) );

}

CShareazaApp::~CShareazaApp()
{
	if ( m_pMutex != NULL )
	{
		CloseHandle( m_pMutex );
	}
}


BOOL CShareazaApp::InitInstance()
{
	// libuv 事件循环底座：供 DNS 解析、传输事件与定时器使用
	if ( ! UVLoop.Start() )
		wprintf( L"WARNING: Failed to start libuv event loop.\n" );

	// MFC 移除 phase 0：不再调 CWinApp 基类。SetRegistryKey() 改自己实现（见 InitResources 底部）。
	// CWinApp::InitInstance();

	// MFC 移除 phase 0：SetRegistryKey 是 CWinApp 成员，自己实现。
	// 下面在 InitResources() 之后自己调 _tWinRegCreate(HKEY_CURRENT_USER, ...)

	InitResources();			// Loads theApp settings.
	Settings.Load();			// Loads settings. Depends on InitResources().

	if ( ! ParseCommandLine() )
		return FALSE;

	// MFC 移除 phase 0：MRU/Shell open 是 UI 功能，headless 不需要。

	if ( m_cmdInfo.m_bHelp )
	{
		MsgBox( IDS_COMMANDLINE, MB_ICONINFORMATION | MB_OK );
		return FALSE;
	}

	if ( m_pRegisterApplicationRestart )
		m_pRegisterApplicationRestart( L"-nowarn", 0 );

	ShowStartupText();

#if ! RELEASE_BUILD
#endif // RELEASE_BUILD

	m_bInteractive = true;

	SplashStep( L"Network", ( ( m_cmdInfo.m_bNoSplash || ! m_cmdInfo.m_bShowSplash ) ? 0 : 16 ), false );
		if ( ! Network.Init() )
		{
			SplashAbort();
			MsgBox( L"Failed to initialize Windows Sockets.", MB_ICONHAND | MB_OK );
			return FALSE;
		}
	SplashStep( L"Database" );
		PurgeDeletes();
	SplashStep( L"Metadata Schemas" );
		if ( SchemaCache.Load() < 46 )
		{
			SplashAbort();
			MsgBox( IDS_SCHEMA_LOAD_ERROR, MB_ICONHAND | MB_OK );
			return FALSE;
		}
		if ( ! Settings.Library.SafeExecute.size() )
		{
			std::wstring sTypeFilter;
			static const const wchar_t* szTypes[] =
			{
				CSchema::uriArchive,
				CSchema::uriAudio,
				CSchema::uriVideo,
				CSchema::uriBook,
				CSchema::uriCollection,
				CSchema::uriImage,
				CSchema::uriBitTorrent,
				NULL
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
			Open( m_cmdInfo.m_strFileName.c_str(), TRUE, FALSE );
		}
	}

	Settings.Save();

	return TRUE;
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
		Uploads.Clear( FALSE );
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



	if ( m_hCryptProv )
		CryptReleaseContext( m_hCryptProv, 0 );

	UVWakeup.Clear();
	UVLoop.Stop();

	if ( m_hMainWakeup != NULL )
	{
		CloseHandle( m_hMainWakeup );
		m_hMainWakeup = NULL;
	}

	// MFC 移除 phase 0：不再调 CWinApp 基类清理
	return 0;
}

BOOL CShareazaApp::ParseCommandLine()
{
	// MFC 移除 phase 0：自己遍历命令行参数，代替 CWinApp::ParseCommandLine
	// MFC 版只是遍历 __argc/__targv，对每个参数调 ParseParam——和我们一样。
	// CWinApp::ParseCommandLine( m_cmdInfo );
	m_cmdInfo.ParseParam( NULL, FALSE, TRUE );

	// 预扫描 -destdir/-dest <folder>：从参数序列中剥离，避免文件夹被当成文件名。
	std::vector< int32_t > oArgs;
	for ( int32_t i = 1 ; i < __argc ; i++ )
	{
		if ( ! _tcsicmp( __targv[i], L"-destdir" ) ||
			 ! _tcsicmp( __targv[i], L"--destdir" ) ||
			 ! _tcsicmp( __targv[i], L"-dest" ) )
		{
			if ( i + 1 < __argc )
				m_cmdInfo.m_sDestDir = __targv[ ++i ];
			continue;
		}
		oArgs.push_back( i );
	}
	for ( size_t k = 0 ; k < oArgs.size() ; k++ )
	{
		const wchar_t* pszArg = __targv[ oArgs[ k ] ];
		const BOOL bFlag = ( pszArg[0] == L'-' || pszArg[0] == L'/' );
		// MFC 的 ParseParam 收到的是去掉前导 '-' 或 '/' 之后的参数名
		m_cmdInfo.ParseParam( bFlag ? pszArg + 1 : pszArg, bFlag, ( k + 1 == oArgs.size() ) );
	}
	m_cmdInfo.ParseParam( NULL, FALSE, TRUE );

	BOOL bFirst = FALSE;
	for (;;)
	{
		m_pMutex = CreateMutex( NULL, FALSE, L"Global\\" CLIENT_NAME_T );
		if ( m_pMutex != NULL )
		{
			if ( GetLastError() == ERROR_ALREADY_EXISTS )
			{
				CloseHandle( m_pMutex );
				m_pMutex = NULL;
			}
			else
				// We are first!
				bFirst = TRUE;
		}
		// else Probably mutex created in another user's session

		if ( ! m_cmdInfo.m_bWait || bFirst )
			break;

		// Wait for first instance exit
		Sleep( 250 );
	}

	if ( ! m_cmdInfo.m_sTask.empty() )
	{
		// Pass scheduler task to existing instance over authenticated named pipe
		if ( ! bFirst )
			HeadlessIPCSend( IPC_SCHEDULER, m_cmdInfo.m_sTask );
		return FALSE;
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
		return FALSE;
	}

	if ( m_cmdInfo.m_bWait )
		// Wait for other instance complete exit
		Sleep( 1000 );

	// Continue Shareaza execution
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// GetProfileString / WriteProfileString：读写 AppData\reg.xml 中
// HKEY_CURRENT_USER\Software\Shareaza\Shareaza\<section> 下的值

std::wstring CShareazaApp::GetProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszDefault)
{
	std::wstring strResult = CRegistry::GetString( lpszSection, lpszEntry, L"" );
	if ( strResult.empty() && lpszDefault != NULL )
		strResult = lpszDefault;
	return strResult;
}

BOOL CShareazaApp::WriteProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszValue)
{
	if ( lpszValue == NULL )
		return CRegistry::DeleteValue( lpszSection, lpszEntry );
	return CRegistry::SetString( lpszSection, lpszEntry, lpszValue );
}

std::wstring GetShareazaAppDataPath()
{
	static std::wstring s_strAppData;

	if ( ! s_strAppData.empty() )
		return s_strAppData;

	wchar_t szExe[ MAX_PATH ] = {};
	GetModuleFileName( NULL, szExe, MAX_PATH );
	std::wstring strDir( szExe );
	int32_t nSlash = strDir.rfind(  L'\\'  );
	if ( nSlash >= 0 )
		strDir = strDir.substr( 0,  nSlash  );

	// 从可执行文件目录向上查找包含 Data 与 reg.xml 的 AppData 目录
	std::wstring strCur = strDir;
	for ( int32_t i = 0 ; i < 6 ; i++ )
	{
		std::wstring strCandidate = strCur + L"\\AppData";
		if ( PathFileExists( ( strCandidate + L"\\Data" ).c_str() ) &&
			 PathFileExists( ( strCandidate + L"\\reg.xml" ).c_str() ) )
		{
			s_strAppData = strCandidate;
			return s_strAppData;
		}

		int32_t nPos = strCur.rfind(  L'\\'  );
		if ( nPos < 0 )
			break;
		strCur = strCur.substr( 0,  nPos  );
	}

	s_strAppData = strDir + L"\\..\\..\\AppData";
	return s_strAppData;
}

// MFC 移除 phase 0：OpenDocumentFile 已移除（CWinApp 文档/视图入口），
// ProcessShellCommand 替换为内联 switch 后无调用方。

BOOL CShareazaApp::Open(const wchar_t* lpszFileName, BOOL bDoIt, BOOL bDisplay)
{
	size_t nLength = _tcslen( lpszFileName );
	if (      nLength > 8  && ! _tcsicmp( lpszFileName + nLength - 8,  L".torrent" ) )
		return OpenTorrent( lpszFileName, bDoIt );
	else if ( nLength > 3  && ! _tcsicmp( lpszFileName + nLength - 3,  L".sd" ) )
		return OpenDownload( lpszFileName, bDoIt );
	else if ( nLength > 15 && ! _tcsicmp( lpszFileName + nLength - 15, L"hublist.xml.bz2" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  L".url" ) )
		return OpenInternetShortcut( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  L".met" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  L".dat" ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( bDisplay && DisplayFile( lpszFileName, bDoIt ) )
		return TRUE;

	return OpenURL( lpszFileName, bDoIt );
}

BOOL CShareazaApp::DisplayFile(const wchar_t* lpszFileName, BOOL bDoIt)
{
	CRazaSingleLock pLibraryLock( &Library.m_pSection, TRUE );
	if ( LibraryMaps.LookupFileByPath( lpszFileName ) != NULL )
		return TRUE;

	return FALSE;
}

BOOL CShareazaApp::OpenImport(const wchar_t* lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	const size_t nLen = _tcslen( lpszFileName ) + 1;
	std::unique_ptr< wchar_t []> pszPath( new wchar_t[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath.get(), nLen, lpszFileName );
		if ( PostCoreEvent( CORE_IMPORT, (uintptr_t)pszPath.release() ) )
			return TRUE;
	}

	return FALSE;
}

BOOL CShareazaApp::OpenInternetShortcut(const wchar_t* lpszFileName, BOOL bDoIt)
{
	std::wstring sURL;
	BOOL bResult = ( GetPrivateProfileString( L"InternetShortcut", L"URL",
		L"", ( sURL.resize( (std::max)( size_t( MAX_PATH ), sURL.size() ) ), &sURL[0] ), MAX_PATH, lpszFileName ) > 3 );
	sURL.resize( wcslen( sURL.c_str() ) );
	if ( ! bResult || sURL.empty() )
		return FALSE;

	return OpenURL( sURL.c_str(), bDoIt );
}

BOOL CShareazaApp::OpenTorrent(const wchar_t* lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	// Open torrent
	const size_t nLen = _tcslen( lpszFileName ) + 1;
	std::unique_ptr< wchar_t []> pszPath( new wchar_t[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath.get(), nLen, lpszFileName );
		if ( PostCoreEvent( CORE_TORRENT, (uintptr_t)pszPath.release() ) )
			return TRUE;
	}

	return FALSE;
}

BOOL CShareazaApp::OpenURL(const wchar_t* lpszFileName, BOOL bDoIt, BOOL bSilent)
{
	if ( bDoIt && ! bSilent )
		wprintf( L"Received URL \"%s\"\n", lpszFileName );

	std::unique_ptr< CShareazaURL > pURL( new CShareazaURL() );
	if ( pURL && pURL->Parse( lpszFileName ) )
	{
		if ( bDoIt )
		{
			if ( pURL->m_nAction == CShareazaURL::uriCommand )
				return FALSE;	// Headless: no command dialog or WM_COMMAND handler
			PostCoreEvent( CORE_URL, (uintptr_t)pURL.release() );
		}
		return TRUE;
	}

	if ( bDoIt && ! bSilent )
		wprintf( L"Unable to parse URL: Shareaza does not understand this URL.\n" );

	return FALSE;
}

BOOL CShareazaApp::OpenDownload(const wchar_t* lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	std::wstring strFileName = lpszFileName;
	GetLongPathName( lpszFileName, ( strFileName.resize( (std::max)( size_t( MAX_PATH * 2 ), strFileName.size() ) ), &strFileName[0] ), MAX_PATH * 2 );
	strFileName.resize( wcslen( strFileName.c_str() ) );

	const std::wstring strSDName = PathFindFileName( strFileName.c_str() );

	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	// Check for already loaded file
	if ( Downloads.FindBySDName( strSDName ) == NULL )
	{
		// Load a new one
		if ( CDownload* pDownload = Downloads.Load( lpszFileName ) )
		{
			// Save download to Incomplete folder
			pDownload->m_sPath = Settings.Downloads.IncompletePath + L"\\" + strSDName;
			if ( pDownload->Save( TRUE ) )
			{
				// Rename old file
				::MoveFileEx( ( L"\\\\?\\" + strFileName ).c_str(), ( L"\\\\?\\" + strFileName + L".sav" ).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH );

				wprintf( L"Download file \"%s\" has been successfully loaded and saved as \"%s\".\n", strFileName.c_str(), pDownload->m_sPath.c_str() );
			}
			else
				wprintf( L"Failed to save download file \"%s\" as \"%s\".\n", strFileName.c_str(), pDownload->m_sPath.c_str() );
		}
		else
			wprintf( L"Failed to load download file \"%s\".\n", strFileName.c_str() );
	}
	else
		wprintf( L"Download file already loaded \"%s\".\n", strFileName.c_str() );

	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp resources

void CShareazaApp::InitResources()
{
	// Set Build Date：解析编译器 __DATE__（"Mmm dd yyyy"）生成 YYYYMMDD，替代 MFC COleDateTime
	{
		char szMonth[4] = {};
		int32_t nDay = 0;
		int32_t nYear = 0;
		if ( sscanf_s( __DATE__, "%3s %d %d", szMonth, (uint32_t)sizeof( szMonth ), &nDay, &nYear ) == 3 )
		{
			static const char* szMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
				"Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
			for ( int32_t i = 0; i < 12; ++i )
			{
				if ( strcmp( szMonth, szMonths[i] ) == 0 )
				{
					m_sBuildDate = std::format( L"{:04}{:02}{:02}",  nYear,  i + 1,  nDay  );
					break;
				}
			}
		}
	}

	// Get .exe-file name
	GetModuleFileName( NULL, ( m_strBinaryPath.resize( (std::max)( size_t( MAX_PATH ), m_strBinaryPath.size() ) ), &m_strBinaryPath[0] ), MAX_PATH );
	m_strBinaryPath.resize( MAX_PATH );

	// Load version from .exe-file properties
	m_nVersion[0] = m_nVersion[1] = m_nVersion[2] = m_nVersion[3] = 0;
	uint32_t dwSize;
	dwSize = GetFileVersionInfoSize( m_strBinaryPath.c_str(), (LPDWORD)&dwSize );
	if ( dwSize )
	{
		if ( uint8_t* pBuffer = new uint8_t[ dwSize ] )
		{
			if ( GetFileVersionInfo( m_strBinaryPath.c_str(), NULL, dwSize, pBuffer ) )
			{
				VS_FIXEDFILEINFO* pTable;
				if ( VerQueryValue( pBuffer, L"\\", (VOID**)&pTable, (UINT*)&dwSize ) )
				{
					m_nVersion[0] = (uint16_t)( pTable->dwFileVersionMS >> 16 );
					m_nVersion[1] = (uint16_t)( pTable->dwFileVersionMS & 0xFFFF );
					m_nVersion[2] = (uint16_t)( pTable->dwFileVersionLS >> 16 );
					m_nVersion[3] = (uint16_t)( pTable->dwFileVersionLS & 0xFFFF );
				}
			}
			delete [] pBuffer;
		}
	}

	m_sVersion = std::format( L"{}.{}.{}.{}", 
		m_nVersion[0],  m_nVersion[1], 
		m_nVersion[2],  m_nVersion[3]  );

	m_sVersionLong = m_sVersion +
#ifdef _DEBUG
		L" Debug"
#else
		L" Release"
#endif
#ifdef _WIN64
		L" 64-bit"
#else
		L" 32-bit"
#endif
#ifdef LAN_MODE
		L" LAN"
#endif
		L" (commit " STRINGIZE(__REVISION__) L" of " STRINGIZE(__REVISION_DATE__) L")";

	m_sSmartAgent = MOD_CLIENT_NAME_T;
	m_sSmartAgent += L" ";
	m_sSmartAgent += m_sVersion;

	m_pBTVersion[ 0 ] = BT_ID1;
	m_pBTVersion[ 1 ] = BT_ID2;
	m_pBTVersion[ 2 ] = (uint8_t)m_nVersion[ 0 ];
	m_pBTVersion[ 3 ] = (uint8_t)m_nVersion[ 1 ];

	// Get pointers to some functions that require Windows Vista or greater
	if ( HMODULE hKernel32 = GetModuleHandle( L"kernel32.dll" ) )
	{
		(FARPROC&)m_pRegisterApplicationRestart = GetProcAddress( hKernel32, "RegisterApplicationRestart" );
	}

	// 深度去 GUI 阶段 3：单实例 IPC 已改为受当前用户 ACL 保护的命名管道，
	// 不再需要 ChangeWindowMessageFilter 放行低完整性进程的 WM_COPYDATA/WM_CLOSE。

	CryptAcquireContext( &m_hCryptProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT );

	srand( GetTickCount() );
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
		DWORD nWait = WaitForSingleObject( m_hMainWakeup, INFINITE );
		if ( nWait != WAIT_OBJECT_0 )
			break;
		ResetEvent( m_hMainWakeup );
		DrainMainTasks();
	}

	return ExitInstance();
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp message


void CShareazaApp::ShowStartupText()
{
	std::wstring strBody;
	LoadString( strBody, IDS_SYSTEM_MESSAGE );

	/* Replace */ for ( size_t rpos = 0; ( rpos = strBody.find(  L"(version)", rpos ) ) != std::wstring::npos; ) { strBody.replace( rpos, wcslen(  L"(version)" ), 
		( theApp.m_sVersion + L" (" + theApp.m_sBuildDate + L")" ).c_str()  ); rpos += wcslen( 
		( theApp.m_sVersion + L" (" + theApp.m_sBuildDate + L")" ).c_str()  ); };

	for ( strBody += '\n' ; strBody.length() ; )
	{
		std::wstring strLine = strBody.substr( 0, strBody.find_first_of( L"\r\n" ) );
		strBody = strBody.substr( (std::min)( size_t(  strLine.length() + 1  ), strBody.size() ) );

		strLine.erase( 0, strLine.find_first_not_of( L" \t\r\n" ) );
		strLine.erase( strLine.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( strLine.empty() ) continue;

		if ( strLine == L"." ) strLine.clear();

		if ( _wcsnicmp( strLine.c_str(), L"!", 1 ) == 0 )
			wprintf( L"%s\n", strLine.c_str() + 1 );
		else
			wprintf( L"%s\n", strLine.c_str() );
	}

	std::wstring strCPU;
	strCPU = std::format( L"\n{} x CPU. Features:",  System.dwNumberOfProcessors  );
	if ( Machine::SupportsMMX() )
		strCPU += L" MMX";
	if ( Machine::SupportsSSE() )
		strCPU += L" SSE";
	if ( Machine::SupportsSSE2() )
		strCPU += L" SSE2";
	if ( Machine::SupportsSSE3() )
		strCPU += L" SSE3";
	if ( Machine::SupportsSSSE3() )
		strCPU += L" SSSE3";
	if ( Machine::SupportsSSE41() )
		strCPU += L" SSE4.1";
	if ( Machine::SupportsSSE42() )
		strCPU += L" SSE4.2";
	if ( Machine::SupportsSSE4A() )
		strCPU += L" SSE4A";
	if ( Machine::SupportsSSE5() )
		strCPU += L" SSE5";
	if ( Machine::Supports3DNOW() )
		strCPU += L" 3DNow";
	if ( Machine::Supports3DNOWEXT() )
		strCPU += L" 3DNowExt";
	wprintf( L"%s\n", strCPU.c_str() );

	wprintf( L"%s\n", IsRunAsAdmin() ? L"Running with administrative privileges." : L"Running without administrative privileges." );
}

void CShareazaApp::SplashAbort()
{
}

void CShareazaApp::SplashStep(const wchar_t* pszMessage, int32_t /*nMax*/, bool /*bClosing*/)
{
	TRACE( L"Step: %s\n", pszMessage ? pszMessage : L"Done" );
}

std::wstring GetErrorString(uint32_t dwError)
{
	wchar_t* MessageBuffer = NULL;
	std::wstring strMessage;
	if ( FormatMessage (
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_IGNORE_INSERTS |
		FORMAT_MESSAGE_FROM_SYSTEM,
		NULL, dwError, 0, (wchar_t*)&MessageBuffer, 0, NULL ) )
	{
		strMessage = MessageBuffer;
		strMessage.erase( 0, strMessage.find_first_not_of( L" \t\r\n" ) ), strMessage.erase( strMessage.find_last_not_of( L" \t\r\n" ) + 1 );
		LocalFree( MessageBuffer );
		return strMessage;
	}

	static const wchar_t* const szModules [] =
	{
		L"netapi32.dll",
		L"netmsg.dll",
		L"wininet.dll",
		L"ntdll.dll",
		L"ntdsbmsg.dll",
		NULL
	};
	for ( int32_t i = 0; szModules[ i ]; i++ )
	{
		HMODULE hModule = LoadLibraryEx( szModules[ i ], NULL, LOAD_LIBRARY_AS_DATAFILE );
		if ( hModule )
		{
			uint32_t bResult = FormatMessage(
				FORMAT_MESSAGE_ALLOCATE_BUFFER |
				FORMAT_MESSAGE_IGNORE_INSERTS |
				FORMAT_MESSAGE_FROM_HMODULE,
				hModule, dwError, 0, (wchar_t*)&MessageBuffer, 0, NULL );
			FreeLibrary( hModule );
			if ( bResult )
			{
				strMessage = MessageBuffer;
				strMessage.erase( 0, strMessage.find_first_not_of( L" \t\r\n" ) ), strMessage.erase( strMessage.find_last_not_of( L" \t\r\n" ) + 1 );
				LocalFree( MessageBuffer );
				return strMessage;
			}
		}
	}
	return std::wstring();
}


BOOL IsRunAsAdmin()
{
	BOOL bIsRunAsAdmin = FALSE;
	PSID pAdministratorsGroup = NULL;
	SID_IDENTIFIER_AUTHORITY NtAuthority = SECURITY_NT_AUTHORITY;
	if ( AllocateAndInitializeSid( &NtAuthority, 2, SECURITY_BUILTIN_DOMAIN_RID, DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &pAdministratorsGroup ) )
	{
		CheckTokenMembership( NULL, pAdministratorsGroup, &bIsRunAsAdmin );
		FreeSid( pAdministratorsGroup );
	}
	return bIsRunAsAdmin;
}

/////////////////////////////////////////////////////////////////////////////
// String functions

BOOL LoadString(std::wstring& str, UINT nID)
{
	if ( nID == 0 )
		return FALSE;
	// Win32 资源字符串加载：::LoadStringW 返回写入的字符数（不含结尾 NULL）。
	// 句柄传 NULL 表示使用创建当前进程时所使用的可执行文件（MSDN 保证）。
	// 缓冲区从 256 起步，若恰好填满则说明可能被截断，倍增后重试。
	uint32_t nCapacity = 256;
	for ( ;; )
	{
		std::wstring buffer( nCapacity, L'\0' );
		int32_t nLength = ::LoadStringW( NULL, nID, &buffer[ 0 ], (int32_t)buffer.size() );
		if ( nLength <= 0 )
		{
			str.clear();
			return FALSE;
		}
		if ( nLength < (int32_t)buffer.size() - 1 )
		{
			str.assign( buffer.data(), (size_t)nLength );
			return TRUE;
		}
		// 缓冲区刚好填满（可能截断），扩大后重试
		if ( nCapacity >= 0x10000 )
		{
			str.assign( buffer.data(), (size_t)nLength );
			return TRUE;
		}
		nCapacity *= 2;
	}
}

std::wstring LoadString(UINT nID)
{
	std::wstring str;
	LoadString( str, nID );
	return str;
}

BOOL LoadSourcesString(std::wstring& str, uint32_t num, bool bFraction)
{
	if ( bFraction )
	{
		return LoadString( str, IDS_STATUS_SOURCESOF );
	}
	else if ( num == 0 )
	{
		return LoadString( str, IDS_STATUS_NOSOURCES );
	}
	else if ( num == 1 )
	{
		return LoadString( str, IDS_STATUS_SOURCE );
	}
	else if ( ( ( num % 100 ) > 10) && ( ( num % 100 ) < 20 ) )
	{
		return LoadString( str, IDS_STATUS_SOURCES11TO19 );
	}
	else
	{
		switch ( num % 10 )
		{
			case 0:
				return LoadString( str, IDS_STATUS_SOURCESTENS );
			case 1:
				return LoadString( str, IDS_STATUS_SOURCES );
			case 2:
			case 3:
			case 4:
				return LoadString( str, IDS_STATUS_SOURCES2TO4 );
			default:
				return LoadString( str, IDS_STATUS_SOURCES5TO9 );
		}
	}
}

/////////////////////////////////////////////////////////////////////////////
// Time Management Functions (C-runtime)

uint32_t TimeFromString(const wchar_t* pszTime)
{
	// 2002-04-30T08:30Z

	if ( _tcslen( pszTime ) != 17 ) return 0;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return 0;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return 0;

	const wchar_t* psz;
	int32_t nTemp;

	tm pTime = {};

	if ( _stscanf( pszTime, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_year = nTemp - 1900;
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_mon = nTemp - 1;
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_mday = nTemp;
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_hour = nTemp;
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return 0;
	pTime.tm_min = nTemp;

	time_t tGMT = mktime( &pTime ), tSub;
	tm pGM = {};
	if ( tGMT == -1 ||
		gmtime_s( &pGM, &tGMT ) != 0 ||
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
	if ( gmtime_s( &time, &tVal ) == 0 )
	{
		str = std::format( L"{:04}-{:02}-{:02}T{:02}:{:02}Z", 
			time.tm_year + 1900,  time.tm_mon + 1,  time.tm_mday, 
			time.tm_hour,  time.tm_min  );
	}
	return str;
}

/////////////////////////////////////////////////////////////////////////////
// Time Management Functions (FILETIME)

BOOL TimeFromString(const wchar_t* pszTime, FILETIME* pTime)
{
	// 2002-04-30T08:30Z

	if ( _tcslen( pszTime ) != 17 ) return FALSE;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return FALSE;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return FALSE;

	const wchar_t* psz;
	int32_t nTemp;

	SYSTEMTIME pOut = {};

	if ( _stscanf( pszTime, L"%i", &nTemp ) != 1 ) return FALSE;
	pOut.wYear = uint16_t( nTemp );
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return FALSE;
	pOut.wMonth = uint16_t( nTemp );
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return FALSE;
	pOut.wDay = uint16_t( nTemp );
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return FALSE;
	pOut.wHour = uint16_t( nTemp );
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, L"%i", &nTemp ) != 1 ) return FALSE;
	pOut.wMinute = uint16_t( nTemp );

	return SystemTimeToFileTime( &pOut, pTime );
}

std::wstring	TimeToString(FILETIME* pTime)
{
	SYSTEMTIME pOut;
	std::wstring str;

	FileTimeToSystemTime( pTime, &pOut );

	str = std::format( L"{:04}-{:02}-{:02}T{:02}:{:02}Z", 
		pOut.wYear,  pOut.wMonth,  pOut.wDay, 
		pOut.wHour,  pOut.wMinute  );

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

BOOL CreateDirectory(const wchar_t* szPath)
{
	std::wstring strDir = szPath;

	uint32_t dwAttr = ( strDir.length() == 2 ) ?
		// Disk only
		GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + strDir + L"\\" ).c_str() ) :
		// Normal directory
		GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + strDir ).c_str() );
	if ( ( dwAttr != INVALID_FILE_ATTRIBUTES ) &&
		( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) )
		return TRUE;

	for ( int32_t nStart = 3; ; )
	{
		int32_t nSlash = strDir.find(  L'\\', nStart  );
		if ( ( nSlash == -1 ) || ( nSlash == strDir.length() - 1 ) )
			break;
		std::wstring strSubDir( strDir.substr( 0,  nSlash + 1  ) );
		dwAttr = GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + strSubDir ).c_str() );
		if ( ( dwAttr == INVALID_FILE_ATTRIBUTES ) ||
			! ( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) )
			if ( ! CreateDirectory( ( std::wstring( L"\\\\?\\" ) + strSubDir ).c_str(), NULL ) )
				return FALSE;
		nStart = nSlash + 1;
	}
	return CreateDirectory( ( std::wstring( L"\\\\?\\" ) + szPath ).c_str(), NULL );
}

BOOL DeleteFileEx(const wchar_t* szFileName, BOOL bShared, BOOL bToRecycleBin, BOOL bEnableDelayed)
{
	// Should be double zeroed long path
	std::wstring strFileName = std::wstring( L"\\\\?\\" ) + szFileName;
	BOOL bLong;
	uint32_t len = GetLongPathName( strFileName.c_str(), NULL, 0 );
	if ( len )
	{
		bLong = TRUE;
	}
	else
	{
		len = lstrlen( strFileName.c_str() );
		bLong = FALSE;
	}
	std::unique_ptr< wchar_t []> szPath( new wchar_t[ len + 1 ] );
	if ( ! szPath )
		return FALSE;
	if ( bLong )
	{
		GetLongPathName( strFileName.c_str(), szPath.get(), len );
	}
	else
	{
		lstrcpy( szPath.get(), strFileName.c_str() );
	}
	szPath[ len ] = 0;

	if ( bShared )
	{
		// Stop uploads
		theApp.OnRename( szPath.get() + 4, NULL );
	}

	uint32_t dwAttr = GetFileAttributes( szPath.get() );
	if ( ( dwAttr != INVALID_FILE_ATTRIBUTES ) &&		// Filename exist
		( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) == 0 )	// Not a folder
	{
		if ( bToRecycleBin )
		{
			SHFILEOPSTRUCT sfo = {};
			sfo.hwnd = GetDesktopWindow();
			sfo.wFunc = FO_DELETE;
			sfo.pFrom = szPath.get() + 4;
			sfo.fFlags = FOF_ALLOWUNDO | FOF_FILESONLY | FOF_NORECURSION | FOF_NO_UI;
			SHFileOperation( &sfo );
		}
		else
			DeleteFile( szPath.get() );

		dwAttr = GetFileAttributes( szPath.get() );
		if ( dwAttr != INVALID_FILE_ATTRIBUTES )
		{
			// File still exist
			if ( bEnableDelayed )
			{
				// Set delayed deletion
				std::wstring sJob;
				sJob = std::format( L"{}{}",  bShared,  bToRecycleBin  );
				theApp.WriteProfileString( L"Delete", szPath.get() + 4, sJob.c_str() );
			}
			return FALSE;
		}
	}

	// Cancel delayed deletion (if any)
	theApp.WriteProfileString( L"Delete", szPath.get() + 4, NULL );

	return TRUE;
}

void PurgeDeletes()
{
	CListCompat< std::wstring > pNames;
	CRegistry::GetValueNames( L"Delete", pNames );

	for ( POSITION pos = pNames.GetHeadPosition() ; pos ; )
	{
		std::wstring strPath = pNames.GetNext( pos );
		std::wstring strMode = theApp.GetProfileString( L"Delete", strPath.c_str() );
		BOOL bShared = ( strMode.length() > 0 ) && ( strMode[ 0 ] == L'1' );
		BOOL bToRecycleBin = ( strMode.length() > 1 ) && ( strMode[ 1 ] == L'1' );
		if ( DeleteFileEx( strPath.c_str(), bShared, bToRecycleBin, TRUE ) )
			theApp.WriteProfileString( L"Delete", strPath.c_str(), NULL );
	}
}

std::wstring LoadHTML(HINSTANCE hInstance, UINT nResourceID)
{
	std::wstring strBody;
	BOOL bGZIP = FALSE;
	HRSRC hRes = FindResource( hInstance, MAKEINTRESOURCE( nResourceID ), RT_HTML );
	if ( ! hRes )
		hRes = FindResource( hInstance, MAKEINTRESOURCE( nResourceID ), RT_XSL );

	if ( ! hRes )
	{
		hRes = FindResource( hInstance, MAKEINTRESOURCE( nResourceID ), RT_GZIP );
		bGZIP = ( hRes != NULL );
	}
	if ( hRes )
	{
		uint32_t nSize			= SizeofResource( hInstance, hRes );
		HGLOBAL hMemory		= LoadResource( hInstance, hRes );
		if ( hMemory )
		{
			const char* pszInput	= (const char*)LockResource( hMemory );
			if ( pszInput )
			{
				if ( bGZIP )
				{
					CBuffer buf;
					buf.Add( pszInput, nSize );
					if ( RazaCompression::Ungzip( buf ) )
					{
						int32_t nWide = MultiByteToWideChar( 0, 0, (const char*)buf.m_pBuffer, buf.m_nLength, NULL, 0 );
						wchar_t* pszOutput = ( strBody.resize( (std::max)( size_t( nWide + 1 ), strBody.size() ) ), &strBody[0] );
						MultiByteToWideChar( 0, 0, (const char*)buf.m_pBuffer, buf.m_nLength, pszOutput, nWide );
						pszOutput[ nWide ] = L'\0';
						strBody.resize( wcslen( strBody.c_str() ) );
					}
				}
				else
				{
					int32_t nWide = MultiByteToWideChar( 0, 0, pszInput, nSize, NULL, 0 );
					wchar_t* pszOutput = ( strBody.resize( (std::max)( size_t( nWide + 1 ), strBody.size() ) ), &strBody[0] );
					MultiByteToWideChar( 0, 0, pszInput, nSize, pszOutput, nWide );
					pszOutput[ nWide ] = L'\0';
					strBody.resize( wcslen( strBody.c_str() ) );
				}
			}
			FreeResource( hMemory );
		}
	}
	return strBody;
}

std::wstring LoadRichHTML(UINT nResourceID, std::wstring& strResponse, CShareazaFile* pFile)
{
	std::wstring strBody = LoadHTML( GetModuleHandle( NULL ), nResourceID );

	bool bWindowsEOL = true;
	int32_t nBreak = strBody.find(  L"\r\n"  );
	if ( nBreak == -1 )
	{
		nBreak = strBody.find(  L"\n"  );
		bWindowsEOL = false;
	}
	strResponse	= strBody.substr( 0,  nBreak + ( bWindowsEOL ? 2 : 1 )  );
	strBody = strBody.substr( (std::min)( size_t(  nBreak + ( bWindowsEOL ? 2 : 1 )  ), strBody.size() ) );

	for (;;)
	{
		int32_t nStart = strBody.find(  L"<%"  );
		if ( nStart < 0 ) break;

		int32_t nEnd = strBody.find(  L"%>"  );
		if ( nEnd < nStart ) break;

		std::wstring strReplace = strBody.substr( (std::min)( size_t(  nStart + 2 ), strBody.size() ),  nEnd - nStart - 2  );

		strReplace.erase( 0, strReplace.find_first_not_of( L" \t\r\n" ) );
		strReplace.erase( strReplace.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( _wcsicmp( strReplace.c_str(), L"Client" ) == 0 )
			strReplace = MOD_CLIENT_NAME_T;
		else if ( _wcsicmp( strReplace.c_str(), L"SmartAgent" ) == 0 )
			strReplace = theApp.m_sSmartAgent;
		else if ( _wcsicmp( strReplace.c_str(), L"Name" ) == 0 )
			strReplace = pFile ? pFile->m_sName : L"";
		else if ( _wcsicmp( strReplace.c_str(), L"SHA1" ) == 0 )
            strReplace = pFile ? pFile->m_oSHA1.toString() : L"";
		else if ( _wcsicmp( strReplace.c_str(), L"URN" ) == 0 )
			strReplace = pFile ? pFile->m_oSHA1.toUrn() : L"";
		else if ( _wcsicmp( strReplace.c_str(), L"Version" ) == 0 )
			strReplace = theApp.m_sVersion;
		else if ( strReplace.find(  L"Neighbours"  ) == 0 )
			strReplace = Neighbours.GetNeighbourList( strReplace.substr( strReplace.size() - (std::min)( size_t(  strReplace.length() - 11  ), strReplace.size() ) ).c_str() );
		else if ( _wcsicmp( strReplace.c_str(), L"ListenIP" ) == 0 )
		{
			if ( Network.IsListening() )
			{
				strReplace = std::format( L"{}:{}", 
					WideFromAscii( inet_ntoa( Network.m_pHost.sin_addr  ) ).c_str(), 
					htons( Network.m_pHost.sin_port )  );
			}
			else
				strReplace.clear();
		}

		strBody = strBody.substr( 0,  nStart  ) + strReplace + strBody.substr( (std::min)( size_t(  nEnd + 2  ), strBody.size() ) );
	}

	return strBody;
}

const struct
{
	const wchar_t* szPath;
	UINT	nID;
	const wchar_t*	szType;
	const wchar_t*	szContentType;
} WebResources [] =
{
	{ L"/style.css",		IDR_HTML_STYLE,		RT_GZIP,		L"text/css" },
	{ L"/header_1.png",	IDR_HOME_HEADER_1,	RT_PNG,			L"image/png" },
	{ L"/header_2.png",	IDR_HOME_HEADER_2,	RT_PNG,			L"image/png" },
	{ L"/favicon.ico",	IDR_MAINFRAME,		RT_GROUP_ICON,	L"image/x-icon" },
	{ NULL, NULL, NULL, NULL }
};

bool ResourceRequest(const std::wstring& strPath, CBuffer& pResponse, std::wstring& sHeader)
{
	bool ret = false;
	for ( int32_t i = 0; WebResources[ i ].szPath; i++ )
	{
		if ( wcscmp( strPath.c_str(), WebResources[ i ].szPath ) == 0 )
		{
			HMODULE hModule = ::GetModuleHandle( NULL );
			if ( HRSRC hRes = FindResource( hModule,
				MAKEINTRESOURCE( WebResources[ i ].nID ), WebResources[ i ].szType ) )
			{
				uint32_t nSize			= SizeofResource( hModule, hRes );
				HGLOBAL hMemory		= LoadResource( hModule, hRes );
				if ( hMemory )
				{
					uint8_t* pSource	= (uint8_t*)LockResource( hMemory );
					if ( pSource )
					{
						if ( WebResources[ i ].szType == RT_GZIP ||
							 WebResources[ i ].szType == RT_HTML )
						{
							pResponse.Print( LoadHTML( hModule, WebResources[ i ].nID ) );
						}
						else if ( WebResources[ i ].szType == RT_GROUP_ICON )
						{
							// Save main header
							ICONDIR* piDir = (ICONDIR*)pSource;
							uint32_t dwTotalSize = sizeof( ICONDIR ) +
								sizeof( ICONDIRENTRY ) * piDir->idCount;
							pResponse.EnsureBuffer( dwTotalSize );
							CopyMemory( pResponse.m_pBuffer, piDir, sizeof( ICONDIR ) );

							GRPICONDIRENTRY* piDirEntry = (GRPICONDIRENTRY*)
								( pSource + sizeof( ICONDIR ) );

							// Find all subicons
							for ( uint16_t j = 0; j < piDir->idCount; j++ )
							{
								// pResponse.m_pBuffer may be changed
								ICONDIRENTRY* piEntry = (ICONDIRENTRY*)
									( pResponse.m_pBuffer + sizeof( ICONDIR ) );

								// Load subicon
								HRSRC hResIcon = FindResource( hModule, MAKEINTRESOURCE(
									piDirEntry[ j ].nID ), RT_ICON );
								if ( hResIcon )
								{
									uint32_t nSizeIcon = SizeofResource( hModule, hResIcon );
									HGLOBAL hMemoryIcon = LoadResource( hModule, hResIcon );
									if ( hMemoryIcon )
									{
										BITMAPINFOHEADER* piImage = (BITMAPINFOHEADER*)LockResource( hMemoryIcon );

										// Fill subicon header
										piEntry[ j ].bWidth = piDirEntry[ j ].bWidth;
										piEntry[ j ].bHeight = piDirEntry[ j ].bHeight;
										piEntry[ j ].wPlanes = piDirEntry[ j ].wPlanes;
										piEntry[ j ].bColorCount = piDirEntry[ j ].bColorCount;
										piEntry[ j ].bReserved = 0;
										piEntry[ j ].wBitCount = piDirEntry[ j ].wBitCount;
										piEntry[ j ].dwBytesInRes = nSizeIcon;
										piEntry[ j ].dwImageOffset = dwTotalSize;

										// Save subicon
										pResponse.EnsureBuffer( dwTotalSize + nSizeIcon );
										CopyMemory( pResponse.m_pBuffer + dwTotalSize,
											piImage, nSizeIcon );
										dwTotalSize += nSizeIcon;

										FreeResource( hMemoryIcon );
									}
								}
							}
							pResponse.m_nLength = dwTotalSize;
						}
						else
						{
							pResponse.EnsureBuffer( nSize );
							CopyMemory( pResponse.m_pBuffer, pSource, nSize );
							pResponse.m_nLength = nSize;
						}
						sHeader = std::format( L"Content-Type: {}\r\n", 
							WebResources[ i ].szContentType );
						ret = true;
					}
					FreeResource( hMemory );
				}
			}
			break;
		}
	}
	return ret;
}

bool MarkFileAsDownload(const std::wstring& sFilename)
{
	bool bSuccess = false;

	if ( Settings.Library.MarkFileAsDownload )
	{
		// Temporary clear R/O attribute
		BOOL bChanged = FALSE;
		uint32_t dwOrigAttr = GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str() );
		if ( dwOrigAttr != INVALID_FILE_ATTRIBUTES && ( dwOrigAttr & FILE_ATTRIBUTE_READONLY ) )
			bChanged = SetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), dwOrigAttr & ~FILE_ATTRIBUTE_READONLY );

		HANDLE hStream = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename + L":Zone.Identifier" ).c_str(),
			GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

		if ( hStream == INVALID_HANDLE_VALUE )
		{
			HANDLE hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS, NULL );

			if ( hFile != INVALID_HANDLE_VALUE )
			{
				hStream = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename + L":Zone.Identifier" ).c_str(),
					GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
					NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				CloseHandle( hFile );
			}
		}

		if ( hStream != INVALID_HANDLE_VALUE )
		{
			uint32_t dwWritten = 0;
			bSuccess = ( WriteFile( hStream, "[ZoneTransfer]\r\nZoneID=3\r\n", 26,
				(LPDWORD)&dwWritten, NULL ) && dwWritten == 26 );
			CloseHandle( hStream );
		}
		else
			TRACE( "MarkFileAsDownload() : CreateFile \"%s\" error %d\n", AnsiEncode(sFilename.c_str()).c_str(), GetLastError() );

		if ( bChanged )
			SetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), dwOrigAttr );
	}
	return bSuccess;
}

bool LoadGUID(const std::wstring& sFilename, Hashes::Guid& oGUID)
{
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		HANDLE hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename + L":" CLIENT_NAME_T L".GUID" ).c_str(),
			GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE )
		{
			Hashes::Guid oTmpGUID;
			uint32_t dwReaded = 0;
			bSuccess = ( ReadFile( hFile, &*oTmpGUID.begin(), oTmpGUID.byteCount,
				(LPDWORD)&dwReaded, NULL ) && dwReaded == oTmpGUID.byteCount );
			if ( bSuccess )
			{
				oTmpGUID.validate();
				oGUID = oTmpGUID;
			}
			CloseHandle( hFile );
		}
	}
	return bSuccess;
}

bool SaveGUID(const std::wstring& sFilename, const Hashes::Guid& oGUID)
{
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		Hashes::Guid oCurrentGUID;
		if ( LoadGUID( sFilename, oCurrentGUID ) && oCurrentGUID == oGUID )
			return true;

		// Temporary clear R/O attribute
		BOOL bChanged = FALSE;
		uint32_t dwOrigAttr = GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str() );
		if ( dwOrigAttr != 0xffffffff && ( dwOrigAttr & FILE_ATTRIBUTE_READONLY ) )
			bChanged = SetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), dwOrigAttr & ~FILE_ATTRIBUTE_READONLY );

		HANDLE hStream = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename + L":" CLIENT_NAME_T L".GUID" ).c_str(),
			GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

		if ( hStream == INVALID_HANDLE_VALUE )
		{
			HANDLE hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS, NULL );

			if ( hFile != INVALID_HANDLE_VALUE )
			{
				hStream = CreateFile( ( std::wstring( L"\\\\?\\" ) + sFilename + L":" CLIENT_NAME_T L".GUID" ).c_str(),
					GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
					NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				CloseHandle( hFile );
			}
		}

		if ( hStream != INVALID_HANDLE_VALUE )
		{
			uint32_t dwWritten = 0;
			bSuccess = ( WriteFile( hStream, &*oGUID.begin(), oGUID.byteCount,
				(LPDWORD)&dwWritten, NULL ) && dwWritten == oGUID.byteCount );
			CloseHandle( hStream );
		}

		if ( bChanged )
			SetFileAttributes( ( std::wstring( L"\\\\?\\" ) + sFilename ).c_str(), dwOrigAttr );
	}
	return bSuccess;
}

void CShareazaApp::SignalMainThread()
{
	if ( m_hMainWakeup != NULL )
		SetEvent( m_hMainWakeup );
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
			Open( sPayload.c_str(), TRUE );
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

	CQuickLock oLock( Library.m_pSection );
	if ( CLibraryFile* pFile = LibraryMaps.LookupFileByPath( sPath.c_str() ) )
	{
		pFile->m_nUploadsToday++;
		pFile->m_nUploadsTotal++;
	}
}

void CShareazaApp::HandleURL(CShareazaURL* pURL)
{
	// 无界面：原 CURLActionDlg 对话框已移除，直接执行 URL 的默认动作（下载 / 搜索等）。
	if ( pURL != NULL )
	{
		AddParsedDownload( pURL, NULL );
		delete pURL;
	}
}

void CShareazaApp::HandleTorrent(const std::wstring& sPath)
{
	wprintf( L"Torrent seed requested: %s\n", sPath.c_str() );
}

void CShareazaApp::HandleImport(const std::wstring& sPath)
{
	HostCache.Import( sPath.c_str() );
}

BOOL PostCoreEvent(CoreEvent eEvent, uintptr_t wParam, uintptr_t lParam)
{
	switch ( eEvent )
	{
	case CORE_SHUTDOWN:
		theApp.RequestShutdown();
		return TRUE;

	case CORE_SANITY_CHECK:
		theApp.ScheduleSanityCheck();
		return TRUE;

	case CORE_NOW_UPLOADING:
	{
		std::unique_ptr< std::wstring > pFilename( (std::wstring*)lParam );
		if ( pFilename )
			theApp.OnNowUploading( *pFilename );
		return TRUE;
	}

	case CORE_URL:
		theApp.HandleURL( (CShareazaURL*)wParam );
		return TRUE;

	case CORE_TORRENT:
	case CORE_IMPORT:
	{
		std::unique_ptr< wchar_t[] > pszPath( (wchar_t*)wParam );
		if ( pszPath )
		{
			std::wstring strPath( pszPath.get() );
			if ( eEvent == CORE_TORRENT )
				theApp.HandleTorrent( strPath );
			else
				theApp.HandleImport( strPath );
		}
		return TRUE;
	}
	}
	return FALSE;
}

template <>
int8_t GetRandomNum<int8_t>(const int8_t& min, const int8_t& max)
{
	return (int8_t)GetRandomNum<uint8_t>( min, max );
}

template <>
int16_t GetRandomNum<int16_t>(const int16_t& min, const int16_t& max)
{
	return (int16_t)GetRandomNum<uint16_t>( min, max );
}

template <>
int32_t GetRandomNum<int32_t>(const int32_t& min, const int32_t& max)
{
	return (int32_t)GetRandomNum<uint32_t>( min, max );
}

template <>
int64_t GetRandomNum<int64_t>(const int64_t& min, const int64_t& max)
{
	return (int64_t)GetRandomNum<uint64_t>( min, max );
}

INT_PTR MsgBox(const wchar_t* lpszText, UINT nType, UINT nIDHelp, uint32_t* pnDefault, uint32_t nTimer)
{
	if ( pnDefault != NULL )
		*pnDefault = MB_OK;
	// 深度去 GUI 阶段 1：无头进程绝不弹出模态 MessageBox（会阻塞主线程、
	// 冻结 libuv 事件循环并使上传/下载全面停摆）。统一输出日志并返回 IDOK，
	// 保持调用方既有控制流；需要用户决策的分支在后续阶段改为默认安全动作。
	const wchar_t* szLevel = ( ( nType & MB_ICONMASK ) == MB_ICONHAND ) ? L"ERROR" :
		( ( nType & MB_ICONMASK ) == MB_ICONEXCLAMATION ) ? L"WARN" : L"INFO";
	wprintf( L"[%s] %s\n", szLevel, lpszText ? lpszText : L"" );
	return IDOK;
}

INT_PTR MsgBox(UINT nIDPrompt, UINT nType, UINT nIDHelp, uint32_t* pnDefault, uint32_t nTimer)
{
	return MsgBox( LoadString( nIDPrompt ).c_str(), nType, nIDHelp, pnDefault, nTimer );
}

/////////////////////////////////////////////////////////////////////////////
// Headless URL handling and AddDownload API
// 原 MFC 版 WM_URL 由 CURLActionDlg 弹窗询问用户“下载/搜索/打开”；无界面版直接执行默认动作。

static BOOL PrepareTargetFolder(std::wstring& strDir)
{
	if ( strDir.empty() )
		return FALSE;

	wchar_t szFull[ MAX_PATH * 4 ];
	uint32_t nFull = ::GetFullPathName( strDir.c_str(), _countof( szFull ), szFull, NULL );
	if ( nFull > 0 && nFull < _countof( szFull ) )
		strDir = szFull;

	while ( strDir.length() > 3 &&
		( strDir[  strDir.length() - 1  ] == L'\\' ||
		  strDir[  strDir.length() - 1  ] == L'/' ) )
		strDir = strDir.substr( 0,  strDir.length() - 1  );

	if ( ::PathIsDirectory( strDir.c_str() ) )
		return TRUE;

	int32_t nError = ::SHCreateDirectoryEx( NULL, strDir.c_str(), NULL );
	return ( nError == ERROR_SUCCESS || nError == ERROR_ALREADY_EXISTS || nError == ERROR_FILE_EXISTS );
}

static BOOL AddParsedDownload(CShareazaURL* pURL, const wchar_t* pszDestDir)
{
	if ( pURL == NULL )
		return FALSE;

	switch ( pURL->m_nAction )
	{
	case CShareazaURL::uriDownload:
	case CShareazaURL::uriSource:
		{
			std::wstring strTarget;
			if ( pszDestDir != NULL && *pszDestDir != 0 )
			{
				strTarget = pszDestDir;
				if ( ! PrepareTargetFolder( strTarget ) )
				{
					wprintf( L"AddDownload: cannot create target folder \"%s\".\n", pszDestDir );
					strTarget.clear();
				}
			}

			if ( ! Network.IsWellConnected() )
				Network.Connect( TRUE );

			CDownload* pDownload = Downloads.Add( *pURL, TRUE,
				strTarget.empty() ? NULL : strTarget.c_str() );
			if ( pDownload == NULL )
			{
				wprintf( L"AddDownload: failed to add download.\n" );
				return FALSE;
			}

			wprintf( L"AddDownload: \"%s\"\n", pDownload->GetDisplayName().c_str() );
			return TRUE;
		}

	case CShareazaURL::uriSearch:
		{
			CQuerySearchPtr pQuery = pURL->ToQuery();
			if ( ! pQuery )
				return FALSE;

			CSearchPtr pSearch = new CManagedSearch( pQuery );
			if ( ! pSearch )
				return FALSE;

			pSearch->Start();
			return TRUE;
		}

	case CShareazaURL::uriDiscovery:
		DiscoveryServices.Add( pURL->m_sURL.c_str(), (CDiscoveryService::Type)(int32_t)pURL->m_nSize, pURL->m_nProtocol );
		return TRUE;

	case CShareazaURL::uriHost:
		Network.ConnectTo( pURL->m_sName.c_str(), pURL->m_nPort, pURL->m_nProtocol );
		return TRUE;

	default:
		break;
	}

	return FALSE;
}

static BOOL AddDownloadString(const std::wstring& strURL, const std::wstring& strDestDir)
{
	if ( strURL.empty() )
		return FALSE;

	std::unique_ptr< CShareazaURL > pURL( new CShareazaURL() );
	if ( ! pURL || ! pURL->Parse( strURL.c_str() ) )
	{
		wprintf( L"Unable to parse URL: Shareaza does not understand this URL.\n" );
		return FALSE;
	}

	return AddParsedDownload( pURL.get(), strDestDir.empty() ? NULL : strDestDir.c_str() );
}

static std::wstring NativeStringFromAnsiOrUtf8(const char* pszText)
{
	std::wstring strResult;
	if ( pszText == NULL || *pszText == 0 )
		return strResult;

	const int32_t nLength = (int32_t)strlen( pszText );
	UINT nCodePage = CP_UTF8;
	uint32_t nFlags = MB_ERR_INVALID_CHARS;
	int32_t nWide = ::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, NULL, 0 );
	if ( nWide <= 0 )
	{
		nCodePage = CP_ACP;
		nFlags = 0;
		nWide = ::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, NULL, 0 );
	}
	if ( nWide <= 0 )
		return strResult;

	wchar_t* pszBuf = ( strResult.resize( (std::max)( size_t( nWide ), strResult.size() ) ), &strResult[0] );
	::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, pszBuf, nWide );
	strResult.resize( nWide );
	return strResult;
}

extern "C" __declspec(dllexport) BOOL AddDownload(const char* url, const char* destdir)
{
	if ( url == NULL || *url == 0 )
		return FALSE;

	const std::wstring strURL = NativeStringFromAnsiOrUtf8( url );
	if ( strURL.empty() )
		return FALSE;

	const std::wstring strDestDir = NativeStringFromAnsiOrUtf8( destdir );
	return AddDownloadString( strURL, strDestDir );
}

/////////////////////////////////////////////////////////////////////////////
// MFC 移除 phase 0：进程入口
// 原由 MFC 静态库的 AfxWinMain 提供（依赖 CWinApp 继承和 CRuntimeClass 链表）。
// CShareazaApp 不再继承 CWinApp 后，需要自己提供入口。
//
// 调用序列：InitInstance() → Run()（内部自己会在 WM_QUIT 时调 ExitInstance）

static BOOL WINAPI ConsoleCtrlHandler(DWORD dwCtrlType)
{
	// 深度去 GUI 阶段 4：无窗口后由控制台/会话信号接管优雅退出，
	// 保证保存序列与 libuv/IPC 清理仍能执行（替代原 WM_ENDSESSION/WM_CLOSE）。
	switch ( dwCtrlType )
	{
	case CTRL_C_EVENT:
	case CTRL_BREAK_EVENT:
	case CTRL_CLOSE_EVENT:
	case CTRL_LOGOFF_EVENT:
	case CTRL_SHUTDOWN_EVENT:
		theApp.RequestShutdown();
		return TRUE;
	}
	return FALSE;
}

int wmain(int32_t /*argc*/, wchar_t** /*argv*/)
{
	// MFC 移除阶段 6：原 AfxWinInit 仅做错误模式设置与 MFC 模块/线程状态初始化。
	// MFC 全局态已不再使用，模块/资源句柄统一由 ::GetModuleHandle( NULL ) 获取；
	// 这里只保留原 AfxWinInit 的错误模式设置（避免 Windows 弹出系统错误框）。
	::SetErrorMode( ::SetErrorMode( 0 ) | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX );
	setvbuf( stdout, NULL, _IONBF, 0 );	// 无缓冲日志：便于无界面模式下实时查看状态
	::SetConsoleCtrlHandler( ConsoleCtrlHandler, TRUE );

	if ( ! theApp.InitInstance() )
	{
		// InitInstance 失败：确保 ExitInstance 执行（Run 没被调）
		return theApp.ExitInstance();
	}

	return theApp.Run();
}
