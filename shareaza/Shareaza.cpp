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
// Hidden message window (headless application has no visible UI)
// MFC 移除阶段 3.3：裸窗口过程替代 CWnd + ON_MESSAGE 映射（消息集合封闭，见线程审计 F4）

LRESULT CALLBACK HiddenWndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	switch ( uMsg )
	{
	case WM_WINSOCK:
		Network.OnWinsock( wParam, lParam );
		return 0;

	case WM_SANITY_CHECK:
	{
		// Remove extra messages
		MSG msg;
		while ( ::PeekMessage( &msg, NULL, WM_SANITY_CHECK, WM_SANITY_CHECK, PM_REMOVE ) );

		HostCache.SanityCheck();

		return 0;
	}

	case WM_URL:
	{
		// 无界面：原 CURLActionDlg 对话框已移除，直接执行 URL 的默认动作（下载 / 搜索等）。
		CShareazaURL* pURL = (CShareazaURL*)wParam;
		if ( pURL != NULL )
		{
			AddParsedDownload( pURL, NULL );
			delete pURL;
		}
		return 0;
	}

	case WM_TORRENT:
	{
		wchar_t* pszPath = (wchar_t*)wParam;
		std::wstring strPath( pszPath );
		delete [] pszPath;

		wprintf( L"Torrent seed requested: %s\n", strPath.c_str() );
		return 0;
	}

	case WM_IMPORT:
	{
		wchar_t* pszPath = (wchar_t*)wParam;
		HostCache.Import( pszPath );
		delete [] pszPath;
		return 0;
	}

	case WM_NOWUPLOADING:
	{
		CAutoPtr< std::wstring > pFilename( (std::wstring*)lParam );
		if ( pFilename && ! pFilename->empty() )
		{
			CQuickLock oLock( Library.m_pSection );

			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByPath( pFilename->c_str() ) )
			{
				pFile->m_nUploadsToday++;
				pFile->m_nUploadsTotal++;
			}
		}
		return 0;
	}

	case WM_COPYDATA:
	{
		COPYDATASTRUCT* pCD = (COPYDATASTRUCT*)lParam;
		if ( pCD != NULL )
		{
			switch ( pCD->dwData )
			{
			case COPYDATA_SCHEDULER:
				CScheduler::Execute( std::wstring( (const wchar_t*)pCD->lpData,
					(int32_t)( pCD->cbData / sizeof( wchar_t ) ) ) );
				break;

			case COPYDATA_OPEN:
				theApp.Open( std::wstring( (const wchar_t*)pCD->lpData,
					(int32_t)( pCD->cbData / sizeof( wchar_t ) ) ).c_str(), TRUE );
				break;

			case COPYDATA_ADDDOWNLOAD:
			{
				// lpData: url\0destdir\0 (UTF-16 string pair)
				const wchar_t* pszData = (const wchar_t*)pCD->lpData;
				const int32_t nCount = (int32_t)( pCD->cbData / sizeof( wchar_t ) );
				if ( pszData != NULL && nCount > 0 )
				{
					std::wstring strURL( pszData );
					std::wstring strDest;
					const int32_t nLen = strURL.length();
					if ( nLen + 1 < nCount )
						strDest = pszData + nLen + 1;
					AddDownloadString( strURL, strDest );
				}
				break;
			}
			}
		}
		return TRUE;
	}

	case WM_QUERYENDSESSION:
		return FALSE;

	case WM_ENDSESSION:
		if ( wParam )
		{
			SendMessage( hWnd, WM_CLOSE, 0, 0 );
		}
		return 0;

	case WM_CLOSE:
		g_hMainWnd = NULL;
		PostQuitMessage( 0 );
		return 0;
	}

	return DefWindowProc( hWnd, uMsg, wParam, lParam );
}

BOOL CreateHiddenWnd()
{
	HINSTANCE hInstance = GetModuleHandle( NULL );

	WNDCLASS wc = {};
	wc.style = 0;
	wc.lpfnWndProc = HiddenWndProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = CLIENT_HWND;
	if ( ! RegisterClass( &wc ) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
		return FALSE;

	HWND hWnd = CreateWindowEx( 0, CLIENT_HWND, CLIENT_HWND, WS_OVERLAPPED,
		0, 0, 0, 0, NULL, NULL, hInstance, NULL );
	if ( hWnd == NULL )
		return FALSE;

	g_hMainWnd = hWnd;
	return TRUE;
}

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
		CT2A pszFlag( pszParam );
		ParseParamFlag( (const char*)pszFlag );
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
			m_strRestartIdentifier = strParam.substr( strParam.size() - (std::min)( size_t(  36  ), strParam.size() ) );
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
	: m_bTray			( FALSE )
	, m_bNoSplash		( FALSE )
	, m_bNoAlphaWarning	( FALSE )
	, m_nGUIMode		( -1 )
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
			m_bTray = TRUE;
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
			m_bNoAlphaWarning = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"basic" ) )
		{
			m_nGUIMode = GUI_BASIC;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"tabbed" ) )
		{
			m_nGUIMode = GUI_TABBED;
			return;
		}
		else if ( ! _tcsicmp( pszParam, L"windowed" ) )
		{
			m_nGUIMode = GUI_WINDOWED;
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

// MFC 移除阶段 3.0：主窗口裸句柄，供跨线程投递与消息泵使用（不依赖 MFC 窗口映射）
HWND				g_hMainWnd = NULL;

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp construction

CShareazaApp::CShareazaApp()
	:	m_pMutex				( NULL )
	,	m_nFontQuality			( DEFAULT_QUALITY )
	,	m_bInteractive			( false )
	,	m_bLive					( false )
	,	m_bClosing				( false )
,	m_bIsServer				( false )
	,	m_bIsVistaOrNewer		( false )
	,	m_bIs7OrNewer			( false )
	,	m_bLimitedConnections	( false )
	,	m_bMenuWasVisible		( FALSE )
	,	m_nLastInput			( 0ul )
	//,	m_hHookKbd				( NULL )
	//,	m_hHookMouse			( NULL )

	,	m_hCryptProv			( NULL )

	,	m_pRegisterApplicationRestart( NULL )

	,	m_hTheme				( NULL )
	,	m_pfnSetWindowTheme		( NULL )
	,	m_pfnIsThemeActive		( NULL )
	,	m_pfnOpenThemeData		( NULL )
	,	m_pfnCloseThemeData		( NULL )
	,	m_pfnDrawThemeBackground( NULL )
	,	m_pfnGetThemeSysFont	( NULL )

	,	m_hShlWapi				( NULL )
	,	m_pfnAssocIsDangerous	( NULL )

	,	m_hShell32									( NULL )
	,	m_pfnSHGetFolderPathW						( NULL )
	,	m_pfnSetCurrentProcessExplicitAppUserModelID( NULL )

	,	m_hUser32									( NULL )
	,	m_pfnChangeWindowMessageFilter				( NULL )
	,	m_pfnShutdownBlockReasonCreate				( NULL )
	,	m_pfnShutdownBlockReasonDestroy				( NULL )

	,	m_hLibGFL				( NULL )
{
	// Determine the version of Windows
	OSVERSIONINFOEX osvi = { sizeof( osvi ) };
	const uint64_t dwlMajorMinorPack = VerSetConditionMask( VerSetConditionMask( VerSetConditionMask( 0, VER_MAJORVERSION, VER_GREATER_EQUAL ),
		VER_MINORVERSION, VER_GREATER_EQUAL ), VER_SERVICEPACKMAJOR, VER_GREATER_EQUAL );

	// Windows Vista
	osvi.dwMajorVersion = 6;
	osvi.dwMinorVersion = 0;
	m_bIsVistaOrNewer = VerifyVersionInfo( &osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlMajorMinorPack ) != FALSE;

	// Windows 7
	osvi.dwMajorVersion = 6;
	osvi.dwMinorVersion = 1;
	m_bIs7OrNewer = VerifyVersionInfo( &osvi, VER_MAJORVERSION | VER_MINORVERSION | VER_SERVICEPACKMAJOR, dwlMajorMinorPack ) != FALSE;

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
	// MFC 移除 phase 0：不再调 CWinApp 基类。SetRegistryKey() 改自己实现（见 InitResources 底部）。
	// CWinApp::InitInstance();

	// MFC 移除 phase 0：SetRegistryKey 是 CWinApp 成员，自己实现。
	// SetRegistryKey( CLIENT_NAME_T );
	// 下面在 InitResources() 之后自己调 _tWinRegCreate(HKEY_CURRENT_USER, ...)

	InitResources();			// Loads theApp settings.
	Settings.Load();			// Loads settings. Depends on InitResources().

	if ( m_pfnSetCurrentProcessExplicitAppUserModelID )
		m_pfnSetCurrentProcessExplicitAppUserModelID( CLIENT_NAME_T );

	if ( ! ParseCommandLine() )
		return FALSE;

	// MFC 移除 phase 0：MRU/Shell open 是 UI 功能，headless 不需要。
	// LoadStdProfileSettings();	// Load MRU file list and last preview state.
	// EnableShellOpen();			// Enable open data files when user double-click the files from within the Windows File Manager.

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

	if ( m_cmdInfo.m_nGUIMode != -1 )
		Settings.General.GUIMode = m_cmdInfo.m_nGUIMode;
	if ( Settings.General.GUIMode != GUI_WINDOWED &&
		 Settings.General.GUIMode != GUI_TABBED &&
		 Settings.General.GUIMode != GUI_BASIC )
		Settings.General.GUIMode = GUI_BASIC;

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
		if ( ! Settings.MediaPlayer.FileTypes.size() )
		{
			std::wstring sTypeFilter;
			static const const wchar_t* szTypes[] =
			{
				CSchema::uriAudio,
				CSchema::uriVideo,
				NULL
			};
			for ( int32_t i = 0; szTypes[ i ]; ++ i )
				if ( CSchemaPtr pSchema = SchemaCache.Get( szTypes[ i ] ) )
					sTypeFilter += pSchema->GetFilterSet().c_str();
			CSettings::LoadSet( &Settings.MediaPlayer.FileTypes, sTypeFilter.c_str() );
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
		AdultFilter.Load();
	SplashStep( L"Query Manager" );
		QueryHashMaster.Create();
	SplashStep( L"Host Cache" );
		HostCache.Load();
	SplashStep( L"Discovery Services" );
		DiscoveryServices.Load();
	SplashStep( L"GUI" );
		if ( ! CreateHiddenWnd() )
		{
			SplashAbort();
			MsgBox( L"Failed to create application window.", MB_ICONHAND | MB_OK );
			return FALSE;
		}

	SplashStep( L"Download Manager" );
		Downloads.Load();
	SplashStep( L"Upload Manager" );
		UploadQueues.Load();
	SplashStep( L"Library" );
		Library.Load();
	SplashStep();

	m_bLive = true;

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
	// ProcessShellCommand( m_cmdInfo );

	Settings.Save();

	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp termination

int32_t CShareazaApp::ExitInstance()
{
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
			Settings.Save( TRUE );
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

	if ( g_hMainWnd != NULL )
	{
		HWND hWnd = g_hMainWnd;
		g_hMainWnd = NULL;
		DestroyWindow( hWnd );
	}

	if ( m_hTheme != NULL )
		FreeLibrary( m_hTheme );

	if ( m_hShell32 != NULL )
		FreeLibrary( m_hShell32 );

	if ( m_hShlWapi != NULL )
		FreeLibrary( m_hShlWapi );

	if ( m_hUser32 != NULL )
		FreeLibrary( m_hUser32 );

	if ( m_hLibGFL != NULL )
		FreeLibrary( m_hLibGFL );

//	delete m_pFontManager;

	//UnhookWindowsHookEx( m_hHookKbd );
	//UnhookWindowsHookEx( m_hHookMouse );

	if ( m_hCryptProv )
		CryptReleaseContext( m_hCryptProv, 0 );

	


	// MFC 移除 phase 0：不再调 CWinApp 基类清理
	// return CWinApp::ExitInstance();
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
	HWND hwndFirst = NULL;
	for (;;)
	{
		m_pMutex = CreateMutex( NULL, FALSE, L"Global\\" CLIENT_NAME_T );
		if ( m_pMutex != NULL )
		{
			if ( GetLastError() == ERROR_ALREADY_EXISTS )
			{
				CloseHandle( m_pMutex );
				m_pMutex = NULL;
				hwndFirst = FindWindow( CLIENT_HWND, NULL );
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
		// Pass scheduler task to existing instance
		CScheduler::Execute( hwndFirst, m_cmdInfo.m_sTask );

		// Don't start second instance
		return FALSE;
	}

	if ( ! bFirst )
	{
		if ( hwndFirst )
		{
			if ( m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::FileOpen )
			{
				// Pass command line to first instance
				m_cmdInfo.m_strFileName.erase( 0, m_cmdInfo.m_strFileName.find_first_not_of( L" \t\r\n\"" ) ), m_cmdInfo.m_strFileName.erase( m_cmdInfo.m_strFileName.find_last_not_of( L" \t\r\n\"" ) + 1 );
				DWORD_PTR dwResult;
				if ( ! m_cmdInfo.m_sDestDir.empty() )
				{
					// url\0destdir\0
					const int32_t nLen1 = m_cmdInfo.m_strFileName.length() + 1;
					const int32_t nLen2 = m_cmdInfo.m_sDestDir.length() + 1;
					std::vector< wchar_t > oData( nLen1 + nLen2 );
					memcpy( &oData[0], m_cmdInfo.m_strFileName.c_str(), nLen1 * sizeof( wchar_t ) );
					memcpy( &oData[0] + nLen1, m_cmdInfo.m_sDestDir.c_str(), nLen2 * sizeof( wchar_t ) );
					COPYDATASTRUCT cd =
					{
						COPYDATA_ADDDOWNLOAD,
						(DWORD)( (nLen1 + nLen2) * sizeof( wchar_t ) ),
						(PVOID)&oData[0]
					};
					SendMessageTimeout( hwndFirst, WM_COPYDATA, NULL, (WPARAM)&cd, SMTO_NORMAL, 1000, &dwResult );
				}
				else
				{
					COPYDATASTRUCT cd =
					{
						COPYDATA_OPEN,
						(DWORD)( m_cmdInfo.m_strFileName.length() * sizeof( wchar_t ) ),
						(PVOID)m_cmdInfo.m_strFileName.c_str()
					};
					SendMessageTimeout( hwndFirst, WM_COPYDATA, NULL, (WPARAM)&cd, SMTO_NORMAL, 250, &dwResult );
				}
			}
			else
			{
				// Popup first instance
				DWORD_PTR dwResult;
				SendMessageTimeout( hwndFirst, WM_COMMAND, ID_TRAY_OPEN, 0,
					SMTO_NORMAL, 250, &dwResult );
				ShowWindow( hwndFirst, SW_SHOWNA );
				BringWindowToTop( hwndFirst );
				SetForegroundWindow( hwndFirst );
			}
		}
		// else Probably window created in another user's session

		// Don't start second instance
		return FALSE;
	}

	if ( m_cmdInfo.m_bWait )
		// Wait for other instance complete exit
		Sleep( 1000 );

	// Continue Shareaza execution
	return TRUE;
}

void CShareazaApp::AddToRecentFileList(const wchar_t* lpszPathName)
{
	SHAddToRecentDocs( SHARD_PATHW, lpszPathName );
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

	AddToRecentFileList( lpszFileName );

	const size_t nLen = _tcslen( lpszFileName ) + 1;
	CAutoVectorPtr< wchar_t > pszPath( new wchar_t[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath, nLen, lpszFileName );
		if ( PostMainWndMessage( WM_IMPORT, (WPARAM)pszPath.Detach() ) )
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

	if ( bDoIt )
		AddToRecentFileList( lpszFileName );

	return OpenURL( sURL.c_str(), bDoIt );
}

BOOL CShareazaApp::OpenTorrent(const wchar_t* lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	AddToRecentFileList( lpszFileName );

	// Open torrent
	const size_t nLen = _tcslen( lpszFileName ) + 1;
	CAutoVectorPtr< wchar_t > pszPath( new wchar_t[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath, nLen, lpszFileName );
		if ( PostMainWndMessage( WM_TORRENT, (WPARAM)pszPath.Detach() ) )
			return TRUE;
	}

	return FALSE;
}

BOOL CShareazaApp::OpenURL(const wchar_t* lpszFileName, BOOL bDoIt, BOOL bSilent)
{
	if ( bDoIt && ! bSilent )
		wprintf( L"Received URL \"%s\"\n", lpszFileName );

	CAutoPtr< CShareazaURL > pURL( new CShareazaURL() );
	if ( pURL && pURL->Parse( lpszFileName ) )
	{
		if ( bDoIt )
		{
			if ( pURL->m_nAction == CShareazaURL::uriCommand )
			{
				if ( pURL->m_sName == L"download" )
					PostMainWndMessage( WM_COMMAND, ID_TOOLS_DOWNLOAD );
				else if ( pURL->m_sName == L"search" )
					PostMainWndMessage( WM_COMMAND, ID_NETWORK_SEARCH );
				else
					return FALSE;
			}
			else
				PostMainWndMessage( WM_URL, (WPARAM)pURL.Detach() );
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

	// Get pointers to some functions that require Windows XP or greater
	if ( ( m_hTheme = LoadLibrary( L"UxTheme.dll" ) ) != NULL )
	{
		(FARPROC&)m_pfnSetWindowTheme = GetProcAddress( m_hTheme, "SetWindowTheme" );
		(FARPROC&)m_pfnIsThemeActive = GetProcAddress( m_hTheme, "IsThemeActive" );
		(FARPROC&)m_pfnOpenThemeData = GetProcAddress( m_hTheme, "OpenThemeData" );
		(FARPROC&)m_pfnCloseThemeData = GetProcAddress( m_hTheme, "CloseThemeData" );
		(FARPROC&)m_pfnDrawThemeBackground = GetProcAddress( m_hTheme, "DrawThemeBackground" );
		(FARPROC&)m_pfnGetThemeSysFont = GetProcAddress( m_hTheme, "GetThemeSysFont" );
	}

	// Get pointers to some functions that require Internet Explorer 6.01 or greater
	if ( ( m_hShlWapi = LoadLibrary( L"shlwapi.dll" ) ) != NULL )
	{
		(FARPROC&)m_pfnAssocIsDangerous = GetProcAddress( m_hShlWapi, "AssocIsDangerous" );
	}

	if ( ( m_hShell32 = LoadLibrary( L"shell32.dll" ) ) != NULL )
	{
		(FARPROC&)m_pfnSHGetFolderPathW = GetProcAddress( m_hShell32, "SHGetFolderPathW" );
		(FARPROC&)m_pfnSetCurrentProcessExplicitAppUserModelID = GetProcAddress( m_hShell32, "SetCurrentProcessExplicitAppUserModelID" );
	}

	if ( ( m_hUser32 = LoadLibrary( L"user32.dll" ) ) != NULL )
	{
		(FARPROC&)m_pfnChangeWindowMessageFilter = GetProcAddress( m_hUser32, "ChangeWindowMessageFilter" );
		(FARPROC&)m_pfnShutdownBlockReasonCreate = GetProcAddress( m_hUser32, "ShutdownBlockReasonCreate" );
		(FARPROC&)m_pfnShutdownBlockReasonDestroy = GetProcAddress( m_hUser32, "ShutdownBlockReasonDestroy" );
	}

	// Windows Vista: Enable drag-n-drop and window control operations from application with lower security level
	if ( theApp.m_pfnChangeWindowMessageFilter )
	{
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_DDE_INITIATE, MSGFLT_ADD ) );
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_DROPFILES, MSGFLT_ADD ) );
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_COPYGLOBALDATA, MSGFLT_ADD ) );
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_COPYDATA, MSGFLT_ADD ) );
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_COMMAND, MSGFLT_ADD ) );
		VERIFY( theApp.m_pfnChangeWindowMessageFilter( WM_CLOSE, MSGFLT_ADD ) );
	}

	// We load it in a custom way, so Shareaza plugins can use this library also when it isn't in its search path but loaded by CustomLoadLibrary (very useful when running Shareaza inside Visual Studio)
	m_hLibGFL = CustomLoadLibrary( L"libgfl340.dll" );

	CryptAcquireContext( &m_hCryptProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT );

	srand( GetTickCount() );

	//m_hHookKbd   = SetWindowsHookEx( WH_KEYBOARD, (HOOKPROC)KbdHook, NULL, AfxGetThread()->m_nThreadID );
	//m_hHookMouse = SetWindowsHookEx( WH_MOUSE, (HOOKPROC)MouseHook, NULL, AfxGetThread()->m_nThreadID );
	m_nLastInput = (uint32_t)time( NULL );
}



/////////////////////////////////////////////////////////////////////////////
// CShareazaApp custom library loader

HINSTANCE CShareazaApp::CustomLoadLibrary(const wchar_t* pszFileName)
{
	HINSTANCE hLibrary = NULL;

	if ( ( hLibrary = LoadLibrary( pszFileName ) ) != NULL || ( hLibrary = LoadLibrary( ( Settings.General.Path + L"\\" + pszFileName ).c_str() ) ) != NULL );
	else
		TRACE( L"DLL not found: %s\r\n", pszFileName );

	return hLibrary;
}

/////////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////////
// CShareazaApp main message pump
// MFC 移除阶段 3.3：裸 GetMessage 循环替代 CWinThread::Run。
// CShareazaApp 未重写 OnIdle（全项目唯一 OnIdle 消费者 SafeMessageLoop 亦已移除），
// MFC 空闲处理无实质工作（线程审计 F4/F5）。

int32_t CShareazaApp::Run()
{
	MSG msg = {};
	while ( GetMessage( &msg, NULL, 0, 0 ) > 0 )
	{
		TranslateMessage( &msg );
		DispatchMessage( &msg );
	}

	// MFC 约定（thrdcore.cpp）：CWinThread::Run 在收到 WM_QUIT 后必须调用 ExitInstance 并返回其值。
	// 漏调会导致 ExitInstance 的保存序列不执行、全局对象静态析构在无锁状态下互删。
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

void ReportError(uint32_t dwError)
{
	std::wstring sError = GetErrorString( dwError );
	wprintf( L"%s\n", sError.c_str() );
	MsgBox( sError.c_str(), MB_OK | MB_ICONEXCLAMATION );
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

std::wstring CShareazaApp::GetWindowsFolder() const
{
	std::wstring sWindows;
	GetWindowsDirectory( ( sWindows.resize( (std::max)( size_t( MAX_PATH ), sWindows.size() ) ), &sWindows[0] ), MAX_PATH );
	sWindows.resize( wcslen( sWindows.c_str() ) );
	return sWindows;
}

std::wstring CShareazaApp::GetProgramFilesFolder64() const
{
	std::wstring sProgramFiles;
	ExpandEnvironmentStrings( L"%ProgramW6432%", ( sProgramFiles.resize( (std::max)( size_t( MAX_PATH ), sProgramFiles.size() ) ), &sProgramFiles[0] ), MAX_PATH );
	sProgramFiles.resize( wcslen( sProgramFiles.c_str() ) );
	sProgramFiles.erase( 0, sProgramFiles.find_first_not_of( L" \t\r\n" ) ), sProgramFiles.erase( sProgramFiles.find_last_not_of( L" \t\r\n" ) + 1 );
	sProgramFiles.erase( sProgramFiles.find_last_not_of( L"\\" ) + 1 );
	if ( ! sProgramFiles.empty() )
		return sProgramFiles;

	return GetProgramFilesFolder();
}

std::wstring CShareazaApp::GetProgramFilesFolder() const
{
	std::wstring sProgramFiles;
	if ( m_pfnSHGetFolderPathW )
	{
		HRESULT hr = m_pfnSHGetFolderPathW( NULL, CSIDL_PROGRAM_FILES, NULL, NULL, ( sProgramFiles.resize( (std::max)( size_t( MAX_PATH ), sProgramFiles.size() ) ), &sProgramFiles[0] ) );
		sProgramFiles.resize( wcslen( sProgramFiles.c_str() ) );
		if ( SUCCEEDED( hr ) && ! sProgramFiles.empty() )
			return sProgramFiles;
	}

	sProgramFiles = GetWindowsFolder().substr( 0,  1  ) + L":\\Program Files";
	return sProgramFiles;
}

std::wstring CShareazaApp::GetDocumentsFolder() const
{
	// 程序只使用项目 AppData 目录
	return GetShareazaAppDataPath();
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
	CAutoVectorPtr< wchar_t > szPath( new wchar_t[ len + 1 ] );
	if ( ! szPath )
		return FALSE;
	if ( bLong )
	{
		GetLongPathName( strFileName.c_str(), szPath, len );
	}
	else
	{
		lstrcpy( szPath, strFileName.c_str() );
	}
	szPath[ len ] = 0;

	if ( bShared )
	{
		// Stop uploads
		theApp.OnRename( szPath + 4, NULL );
	}

	uint32_t dwAttr = GetFileAttributes( szPath );
	if ( ( dwAttr != INVALID_FILE_ATTRIBUTES ) &&		// Filename exist
		( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) == 0 )	// Not a folder
	{
		if ( bToRecycleBin )
		{
			SHFILEOPSTRUCT sfo = {};
			sfo.hwnd = GetDesktopWindow();
			sfo.wFunc = FO_DELETE;
			sfo.pFrom = szPath + 4;
			sfo.fFlags = FOF_ALLOWUNDO | FOF_FILESONLY | FOF_NORECURSION | FOF_NO_UI;
			SHFileOperation( &sfo );
		}
		else
			DeleteFile( szPath );

		dwAttr = GetFileAttributes( szPath );
		if ( dwAttr != INVALID_FILE_ATTRIBUTES )
		{
			// File still exist
			if ( bEnableDelayed )
			{
				// Set delayed deletion
				std::wstring sJob;
				sJob = std::format( L"{}{}",  bShared,  bToRecycleBin  );
				theApp.WriteProfileString( L"Delete", szPath + 4, sJob.c_str() );
			}
			return FALSE;
		}
	}

	// Cancel delayed deletion (if any)
	theApp.WriteProfileString( L"Delete", szPath + 4, NULL );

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

BOOL SaveIcon(HICON hIcon, CBuffer& oBuffer, int32_t colors)
{
	assert( hIcon );
	assert( colors == -1 || colors == 1 || colors == 4 || colors == 8 || colors == 16 || colors == 24 || colors == 32 );

	ICONINFO ii = {};
	if ( ! GetIconInfo( hIcon, &ii ) )
		return FALSE;

	BITMAP biColor = {};
	if ( GetObject( ii.hbmColor, sizeof( BITMAP ), &biColor ) != sizeof( BITMAP ) )
		return FALSE;

	int32_t cx = biColor.bmWidth;
	if ( colors == -1 )
		colors = biColor.bmBitsPixel;
	int32_t palette = ( colors == 8 ) ? 256 : ( ( colors == 4 ) ? 16 : ( ( colors == 1 ) ? 2 : 0 ) );

	CAutoVectorPtr< char >pHeader( new char[ sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * 256 ] );
	if ( ! pHeader )
		// Out of memory
		return FALSE;
	ZeroMemory( (char*)pHeader, sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * 256 );
	BITMAPINFO& bih = *(BITMAPINFO*)(char*)pHeader;
	bih.bmiHeader.biSize = sizeof( BITMAPINFOHEADER );
	bih.bmiHeader.biWidth = bih.bmiHeader.biHeight = cx;
	bih.bmiHeader.biPlanes = 1;

	HDC hDC = GetDC( NULL );
	if ( ! hDC )
		return FALSE;

	// Calculate mask size
	bih.bmiHeader.biBitCount = 1;
	if ( ! GetDIBits( hDC, ii.hbmMask, 0, cx, NULL, &bih, DIB_RGB_COLORS ) )
		return FALSE;
	uint32_t nImageSize = bih.bmiHeader.biSizeImage;

	// Calculate image size
	bih.bmiHeader.biBitCount = (uint16_t)colors;
	if ( ! GetDIBits( hDC, ii.hbmColor, 0, cx, NULL, &bih, DIB_RGB_COLORS ) )
		return FALSE;
	nImageSize += bih.bmiHeader.biSizeImage;

	CAutoVectorPtr< char >pBuffer( new char[ nImageSize ] );
	if ( ! pBuffer )
		// Out of memory
		return FALSE;
	ZeroMemory( (char*)pBuffer,  nImageSize );

	// Get mask bits
	bih.bmiHeader.biBitCount = 1;
	if ( GetDIBits( hDC, ii.hbmMask, 0, cx, (char*)pBuffer + bih.bmiHeader.biSizeImage, &bih, DIB_RGB_COLORS ) != cx )
		return FALSE;

	// Get image bits
	bih.bmiHeader.biBitCount = (uint16_t)colors;
	if ( GetDIBits( hDC, ii.hbmColor, 0, cx, (char*)pBuffer, &bih, DIB_RGB_COLORS ) != cx )
		return FALSE;

	VERIFY( ReleaseDC( NULL, hDC ) == 1 );

	// Fill icon file header
	bih.bmiHeader.biHeight = cx * 2;
	bih.bmiHeader.biSizeImage = nImageSize;
	bih.bmiHeader.biClrUsed = bih.bmiHeader.biClrImportant = palette;
	ICONDIR id =
	{
		0,
		1,
		1
	};
	ICONDIRENTRY ide =
	{
		(uint8_t)( ( cx < 256 ) ? cx : 0 ),
		(uint8_t)( ( cx < 256 ) ? cx : 0 ),
		(uint8_t)( ( colors < 8 ) ? ( 1 << colors ) : 0 ),
		0,
		1,
		(uint16_t)colors,
		(DWORD)( sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * palette + nImageSize ),
		sizeof( ICONDIR ) + sizeof( ICONDIRENTRY )
	};

	oBuffer.Add( &id, sizeof( ICONDIR ) );
	oBuffer.Add( &ide, sizeof( ICONDIRENTRY ) );
	oBuffer.Add( &bih, sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * palette );
	oBuffer.Add( pBuffer, nImageSize );

	return TRUE;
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
			TRACE( "MarkFileAsDownload() : CreateFile \"%s\" error %d\n", (const char*)CT2A( sFilename.c_str() ), GetLastError() );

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

// BrowseCallbackProc - BrowseForFolder callback function
static int32_t CALLBACK BrowseCallbackProc(HWND hWnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
{
	switch ( uMsg )
	{
	case BFFM_INITIALIZED:
		{
			// Remove context help button from dialog caption
			SetWindowLongPtr( hWnd, GWL_STYLE,
				GetWindowLongPtr( hWnd, GWL_STYLE ) & ~DS_CONTEXTHELP );
			SetWindowLongPtr( hWnd, GWL_EXSTYLE,
				GetWindowLongPtr( hWnd, GWL_EXSTYLE ) & ~WS_EX_CONTEXTHELP );

			// Set initial directory
			SendMessage( hWnd, BFFM_SETSELECTION, TRUE, lpData );
		}
		break;

	case BFFM_SELCHANGED:
		{
			// Fail if non-filesystem
			wchar_t szDir[ MAX_PATH ] = {};
			BOOL bResult = SHGetPathFromIDList( (LPITEMIDLIST)lParam, szDir );
			if ( bResult )
			{
				// Fail if folder not accessible
				bResult = ( _taccess( szDir, 4 ) == 0 );
				if ( bResult )
				{
					// Fail if pidl is a link
					SHFILEINFO sfi = {};
					bResult = ( SHGetFileInfo( (LPCWSTR)(LPCITEMIDLIST)lParam, 0, &sfi, sizeof( sfi ),
						SHGFI_PIDL | SHGFI_ATTRIBUTES ) &&
						( sfi.dwAttributes & SFGAO_LINK ) == 0 );
				}
			}
			SendMessage( hWnd, BFFM_ENABLEOK, 0, bResult );
		}
		break;
	}
	return 0;
}

// Displays a dialog box enabling the user to select a Shell folder
std::wstring BrowseForFolder(UINT nTitle, const wchar_t* szInitialPath, HWND hWnd)
{
	std::wstring strTitle;
	LoadString( strTitle, nTitle );
	return BrowseForFolder( strTitle.c_str(), szInitialPath, hWnd );
}

// Displays a dialog box enabling the user to select a Shell folder
std::wstring BrowseForFolder(const wchar_t* szTitle, const wchar_t* szInitialPath, HWND hWnd)
{
	// Get last used folder
	static wchar_t szDefaultPath[ MAX_PATH ] = {};
	if ( ! szInitialPath || ! *szInitialPath )
	{
		if ( ! *szDefaultPath )
			_tcsncpy_s( szDefaultPath, MAX_PATH, theApp.GetDocumentsFolder().c_str(), MAX_PATH - 1 );
		szInitialPath = szDefaultPath;
	}

	wchar_t szDisplayName[ MAX_PATH ] = {};
	BROWSEINFO pBI = {};
	pBI.hwndOwner = hWnd ? hWnd : g_hMainWnd;
	pBI.pszDisplayName = szDisplayName;
	pBI.lpszTitle = szTitle;
	pBI.ulFlags = BIF_RETURNONLYFSDIRS | BIF_EDITBOX | BIF_NEWDIALOGSTYLE;
	pBI.lpfn = BrowseCallbackProc;
	pBI.lParam = (LPARAM)szInitialPath;
	LPITEMIDLIST pPath = SHBrowseForFolder( &pBI );
	if ( pPath == NULL )
		return std::wstring();

	wchar_t szPath[ MAX_PATH ] = {};
	BOOL bResult = SHGetPathFromIDList( pPath, szPath );

	ILFree( pPath );

	if ( ! bResult )
		return std::wstring();

	// Save last used folder
	_tcsncpy_s( szDefaultPath, MAX_PATH, szPath, MAX_PATH - 1 );

	return std::wstring( szPath );
}

BOOL PostMainWndMessage(UINT Msg, WPARAM wParam, LPARAM lParam)
{
	if ( HWND hWnd = g_hMainWnd )
		return ::PostMessage( hWnd, Msg, wParam, lParam );
	else
		return FALSE;
}

void SafeMessageLoop()
{
	// MFC 移除阶段 3.3：移除 AfxGetApp()->OnIdle（无重写者，无实质工作）与 m_bBusy（无其他读者）。
	// 保留 PeekMessage 结构——主线程在 CloseThread 等待期间仍需泵自己的消息（线程审计 F17）。
	__try
	{
		MSG msg;
		while ( PeekMessage( &msg, NULL, NULL, NULL, PM_REMOVE ) )
		{
			TranslateMessage( &msg );
			DispatchMessage( &msg );
		}
	}
	__except( EXCEPTION_EXECUTE_HANDLER )
	{
	}
}

BOOL IsUserUsingFullscreen()
{
	HWND hwnd = GetForegroundWindow();
	if ( ! hwnd )
		return FALSE;
	RECT rcWindow;
	GetWindowRect( hwnd, &rcWindow );
	HMONITOR hm = MonitorFromRect( &rcWindow, MONITOR_DEFAULTTONULL );
	if ( ! hm )
		return FALSE;
	MONITORINFO mi = { sizeof( MONITORINFO ) };
	GetMonitorInfo( hm, &mi );
	if ( ! EqualRect( &rcWindow, &mi.rcMonitor ) )
		return FALSE;
	return TRUE;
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
	// MFC 移除阶段 6：原 AfxMessageBox 由 MFC 静态库提供，改为直接调 Win32 MessageBox。
	return ::MessageBox( g_hMainWnd, lpszText, CLIENT_NAME_T, nType );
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

	CAutoPtr< CShareazaURL > pURL( new CShareazaURL() );
	if ( ! pURL || ! pURL->Parse( strURL.c_str() ) )
	{
		wprintf( L"Unable to parse URL: Shareaza does not understand this URL.\n" );
		return FALSE;
	}

	return AddParsedDownload( pURL, strDestDir.empty() ? NULL : strDestDir.c_str() );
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

extern "C" INT WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, wchar_t* lpCmdLine, int32_t nCmdShow)
{
	// MFC 移除阶段 6：原 AfxWinInit 仅做错误模式设置与 MFC 模块/线程状态初始化。
	// MFC 全局态已不再使用，模块/资源句柄统一由 ::GetModuleHandle( NULL ) 获取；
	// 这里只保留原 AfxWinInit 的错误模式设置（避免 Windows 弹出系统错误框）。
	::SetErrorMode( ::SetErrorMode( 0 ) | SEM_FAILCRITICALERRORS | SEM_NOOPENFILEERRORBOX );
	(void)hInstance; (void)lpCmdLine; (void)nCmdShow;

	if ( ! theApp.InitInstance() )
	{
		// InitInstance 失败：确保 ExitInstance 执行（Run 没被调）
		return theApp.ExitInstance();
	}

	// Run() 内部裸 GetMessage 循环，收到 WM_QUIT 后调 ExitInstance() 并返回其值
	return theApp.Run();
}
