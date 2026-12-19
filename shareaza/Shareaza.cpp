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
#include "ShellIcons.h"
#include "Transfers.h"
#include "UploadQueues.h"
#include "Uploads.h"
#include "VendorCache.h"

#include "revision.h"		// to update build time

const LPCTSTR RT_BMP = _T("BMP");
const LPCTSTR RT_JPEG = _T("JPEG");
const LPCTSTR RT_PNG = _T("PNG");
const LPCTSTR RT_GZIP = _T("GZIP");
const LPCTSTR RT_XSL = _T("XSL");
// double scaleX = 1;
// double scaleY = 1;

/////////////////////////////////////////////////////////////////////////////
// Headless URL handling / AddDownload API (definitions near the end of this file)
static BOOL AddParsedDownload(CShareazaURL* pURL, LPCTSTR pszDestDir);
static BOOL AddDownloadString(const CString& strURL, const CString& strDestDir);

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
		LPTSTR pszPath = (LPTSTR)wParam;
		CString strPath( pszPath );
		delete [] pszPath;

		theApp.Message( MSG_DEBUG, _T("Torrent seed requested: %s"), (LPCTSTR)strPath );
		return 0;
	}

	case WM_IMPORT:
	{
		LPTSTR pszPath = (LPTSTR)wParam;
		HostCache.Import( pszPath );
		delete [] pszPath;
		return 0;
	}

	case WM_NOWUPLOADING:
	{
		CAutoPtr< CString > pFilename( (CString*)lParam );
		if ( pFilename && ! pFilename->IsEmpty() )
		{
			CQuickLock oLock( Library.m_pSection );

			if ( CLibraryFile* pFile = LibraryMaps.LookupFileByPath( *pFilename ) )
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
				CScheduler::Execute( CString( (LPCTSTR)pCD->lpData,
					(int)( pCD->cbData / sizeof( TCHAR ) ) ) );
				break;

			case COPYDATA_OPEN:
				theApp.Open( CString( (LPCTSTR)pCD->lpData,
					(int)( pCD->cbData / sizeof( TCHAR ) ) ), TRUE );
				break;

			case COPYDATA_ADDDOWNLOAD:
			{
				// lpData: url\0destdir\0 (UTF-16 string pair)
				const TCHAR* pszData = (const TCHAR*)pCD->lpData;
				const int nCount = (int)( pCD->cbData / sizeof( TCHAR ) );
				if ( pszData != NULL && nCount > 0 )
				{
					CString strURL( pszData );
					CString strDest;
					const int nLen = strURL.GetLength();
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
	, m_bRegisterPerUser( FALSE )
{
	m_nShellCommand = FileNew;
}

void CRazaCommandLineInfo::ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast)
{
	if ( bFlag )
	{
		const CStringA strParam( pszParam );
		ParseParamFlag( strParam.GetString() );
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
	else if ( _stricmp( pszParam, "Register" ) == 0 ||
		_stricmp( pszParam, "Regserver" ) == 0 )
		m_nShellCommand = AppRegister;
	else if ( _stricmp( pszParam, "RegisterPerUser" ) == 0 ||
		_stricmp( pszParam, "RegserverPerUser" ) == 0 )
	{
		m_nShellCommand = AppRegister;
		m_bRegisterPerUser = TRUE;
	}
	else if ( _stricmp( pszParam, "Unregister" ) == 0 ||
		_stricmp( pszParam, "Unregserver" ) == 0 )
		m_nShellCommand = AppUnregister;
	else if ( _stricmp( pszParam, "UnregisterPerUser" ) == 0 ||
		_stricmp( pszParam, "UnregserverPerUser" ) == 0 )
	{
		m_nShellCommand = AppUnregister;
		m_bRegisterPerUser = TRUE;
	}
	else if ( _strnicmp( pszParam, "RestartByRestartManager", 23 ) == 0 )
	{
		CString strParam( pszParam );
		if ( strParam.GetLength() == 23 + 36 )
		{
			m_nShellCommand = RestartByRestartManager;
			m_strRestartIdentifier = strParam.Right( 36 );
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

void CRazaCommandLineInfo::ParseParamNotFlag(const TCHAR* pszParam)
{
	if ( m_strFileName.IsEmpty() )
		m_strFileName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strPrinterName.IsEmpty() )
		m_strPrinterName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strDriverName.IsEmpty() )
		m_strDriverName = pszParam;
	else if ( m_nShellCommand == FilePrintTo && m_strPortName.IsEmpty() )
		m_strPortName = pszParam;
}

void CRazaCommandLineInfo::ParseLast(BOOL bLast)
{
	if ( bLast )
	{
		if ( m_nShellCommand == FileNew && ! m_strFileName.IsEmpty() )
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

void CShareazaCommandLineInfo::ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast)
{
	if ( bFlag )
	{
		if ( ! _tcsicmp( pszParam, _T("tray") ) )
		{
			m_bTray = TRUE;
			m_bNoSplash = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("nosplash") ) )
		{
			m_bNoSplash = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("nowarn") ) )
		{
			m_bNoAlphaWarning = TRUE;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("basic") ) )
		{
			m_nGUIMode = GUI_BASIC;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("tabbed") ) )
		{
			m_nGUIMode = GUI_TABBED;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("windowed") ) )
		{
			m_nGUIMode = GUI_WINDOWED;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("?") ) )
		{
			m_bHelp = TRUE;
			return;
		}
		else if ( ! _tcsncicmp( pszParam, _T("task"), 4 ) )
		{
			m_sTask = pszParam + 4;
			return;
		}
		else if ( ! _tcsicmp( pszParam, _T("wait") ) )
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
,	m_bIsWin2000			( false )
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
	const DWORDLONG dwlMajorMinorPack = VerSetConditionMask( VerSetConditionMask( VerSetConditionMask( 0, VER_MAJORVERSION, VER_GREATER_EQUAL ),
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
	if ( bCanBeRegistryPatched )
	{
		HKEY hKey;
		if ( RegOpenKeyEx( HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Services\\Tcpip\\Parameters", 0, KEY_QUERY_VALUE, &hKey ) == ERROR_SUCCESS )
		{
			DWORD nSize = sizeof( DWORD ), nResult = 0, nType = REG_NONE;
			if ( ( RegQueryValueEx( hKey, L"EnableConnectionRateLimiting", NULL, &nType, (LPBYTE)&nResult, &nSize ) == ERROR_SUCCESS ) &&
				nType == REG_DWORD && nResult == 1 )
				m_bLimitedConnections = true;
			RegCloseKey( hKey );
		}
	}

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

	Register();					// Re-register Shareaza Type Library

	// MFC 移除 phase 0：MRU/Shell open 是 UI 功能，headless 不需要。
	// LoadStdProfileSettings();	// Load MRU file list and last preview state.
	// EnableShellOpen();			// Enable open data files when user double-click the files from within the Windows File Manager.

	if ( m_cmdInfo.m_bHelp )
	{
		MsgBox( IDS_COMMANDLINE, MB_ICONINFORMATION | MB_OK );
		return FALSE;
	}

	if ( m_pRegisterApplicationRestart )
		m_pRegisterApplicationRestart( _T("-nowarn"), 0 );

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
			MsgBox( _T("Failed to initialize Windows Sockets."), MB_ICONHAND | MB_OK );
			return FALSE;
		}
	SplashStep( L"Database" );
		PurgeDeletes();
	SplashStep( L"Shell Icons" );
		ShellIcons.Clear();
	SplashStep( L"Metadata Schemas" );
		if ( SchemaCache.Load() < 46 )
		{
			SplashAbort();
			MsgBox( IDS_SCHEMA_LOAD_ERROR, MB_ICONHAND | MB_OK );
			return FALSE;
		}
		if ( ! Settings.MediaPlayer.FileTypes.size() )
		{
			CString sTypeFilter;
			static const LPCTSTR szTypes[] =
			{
				CSchema::uriAudio,
				CSchema::uriVideo,
				NULL
			};
			for ( int i = 0; szTypes[ i ]; ++ i )
				if ( CSchemaPtr pSchema = SchemaCache.Get( szTypes[ i ] ) )
					sTypeFilter += pSchema->GetFilterSet();
			CSettings::LoadSet( &Settings.MediaPlayer.FileTypes, sTypeFilter );
		}
		if ( ! Settings.Library.SafeExecute.size() )
		{
			CString sTypeFilter;
			static const LPCTSTR szTypes[] =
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
			for ( int i = 0; szTypes[ i ]; ++ i )
				if ( CSchemaPtr pSchema = SchemaCache.Get( szTypes[ i ] ) )
					sTypeFilter += pSchema->GetFilterSet();
			CSettings::LoadSet( &Settings.Library.SafeExecute, sTypeFilter );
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
			MsgBox( _T("Failed to create application window."), MB_ICONHAND | MB_OK );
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
	if ( m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::FileOpen && ! m_cmdInfo.m_strFileName.IsEmpty() )
	{
		// 命令行带 -destdir 时直接按 URL 下载（磁力链/HTTP/ed2k 等），否则沿用原有 Open 流程
		if ( m_cmdInfo.m_sDestDir.IsEmpty() ||
			 ! AddDownloadString( m_cmdInfo.m_strFileName, m_cmdInfo.m_sDestDir ) )
		{
			Open( m_cmdInfo.m_strFileName, TRUE, FALSE );
		}
	}
	// ProcessShellCommand( m_cmdInfo );

	Settings.Save();

	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp termination

int CShareazaApp::ExitInstance()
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

	// 无条件清 Library，确保 CLibraryFolders::delete m_pAlbumRoot
	// 发生在 SchemaCache.Clear() 之前（避免 CAlbumFolder 析构时 m_pSchema 悬空）
	Library.Clear();

	// 不手动清 SchemaCache：进程退出时 OS 回收所有内存。
	// 如果先 Clear SchemaCache 再析构 Library → m_pSchema 悬空 → UAF
	// 让 OS 回收 CSchema 对象避免静态析构顺序问题。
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

	{
		CQuickLock pLock( m_csMessage );
		while ( ! m_oMessages.IsEmpty() )
			delete m_oMessages.RemoveHead();
	}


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
	std::vector< int > oArgs;
	for ( int i = 1 ; i < __argc ; i++ )
	{
		if ( ! _tcsicmp( __targv[i], _T("-destdir") ) ||
			 ! _tcsicmp( __targv[i], _T("--destdir") ) ||
			 ! _tcsicmp( __targv[i], _T("-dest") ) )
		{
			if ( i + 1 < __argc )
				m_cmdInfo.m_sDestDir = __targv[ ++i ];
			continue;
		}
		oArgs.push_back( i );
	}
	for ( size_t k = 0 ; k < oArgs.size() ; k++ )
	{
		const TCHAR* pszArg = __targv[ oArgs[ k ] ];
		m_cmdInfo.ParseParam( pszArg,
			( pszArg[0] == _T('-') || pszArg[0] == _T('/') ),
			( k + 1 == oArgs.size() ) );
	}
	m_cmdInfo.ParseParam( NULL, FALSE, TRUE );

	RazaSetPerUserRegistration( m_cmdInfo.m_bRegisterPerUser || ! IsRunAsAdmin() );

	if ( m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::AppUnregister ||
		 m_cmdInfo.m_nShellCommand == CRazaCommandLineInfo::AppRegister )
	{
		m_cmdInfo.m_bRunEmbedded = TRUE; // Suppress dialog

		// MFC 移除 phase 0：ProcessShellCommand 已移除，自己处理 AppRegister/AppUnregister
		switch ( m_cmdInfo.m_nShellCommand )
		{
		case CRazaCommandLineInfo::AppRegister:
			Register();
			Unregister(); // Register 比 Unregister 多做一件事：重注册 Schema
			break;
		case CRazaCommandLineInfo::AppUnregister:
			Unregister();
			break;
		}
		// ProcessShellCommand( m_cmdInfo );

		return FALSE;
	}

	BOOL bFirst = FALSE;
	HWND hwndFirst = NULL;
	for (;;)
	{
		m_pMutex = CreateMutex( NULL, FALSE, _T("Global\\") CLIENT_NAME_T );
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

	if ( ! m_cmdInfo.m_sTask.IsEmpty() )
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
				m_cmdInfo.m_strFileName.Trim( _T(" \t\r\n\"") );
				DWORD_PTR dwResult;
				if ( ! m_cmdInfo.m_sDestDir.IsEmpty() )
				{
					// url\0destdir\0
					const int nLen1 = m_cmdInfo.m_strFileName.GetLength() + 1;
					const int nLen2 = m_cmdInfo.m_sDestDir.GetLength() + 1;
					std::vector< TCHAR > oData( nLen1 + nLen2 );
					memcpy( &oData[0], (LPCTSTR)m_cmdInfo.m_strFileName, nLen1 * sizeof( TCHAR ) );
					memcpy( &oData[0] + nLen1, (LPCTSTR)m_cmdInfo.m_sDestDir, nLen2 * sizeof( TCHAR ) );
					COPYDATASTRUCT cd =
					{
						COPYDATA_ADDDOWNLOAD,
						(nLen1 + nLen2) * sizeof( TCHAR ),
						(PVOID)&oData[0]
					};
					SendMessageTimeout( hwndFirst, WM_COPYDATA, NULL, (WPARAM)&cd, SMTO_NORMAL, 1000, &dwResult );
				}
				else
				{
					COPYDATASTRUCT cd =
					{
						COPYDATA_OPEN,
						m_cmdInfo.m_strFileName.GetLength() * sizeof( TCHAR ),
						(PVOID)(LPCTSTR)m_cmdInfo.m_strFileName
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

void CShareazaApp::WinHelp(DWORD_PTR /*dwData*/, UINT /*nCmd*/)
{
	// Suppress F1
}

BOOL CShareazaApp::Register()
{
	CShareazaURL::Register( TRUE, TRUE );

	// MFC 移除 phase 0：不再调 CWinApp::Register()，Shareaza 自己注册 Shell 关联
	// return CWinApp::Register();
	return TRUE;
}

BOOL CShareazaApp::Unregister()
{
	CShareazaURL::Register( FALSE, TRUE );

	return TRUE; // Don't call CWinApp::Unregister(), it removes Shareaza settings
}

void CShareazaApp::AddToRecentFileList(LPCTSTR lpszPathName)
{
	SHAddToRecentDocs( SHARD_PATHW, lpszPathName );
}

/////////////////////////////////////////////////////////////////////////////
// MFC 移除 phase 0：LoadIcon / LoadCursor
// 原 CWinApp 资源加载成员函数，内部调 LoadImageW 从进程资源加载
// ::GetModuleHandle( NULL ) 返回 HINSTANCE（进程资源句柄），暂时仍可用

HICON CShareazaApp::LoadIcon(UINT nIcon)
{
	return (HICON)::LoadImageW( ::GetModuleHandle( NULL ), MAKEINTRESOURCEW(nIcon), IMAGE_ICON, 0, 0, LR_DEFAULTSIZE | LR_SHARED );
}

HCURSOR CShareazaApp::LoadCursor(UINT nCursor)
{
	return (HCURSOR)::LoadImageW( ::GetModuleHandle( NULL ), MAKEINTRESOURCEW(nCursor), IMAGE_CURSOR, 0, 0, LR_DEFAULTSIZE | LR_SHARED );
}

/////////////////////////////////////////////////////////////////////////////
// MFC 移除 phase 0：GetProfileString / WriteProfileString
// 原 CWinApp 成员，读写 HKCU\Software\Shareaza\Shareaza\<section>\<key>
// 用 Win32 注册表 API 实现，依赖 Settings.General.Path 在 InitResources 后已就绪
// CWinApp 版通过 SetRegistryKey("Shareaza") 设注册表根路径，这里硬编码

static LPCTSTR g_szProfileRoot = _T("Software\\Shareaza\\Shareaza");

CString CShareazaApp::GetProfileString(LPCTSTR lpszSection, LPCTSTR lpszEntry, LPCTSTR lpszDefault)
{
	CString strResult;
	HKEY hKey = NULL;
	TCHAR szSubKey[1024];
	_tcsncpy_s( szSubKey, g_szProfileRoot, _TRUNCATE );
	_tcscat_s( szSubKey, _T("\\") );
	_tcscat_s( szSubKey, lpszSection );

	if ( RegOpenKeyEx( HKEY_CURRENT_USER, szSubKey, 0, KEY_READ, &hKey ) == ERROR_SUCCESS )
	{
		DWORD dwType = REG_SZ;
		DWORD dwSize = 0;
		if ( RegQueryValueEx( hKey, lpszEntry, NULL, &dwType, NULL, &dwSize ) == ERROR_SUCCESS && dwSize > 0 )
		{
			LPTSTR pBuf = strResult.GetBuffer( dwSize / sizeof(TCHAR) + 1 );
			if ( RegQueryValueEx( hKey, lpszEntry, NULL, &dwType, (LPBYTE)pBuf, &dwSize ) == ERROR_SUCCESS )
				strResult.ReleaseBuffer( dwSize / sizeof(TCHAR) );
			else
				strResult.ReleaseBuffer( 0 );
		}
		RegCloseKey( hKey );
	}
	if ( strResult.IsEmpty() && lpszDefault != NULL )
		strResult = lpszDefault;
	return strResult;
}

BOOL CShareazaApp::WriteProfileString(LPCTSTR lpszSection, LPCTSTR lpszEntry, LPCTSTR lpszValue)
{
	HKEY hKey = NULL;
	TCHAR szSubKey[1024];
	_tcsncpy_s( szSubKey, g_szProfileRoot, _TRUNCATE );
	_tcscat_s( szSubKey, _T("\\") );
	_tcscat_s( szSubKey, lpszSection );

	if ( RegCreateKeyEx( HKEY_CURRENT_USER, szSubKey, 0, NULL, 0, KEY_SET_VALUE, NULL, &hKey, NULL ) != ERROR_SUCCESS )
		return FALSE;

	BOOL bResult = FALSE;
	if ( lpszValue == NULL )
	{
		if ( RegDeleteValue( hKey, lpszEntry ) == ERROR_SUCCESS )
			bResult = TRUE;
	}
	else
	{
		if ( RegSetValueEx( hKey, lpszEntry, 0, REG_SZ, (const BYTE*)lpszValue, (_tcslen(lpszValue) + 1) * sizeof(TCHAR) ) == ERROR_SUCCESS )
			bResult = TRUE;
	}
	RegCloseKey( hKey );
	return bResult;
}

// MFC 移除 phase 0：OpenDocumentFile 已移除（CWinApp 文档/视图入口），
// ProcessShellCommand 替换为内联 switch 后无调用方。

BOOL CShareazaApp::Open(LPCTSTR lpszFileName, BOOL bDoIt, BOOL bDisplay)
{
	size_t nLength = _tcslen( lpszFileName );
	if (      nLength > 8  && ! _tcsicmp( lpszFileName + nLength - 8,  _T(".torrent") ) )
		return OpenTorrent( lpszFileName, bDoIt );
	else if ( nLength > 3  && ! _tcsicmp( lpszFileName + nLength - 3,  _T(".sd") ) )
		return OpenDownload( lpszFileName, bDoIt );
	else if ( nLength > 15 && ! _tcsicmp( lpszFileName + nLength - 15, _T("hublist.xml.bz2") ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  _T(".url") ) )
		return OpenInternetShortcut( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  _T(".met") ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( nLength > 4  && ! _tcsicmp( lpszFileName + nLength - 4,  _T(".dat") ) )
		return OpenImport( lpszFileName, bDoIt );
	else if ( bDisplay && DisplayFile( lpszFileName, bDoIt ) )
		return TRUE;

	return OpenURL( lpszFileName, bDoIt );
}

BOOL CShareazaApp::DisplayFile(LPCTSTR lpszFileName, BOOL bDoIt)
{
	CRazaSingleLock pLibraryLock( &Library.m_pSection, TRUE );
	if ( LibraryMaps.LookupFileByPath( lpszFileName ) != NULL )
		return TRUE;

	return FALSE;
}

BOOL CShareazaApp::OpenImport(LPCTSTR lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	AddToRecentFileList( lpszFileName );

	const size_t nLen = _tcslen( lpszFileName ) + 1;
	CAutoVectorPtr< TCHAR > pszPath( new TCHAR[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath, nLen, lpszFileName );
		if ( PostMainWndMessage( WM_IMPORT, (WPARAM)pszPath.Detach() ) )
			return TRUE;
	}

	return FALSE;
}

BOOL CShareazaApp::OpenInternetShortcut(LPCTSTR lpszFileName, BOOL bDoIt)
{
	CString sURL;
	BOOL bResult = ( GetPrivateProfileString( _T("InternetShortcut"), _T("URL"),
		_T(""), sURL.GetBuffer( MAX_PATH ), MAX_PATH, lpszFileName ) > 3 );
	sURL.ReleaseBuffer();
	if ( ! bResult || sURL.IsEmpty() )
		return FALSE;

	if ( bDoIt )
		AddToRecentFileList( lpszFileName );

	return OpenURL( sURL, bDoIt );
}

BOOL CShareazaApp::OpenTorrent(LPCTSTR lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	AddToRecentFileList( lpszFileName );

	// Open torrent
	const size_t nLen = _tcslen( lpszFileName ) + 1;
	CAutoVectorPtr< TCHAR > pszPath( new TCHAR[ nLen ] );
	if ( pszPath )
	{
		_tcscpy_s( pszPath, nLen, lpszFileName );
		if ( PostMainWndMessage( WM_TORRENT, (WPARAM)pszPath.Detach() ) )
			return TRUE;
	}

	return FALSE;
}

BOOL CShareazaApp::OpenURL(LPCTSTR lpszFileName, BOOL bDoIt, BOOL bSilent)
{
	if ( bDoIt && ! bSilent )
		theApp.Message( MSG_NOTICE, IDS_URL_RECEIVED, lpszFileName );

	CAutoPtr< CShareazaURL > pURL( new CShareazaURL() );
	if ( pURL && pURL->Parse( lpszFileName ) )
	{
		if ( bDoIt )
		{
			if ( pURL->m_nAction == CShareazaURL::uriCommand )
			{
				if ( pURL->m_sName == _T("download") )
					PostMainWndMessage( WM_COMMAND, ID_TOOLS_DOWNLOAD );
				else if ( pURL->m_sName == _T("search") )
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
		theApp.Message( MSG_NOTICE, IDS_URL_PARSE_ERROR );

	return FALSE;
}

BOOL CShareazaApp::OpenDownload(LPCTSTR lpszFileName, BOOL bDoIt)
{
	if ( ! bDoIt )
		return TRUE;

	CString strFileName = lpszFileName;
	GetLongPathName( lpszFileName, strFileName.GetBuffer( MAX_PATH * 2 ), MAX_PATH * 2 );
	strFileName.ReleaseBuffer();

	const CString strSDName = PathFindFileName( strFileName );

	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	// Check for already loaded file
	if ( Downloads.FindBySDName( strSDName ) == NULL )
	{
		// Load a new one
		if ( CDownload* pDownload = Downloads.Load( lpszFileName ) )
		{
			// Save download to Incomplete folder
			pDownload->m_sPath = Settings.Downloads.IncompletePath + _T("\\") + strSDName;
			if ( pDownload->Save( TRUE ) )
			{
				// Rename old file
				::MoveFileEx( _T("\\\\?\\") + strFileName, _T("\\\\?\\") + strFileName + _T(".sav"), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH );

				theApp.Message( MSG_NOTICE, _T("Download file \"%s\" has been successfully loaded and saved as \"%s\"."), (LPCTSTR)strFileName, (LPCTSTR)pDownload->m_sPath );
			}
			else
				theApp.Message( MSG_ERROR, _T("Failed to save download file \"%s\" as \"%s\"."), (LPCTSTR)strFileName, (LPCTSTR)pDownload->m_sPath );
		}
		else
			theApp.Message( MSG_ERROR, _T("Failed to load download file \"%s\"."), (LPCTSTR)strFileName );
	}
	else
		theApp.Message( MSG_WARNING, _T("Download file already loaded \"%s\"."), (LPCTSTR)strFileName );

	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp resources

void CShareazaApp::InitResources()
{
	// Set Build Date：解析编译器 __DATE__（"Mmm dd yyyy"）生成 YYYYMMDD，替代 MFC COleDateTime
	{
		char szMonth[4] = {};
		int nDay = 0;
		int nYear = 0;
		if ( sscanf_s( __DATE__, "%3s %d %d", szMonth, (unsigned)sizeof( szMonth ), &nDay, &nYear ) == 3 )
		{
			static const char* szMonths[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
				"Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
			for ( int i = 0; i < 12; ++i )
			{
				if ( strcmp( szMonth, szMonths[i] ) == 0 )
				{
					m_sBuildDate.Format( _T("%04d%02d%02d"), nYear, i + 1, nDay );
					break;
				}
			}
		}
	}

	// Get .exe-file name
	GetModuleFileName( NULL, m_strBinaryPath.GetBuffer( MAX_PATH ), MAX_PATH );
	m_strBinaryPath.ReleaseBuffer( MAX_PATH );

	// Load version from .exe-file properties
	m_nVersion[0] = m_nVersion[1] = m_nVersion[2] = m_nVersion[3] = 0;
	DWORD dwSize;
	dwSize = GetFileVersionInfoSize( m_strBinaryPath, &dwSize );
	if ( dwSize )
	{
		if ( BYTE* pBuffer = new BYTE[ dwSize ] )
		{
			if ( GetFileVersionInfo( m_strBinaryPath, NULL, dwSize, pBuffer ) )
			{
				VS_FIXEDFILEINFO* pTable;
				if ( VerQueryValue( pBuffer, _T("\\"), (VOID**)&pTable, (UINT*)&dwSize ) )
				{
					m_nVersion[0] = (WORD)( pTable->dwFileVersionMS >> 16 );
					m_nVersion[1] = (WORD)( pTable->dwFileVersionMS & 0xFFFF );
					m_nVersion[2] = (WORD)( pTable->dwFileVersionLS >> 16 );
					m_nVersion[3] = (WORD)( pTable->dwFileVersionLS & 0xFFFF );
				}
			}
			delete [] pBuffer;
		}
	}

	m_sVersion.Format( _T("%u.%u.%u.%u"),
		m_nVersion[0], m_nVersion[1],
		m_nVersion[2], m_nVersion[3] );

	m_sVersionLong = m_sVersion +
#ifdef _DEBUG
		_T(" Debug")
#else
		_T(" Release")
#endif
#ifdef _WIN64
		_T(" 64-bit")
#else
		_T(" 32-bit")
#endif
#ifdef LAN_MODE
		_T(" LAN")
#endif
		_T(" (commit ") STRINGIZE(__REVISION__) _T(" of ") STRINGIZE(__REVISION_DATE__) _T(")");

	m_sSmartAgent = MOD_CLIENT_NAME_T;
	m_sSmartAgent += _T(" ");
	m_sSmartAgent += m_sVersion;

	m_pBTVersion[ 0 ] = BT_ID1;
	m_pBTVersion[ 1 ] = BT_ID2;
	m_pBTVersion[ 2 ] = (BYTE)m_nVersion[ 0 ];
	m_pBTVersion[ 3 ] = (BYTE)m_nVersion[ 1 ];

	// Get pointers to some functions that require Windows Vista or greater
	if ( HMODULE hKernel32 = GetModuleHandle( _T("kernel32.dll") ) )
	{
		(FARPROC&)m_pRegisterApplicationRestart = GetProcAddress( hKernel32, "RegisterApplicationRestart" );
	}

	// Get pointers to some functions that require Windows XP or greater
	if ( ( m_hTheme = LoadLibrary( _T("UxTheme.dll") ) ) != NULL )
	{
		(FARPROC&)m_pfnSetWindowTheme = GetProcAddress( m_hTheme, "SetWindowTheme" );
		(FARPROC&)m_pfnIsThemeActive = GetProcAddress( m_hTheme, "IsThemeActive" );
		(FARPROC&)m_pfnOpenThemeData = GetProcAddress( m_hTheme, "OpenThemeData" );
		(FARPROC&)m_pfnCloseThemeData = GetProcAddress( m_hTheme, "CloseThemeData" );
		(FARPROC&)m_pfnDrawThemeBackground = GetProcAddress( m_hTheme, "DrawThemeBackground" );
		(FARPROC&)m_pfnGetThemeSysFont = GetProcAddress( m_hTheme, "GetThemeSysFont" );
	}

	// Get pointers to some functions that require Internet Explorer 6.01 or greater
	if ( ( m_hShlWapi = LoadLibrary( _T("shlwapi.dll") ) ) != NULL )
	{
		(FARPROC&)m_pfnAssocIsDangerous = GetProcAddress( m_hShlWapi, "AssocIsDangerous" );
	}

	if ( ( m_hShell32 = LoadLibrary( _T("shell32.dll") ) ) != NULL )
	{
		(FARPROC&)m_pfnSHGetFolderPathW = GetProcAddress( m_hShell32, "SHGetFolderPathW" );
		(FARPROC&)m_pfnSetCurrentProcessExplicitAppUserModelID = GetProcAddress( m_hShell32, "SetCurrentProcessExplicitAppUserModelID" );
	}

	if ( ( m_hUser32 = LoadLibrary( _T("user32.dll") ) ) != NULL )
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
	m_hLibGFL = CustomLoadLibrary( _T("libgfl340.dll") );

	CryptAcquireContext( &m_hCryptProv, NULL, NULL, PROV_RSA_FULL, CRYPT_VERIFYCONTEXT );

	srand( GetTickCount() );

	//m_hHookKbd   = SetWindowsHookEx( WH_KEYBOARD, (HOOKPROC)KbdHook, NULL, AfxGetThread()->m_nThreadID );
	//m_hHookMouse = SetWindowsHookEx( WH_MOUSE, (HOOKPROC)MouseHook, NULL, AfxGetThread()->m_nThreadID );
	m_nLastInput = (DWORD)time( NULL );
}



/////////////////////////////////////////////////////////////////////////////
// CShareazaApp custom library loader

HINSTANCE CShareazaApp::CustomLoadLibrary(LPCTSTR pszFileName)
{
	HINSTANCE hLibrary = NULL;

	if ( ( hLibrary = LoadLibrary( pszFileName ) ) != NULL || ( hLibrary = LoadLibrary( Settings.General.Path + _T("\\") + pszFileName ) ) != NULL );
	else
		TRACE( _T("DLL not found: %s\r\n"), pszFileName );

	return hLibrary;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp safe main window
// MFC 移除阶段 3.3：返回裸句柄（原 CWnd* 版本随 m_pSafeWnd 成员一并移除）

HWND CShareazaApp::SafeMainWnd() const
{
	return ( g_hMainWnd != NULL && IsWindow( g_hMainWnd ) ) ? g_hMainWnd : NULL;
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp main message pump
// MFC 移除阶段 3.3：裸 GetMessage 循环替代 CWinThread::Run。
// CShareazaApp 未重写 OnIdle（全项目唯一 OnIdle 消费者 SafeMessageLoop 亦已移除），
// MFC 空闲处理无实质工作（线程审计 F4/F5）。

int CShareazaApp::Run()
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

bool CShareazaApp::IsLogDisabled(WORD nType) const
{
	return
		// Severity filter
		( static_cast< DWORD >( nType & MSG_SEVERITY_MASK ) > Settings.General.LogLevel ) ||
		// Facility filter
		( ( nType & MSG_FACILITY_MASK ) == MSG_FACILITY_SEARCH && ! Settings.General.SearchLog );
}

void CShareazaApp::ShowStartupText()
{
	CString strBody;
	LoadString( strBody, IDS_SYSTEM_MESSAGE );

	strBody.Replace( _T("(version)"),
		(LPCTSTR)(theApp.m_sVersion + _T(" (") + theApp.m_sBuildDate + _T(")")) );

	for ( strBody += '\n' ; strBody.GetLength() ; )
	{
		CString strLine = strBody.SpanExcluding( _T("\r\n") );
		strBody = strBody.Mid( strLine.GetLength() + 1 );

		strLine.TrimLeft();
		strLine.TrimRight();
		if ( strLine.IsEmpty() ) continue;

		if ( strLine == _T(".") ) strLine.Empty();

		if ( _tcsnicmp( strLine, _T("!"), 1 ) == 0 )
			PrintMessage( MSG_NOTICE, (LPCTSTR)strLine + 1 );
		else
			PrintMessage( MSG_INFO, strLine );
	}

	CString strCPU;
	strCPU.Format( _T("\n%u x CPU. Features:"), System.dwNumberOfProcessors );
	if ( Machine::SupportsMMX() )
		strCPU += _T(" MMX");
	if ( Machine::SupportsSSE() )
		strCPU += _T(" SSE");
	if ( Machine::SupportsSSE2() )
		strCPU += _T(" SSE2");
	if ( Machine::SupportsSSE3() )
		strCPU += _T(" SSE3");
	if ( Machine::SupportsSSSE3() )
		strCPU += _T(" SSSE3");
	if ( Machine::SupportsSSE41() )
		strCPU += _T(" SSE4.1");
	if ( Machine::SupportsSSE42() )
		strCPU += _T(" SSE4.2");
	if ( Machine::SupportsSSE4A() )
		strCPU += _T(" SSE4A");
	if ( Machine::SupportsSSE5() )
		strCPU += _T(" SSE5");
	if ( Machine::Supports3DNOW() )
		strCPU += _T(" 3DNow");
	if ( Machine::Supports3DNOWEXT() )
		strCPU += _T(" 3DNowExt");
	PrintMessage( MSG_INFO, strCPU );

	PrintMessage( MSG_INFO, IsRunAsAdmin() ? _T("Running with administrative privileges.") : _T("Running without administrative privileges.") );
}

void CShareazaApp::SplashAbort()
{
}

void CShareazaApp::SplashStep(LPCTSTR pszMessage, int /*nMax*/, bool /*bClosing*/)
{
	TRACE( _T("Step: %s\n"), pszMessage ? pszMessage : _T("Done") );
}

void CShareazaApp::Message(WORD nType, UINT nID, ...)
{
	// Check if logging this type of message is enabled
	if ( IsLogDisabled( nType ) )
		return;

	// Load the format string from the resource file
	CString strFormat;
	LoadString( strFormat, nID );

	// Initialize variable arguments list
	va_list pArgs;
	va_start( pArgs, nID );

	// Work out the type of format string and call the appropriate function
	CString strTemp;
	if ( strFormat.Find( _T("%1") ) >= 0 )
		strTemp.FormatMessageV( strFormat, &pArgs );
	else
		strTemp.FormatV( strFormat, pArgs );

	// Print the message if there still is one
	if ( strTemp.GetLength() )
		PrintMessage( nType, strTemp );

	// Null the argument list pointer
	va_end( pArgs );

	return;
}

void CShareazaApp::Message(WORD nType, LPCTSTR pszFormat, ...)
{
	// Check if logging this type of message is enabled
	if ( IsLogDisabled( nType ) )
		return;

	// Initialize variable arguments list
	va_list pArgs;
	va_start( pArgs, pszFormat );

	// Format the message
	CString strTemp;
	strTemp.FormatV( pszFormat, pArgs );

	// Print the message if there still is one
	if ( strTemp.GetLength() )
		PrintMessage( nType, strTemp );

	// Null the argument list pointer
	va_end( pArgs );

	return;
}

void CShareazaApp::PrintMessage(WORD nType, const CString& strLog)
{
	CAutoPtr< CLogMessage > pMsg( new CLogMessage( nType, strLog ) );
	if ( ! pMsg )
		// Out of memory
		return;

	CQuickLock pLock( m_csMessage );

	// Max 1000 lines
	if ( m_oMessages.size() >= 1000 )
		delete m_oMessages.RemoveHead();

	m_oMessages.push_back( pMsg.Detach() );

	if ( ! Settings.General.DebugLog )
		return;

	CFile pFile;
	if ( pFile.Open( Settings.General.UserPath + _T("\\Data\\") CLIENT_NAME_T _T(".log"), CFile::modeReadWrite ) )
	{
		pFile.Seek( 0, CFile::end ); // go to the end of the file to add entires.

		if ( ( Settings.General.MaxDebugLogSize ) &&					// If log rotation is on
			( pFile.GetLength() > Settings.General.MaxDebugLogSize ) )	// and file is too long...
		{
			// Close the file
			pFile.Close();

			// Rotate the logs
			MoveFileEx( CString( _T("\\\\?\\") ) + Settings.General.UserPath + _T("\\Data\\") CLIENT_NAME_T _T(".log"),
				CString( _T("\\\\?\\") ) + Settings.General.UserPath + _T("\\Data\\") CLIENT_NAME_T _T(".old.log"),
				MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH );
			// Start a new log
			if ( ! pFile.Open( Settings.General.UserPath + _T("\\Data\\") CLIENT_NAME_T _T(".log"),
				CFile::modeWrite|CFile::modeCreate ) ) return;
			// Unicode marker
			WORD nByteOrder = 0xFEFF;
			pFile.Write( &nByteOrder, 2 );
		}
	}
	else
	{
		if ( ! pFile.Open( Settings.General.UserPath + _T("\\Data\\") CLIENT_NAME_T _T(".log"),
			CFile::modeWrite|CFile::modeCreate ) ) return;
		// Unicode marker
		WORD nByteOrder = 0xFEFF;
		pFile.Write( &nByteOrder, 2 );
	}

	if ( Settings.General.ShowTimestamp )
	{
		CTime pNow = CTime::GetCurrentTime();
		CString strLine;
		strLine.Format( _T("[%.2i:%.2i:%.2i] "),
			pNow.GetHour(), pNow.GetMinute(), pNow.GetSecond() );
		pFile.Write( (LPCTSTR)strLine, sizeof(TCHAR) * strLine.GetLength() );
	}

	pFile.Write( (LPCTSTR)strLog, static_cast< UINT >( sizeof(TCHAR) * strLog.GetLength() ) );
	pFile.Write( _T("\r\n"), sizeof(TCHAR) * 2 );

	pFile.Close();
}

CString GetErrorString(DWORD dwError)
{
	LPTSTR MessageBuffer = NULL;
	CString strMessage;
	if ( FormatMessage (
		FORMAT_MESSAGE_ALLOCATE_BUFFER |
		FORMAT_MESSAGE_IGNORE_INSERTS |
		FORMAT_MESSAGE_FROM_SYSTEM,
		NULL, dwError, 0, (LPTSTR)&MessageBuffer, 0, NULL ) )
	{
		strMessage = MessageBuffer;
		strMessage.Trim( _T(" \t\r\n") );
		LocalFree( MessageBuffer );
		return strMessage;
	}

	static LPCTSTR const szModules [] =
	{
		_T("netapi32.dll"),
		_T("netmsg.dll"),
		_T("wininet.dll"),
		_T("ntdll.dll"),
		_T("ntdsbmsg.dll"),
		NULL
	};
	for ( int i = 0; szModules[ i ]; i++ )
	{
		HMODULE hModule = LoadLibraryEx( szModules[ i ], NULL, LOAD_LIBRARY_AS_DATAFILE );
		if ( hModule )
		{
			DWORD bResult = FormatMessage(
				FORMAT_MESSAGE_ALLOCATE_BUFFER |
				FORMAT_MESSAGE_IGNORE_INSERTS |
				FORMAT_MESSAGE_FROM_HMODULE,
				hModule, dwError, 0, (LPTSTR)&MessageBuffer, 0, NULL );
			FreeLibrary( hModule );
			if ( bResult )
			{
				strMessage = MessageBuffer;
				strMessage.Trim( _T(" \t\r\n") );
				LocalFree( MessageBuffer );
				return strMessage;
			}
		}
	}
	return CString();
}

void ReportError(DWORD dwError)
{
	CString sError = GetErrorString( dwError );
	theApp.Message( MSG_ERROR, _T("%s"), (LPCTSTR)sError );
	MsgBox( sError, MB_OK | MB_ICONEXCLAMATION );
}

/////////////////////////////////////////////////////////////////////////////
// CShareazaApp process an internal URI

BOOL CShareazaApp::InternalURI(LPCTSTR pszURI)
{
	HWND pMainWnd = SafeMainWnd();
	if ( pMainWnd == NULL ) return FALSE;

	CString strURI( pszURI );

	if (	strURI.Find( _T("http://") ) == 0 ||
				strURI.Find( _T("https://") ) == 0 ||
				strURI.Find( _T("ftp://") ) == 0 ||
				strURI.Find( _T("mailto:") ) == 0 ||
				strURI.Find( _T("aim:") ) == 0 ||
				strURI.Find( _T("magnet:") ) == 0 ||
				strURI.Find( _T("foxy:") ) == 0 ||
				strURI.Find( _T("gnutella:") ) == 0 ||
				strURI.Find( _T("gnet:") ) == 0 ||
				strURI.Find( _T("shareaza:") ) == 0 ||
				strURI.Find( _T("gwc:") ) == 0 ||
				strURI.Find( _T("uhc:") ) == 0 ||
				strURI.Find( _T("ukhl:") ) == 0 ||
				strURI.Find( _T("gnutella1:") ) == 0 ||
				strURI.Find( _T("gnutella2:") ) == 0 ||
				strURI.Find( _T("mp2p:") ) == 0 ||
				strURI.Find( _T("ed2k:") ) == 0 ||
				strURI.Find( _T("dchub://") ) == 0 ||
				strURI.Find( _T("sig2dat:") ) == 0 )
	{
		ShellExecute( pMainWnd, _T("open"), strURI,
			NULL, NULL, SW_SHOWNORMAL );
	}
	else if ( strURI == _T("raza:connect") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_NETWORK_CONNECT, 0 );
	}
	else if ( strURI == _T("raza:disconnect") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_NETWORK_DISCONNECT, 0 );
	}
	else if ( strURI == _T("raza:search") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_TAB_SEARCH, 0 );
	}
	else if ( strURI == _T("raza:neighbours") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_NEIGHBOURS, 0 );
	}
	else if ( strURI == _T("raza:downloads") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_DOWNLOADS, 0 );
	}
	else if ( strURI == _T("raza:uploads") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_UPLOADS, 0 );
	}
	else if ( strURI == _T("raza:shell:downloads") )
	{
		ShellExecute( pMainWnd, _T("open"),
			Settings.Downloads.CompletePath, NULL, NULL, SW_SHOWNORMAL );
	}
	else if ( strURI == _T("raza:options") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_TOOLS_SETTINGS, 0 );
	}
	else if ( strURI == _T("raza:options:skins") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_TOOLS_SKIN, 0 );
	}
	else if ( strURI == _T("raza:wizard") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_TOOLS_WIZARD, 0 );
	}
	else if ( strURI == _T("raza:library") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_LIBRARY, 0 );
	}
	else if ( strURI == _T("raza:library:downloads") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_LIBRARY, 0 );
	}
	else if ( strURI == _T("raza:library:history") )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_LIBRARY, 0 );
		//::PostMessage( pMainWnd, WM_COMMAND, ID_LIBRARY_TREE_VIRTUAL, 0 );
	}
	else if ( strURI.Find( _T("raza:library:/") ) == 0 )
	{
		::PostMessage( pMainWnd, WM_COMMAND, ID_VIEW_LIBRARY, 0 );
		//::PostMessage( pMainWnd, WM_COMMAND, ID_LIBRARY_TREE_VIRTUAL, 0 );
	}
	else
		return FALSE;

	return TRUE;
}

BOOL CShareazaApp::SetClipboardText(const CString& strText)
{
	if ( g_hMainWnd == NULL || ! ::OpenClipboard( g_hMainWnd ) )
		return FALSE;

	EmptyClipboard();

	size_t nSize = ( strText.GetLength() + 1 ) * sizeof( WCHAR );
	if ( HANDLE hMem = GlobalAlloc( GMEM_MOVEABLE | GMEM_DDESHARE, nSize ) )
	{
		if ( LPVOID pMem = GlobalLock( hMem ) )
		{
			CopyMemory( pMem, (LPCTSTR)strText, nSize );
			GlobalUnlock( hMem );
			SetClipboardData( CF_UNICODETEXT, hMem );
		}
	}

	CloseClipboard();

	return TRUE;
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

BOOL LoadString(CString& str, UINT nID)
{
	if ( nID == 0 )
		return FALSE;
	return str.LoadString( nID );
}

CString LoadString(UINT nID)
{
	CString str;
	LoadString( str, nID );
	return str;
}

BOOL LoadSourcesString(CString& str, DWORD num, bool bFraction)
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

DWORD TimeFromString(LPCTSTR pszTime)
{
	// 2002-04-30T08:30Z

	if ( _tcslen( pszTime ) != 17 ) return 0;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return 0;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return 0;

	LPCTSTR psz;
	int nTemp;

	tm pTime = {};

	if ( _stscanf( pszTime, _T("%i"), &nTemp ) != 1 ) return 0;
	pTime.tm_year = nTemp - 1900;
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return 0;
	pTime.tm_mon = nTemp - 1;
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return 0;
	pTime.tm_mday = nTemp;
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return 0;
	pTime.tm_hour = nTemp;
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return 0;
	pTime.tm_min = nTemp;

	time_t tGMT = mktime( &pTime ), tSub;
	tm pGM = {};
	if ( tGMT == -1 ||
		gmtime_s( &pGM, &tGMT ) != 0 ||
		( tSub = mktime( &pGM ) ) == -1 )
	{
		return 0;
	}

	return DWORD( 2 * tGMT - tSub );
}

CString TimeToString(time_t tVal)
{
	tm time = {};
	CString str;
	if ( gmtime_s( &time, &tVal ) == 0 )
	{
		str.Format( _T("%.4i-%.2i-%.2iT%.2i:%.2iZ"),
			time.tm_year + 1900, time.tm_mon + 1, time.tm_mday,
			time.tm_hour, time.tm_min );
	}
	return str;
}

/////////////////////////////////////////////////////////////////////////////
// Time Management Functions (FILETIME)

BOOL TimeFromString(LPCTSTR pszTime, FILETIME* pTime)
{
	// 2002-04-30T08:30Z

	if ( _tcslen( pszTime ) != 17 ) return FALSE;
	if ( pszTime[4] != '-' || pszTime[7] != '-' ) return FALSE;
	if ( pszTime[10] != 'T' || pszTime[13] != ':' || pszTime[16] != 'Z' ) return FALSE;

	LPCTSTR psz;
	int nTemp;

	SYSTEMTIME pOut = {};

	if ( _stscanf( pszTime, _T("%i"), &nTemp ) != 1 ) return FALSE;
	pOut.wYear = WORD( nTemp );
	for ( psz = pszTime + 5 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return FALSE;
	pOut.wMonth = WORD( nTemp );
	for ( psz = pszTime + 8 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return FALSE;
	pOut.wDay = WORD( nTemp );
	for ( psz = pszTime + 11 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return FALSE;
	pOut.wHour = WORD( nTemp );
	for ( psz = pszTime + 14 ; *psz == '0' ; psz++ );
	if ( _stscanf( psz, _T("%i"), &nTemp ) != 1 ) return FALSE;
	pOut.wMinute = WORD( nTemp );

	return SystemTimeToFileTime( &pOut, pTime );
}

CString	TimeToString(FILETIME* pTime)
{
	SYSTEMTIME pOut;
	CString str;

	FileTimeToSystemTime( pTime, &pOut );

	str.Format( _T("%.4u-%.2u-%.2uT%.2u:%.2uZ"),
		pOut.wYear, pOut.wMonth, pOut.wDay,
		pOut.wHour, pOut.wMinute );

	return str;
}

BOOL LoadIcon(LPCTSTR szFilename, HICON* phSmallIcon, HICON* phLargeIcon, HICON* phHugeIcon, int nIcon)
{
	CString strIcon( szFilename );

	if ( phSmallIcon )
		*phSmallIcon = NULL;
	if ( phLargeIcon )
		*phLargeIcon = NULL;
	if ( phHugeIcon )
		*phHugeIcon = NULL;

	int nIndex = strIcon.ReverseFind( _T(',') );
	if ( nIndex != -1 )
	{
		if ( _stscanf( strIcon.Mid( nIndex + 1 ), _T("%i"), &nIcon ) == 1 )
		{
			strIcon = strIcon.Left( nIndex );
		}
	}
	else
		nIndex = 0;

	if ( strIcon.GetLength() < 3 )
		return FALSE;

	if ( strIcon.GetAt( 0 ) == _T('\"') &&
		 strIcon.GetAt( strIcon.GetLength() - 1 ) == _T('\"') )
		strIcon = strIcon.Mid( 1, strIcon.GetLength() - 2 );

	if ( phLargeIcon || phSmallIcon )
	{
		ExtractIconEx( strIcon, nIcon, phLargeIcon, phSmallIcon, 1 );
	}

	if ( phHugeIcon )
	{
		UINT nLoadedID;
		PrivateExtractIcons( strIcon, nIcon, 48, 48,
			phHugeIcon, &nLoadedID, 1, 0 );
	}

	return ( phLargeIcon && *phLargeIcon ) || ( phSmallIcon && *phSmallIcon ) ||
		( phHugeIcon && *phHugeIcon );
}

HICON LoadCLSIDIcon(LPCTSTR szCLSID)
{
	CString strPath;
	HKEY hKey;
	strPath.Format( _T("CLSID\\%s\\InProcServer32"), szCLSID );
	if ( RegOpenKeyEx( HKEY_CLASSES_ROOT, strPath, 0, KEY_READ, &hKey ) != ERROR_SUCCESS )
	{
		strPath.Format( _T("CLSID\\%s\\LocalServer32"), szCLSID );
		if ( RegOpenKeyEx( HKEY_CLASSES_ROOT, strPath, 0, KEY_READ, &hKey ) != ERROR_SUCCESS )
			return NULL;
	}

	DWORD dwType = REG_SZ, dwSize = MAX_PATH * sizeof( TCHAR );
	LONG lResult = RegQueryValueEx( hKey, _T(""), NULL, &dwType,
		(LPBYTE)strPath.GetBuffer( MAX_PATH ), &dwSize );
	strPath.ReleaseBuffer( dwSize / sizeof(TCHAR) );
	RegCloseKey( hKey );

	if ( lResult != ERROR_SUCCESS )
		return NULL;

	strPath.Trim( _T(" \"") );

	HICON hSmallIcon;
	if ( ! LoadIcon( strPath, &hSmallIcon, NULL, NULL ) )
		return NULL;

	return hSmallIcon;
}

HICON CreateMirroredIcon(HICON hIconOrig, BOOL bDestroyOriginal)
{
	HDC hdcScreen, hdcBitmap, hdcMask = NULL;
	HBITMAP hbm, hbmMask, hbmOld,hbmOldMask;
	BITMAP bm;
	ICONINFO ii;
	HICON hIcon = NULL;
	hdcBitmap = CreateCompatibleDC( NULL );
	if ( hdcBitmap )
	{
		hdcMask = CreateCompatibleDC( NULL );
		if( hdcMask )
		{
			SetLayout( hdcBitmap, LAYOUT_RTL );
			SetLayout( hdcMask, LAYOUT_RTL );
		}
		else
		{
			DeleteDC( hdcBitmap );
			hdcBitmap = NULL;
		}
	}
	hdcScreen = GetDC( NULL );
	if ( hdcScreen )
	{
		if ( hdcBitmap && hdcMask )
		{
			if ( hIconOrig )
			{
				if ( GetIconInfo( hIconOrig, &ii ) && GetObject( ii.hbmColor, sizeof(BITMAP), &bm ) )
				{
					// Do the cleanup for the bitmaps.
					DeleteObject( ii.hbmMask );
					DeleteObject( ii.hbmColor );
					ii.hbmMask = ii.hbmColor = NULL;
					hbm = CreateCompatibleBitmap( hdcScreen, bm.bmWidth, bm.bmHeight );
					if ( hbm != NULL )
					{
						hbmMask = CreateBitmap( bm.bmWidth, bm.bmHeight, 1, 1, NULL );
						if ( hbmMask != NULL )
						{
							hbmOld = (HBITMAP)SelectObject( hdcBitmap, hbm );
							hbmOldMask = (HBITMAP)SelectObject( hdcMask,hbmMask );
							DrawIconEx( hdcBitmap, 0, 0, hIconOrig, bm.bmWidth, bm.bmHeight, 0, NULL, DI_IMAGE );
							DrawIconEx( hdcMask, 0, 0, hIconOrig, bm.bmWidth, bm.bmHeight, 0, NULL, DI_MASK );
							SelectObject( hdcBitmap, hbmOld );
							SelectObject( hdcMask, hbmOldMask );
							// Create the new mirrored icon and delete bitmaps

							ii.hbmMask = hbmMask;
							ii.hbmColor = hbm;
							hIcon = CreateIconIndirect( &ii );
							DeleteObject( hbmMask );
						}
						DeleteObject( hbm );
					}
				}
			}
		}
		ReleaseDC( NULL, hdcScreen );
	}

	if ( hdcBitmap ) DeleteDC( hdcBitmap );
	if ( hdcMask ) DeleteDC( hdcMask );
	if ( hIcon && hIconOrig && bDestroyOriginal ) VERIFY( DestroyIcon( hIconOrig ) );
	if ( ! hIcon ) hIcon = hIconOrig;
	return hIcon;
}

HBITMAP CreateMirroredBitmap(HBITMAP hbmOrig)
{
	HDC hdc, hdcMem1, hdcMem2;
	HBITMAP hbm = NULL, hOld_bm1, hOld_bm2;
	BITMAP bm;
	if ( !hbmOrig ) return NULL;
	if ( !GetObject( hbmOrig, sizeof(BITMAP), &bm ) ) return NULL;

	hdc = GetDC( NULL );
	if ( hdc )
	{
		hdcMem1 = CreateCompatibleDC( hdc );
		if ( !hdcMem1 )
		{
			ReleaseDC( NULL, hdc );
			return NULL;
		}
		hdcMem2 = CreateCompatibleDC( hdc );
		if ( !hdcMem2 )
		{
			DeleteDC( hdcMem1 );
			ReleaseDC( NULL, hdc );
			return NULL;
		}
		hbm = CreateCompatibleBitmap( hdc, bm.bmWidth, bm.bmHeight );
		if (!hbm)
		{
			DeleteDC( hdcMem1 );
			DeleteDC( hdcMem2 );
			ReleaseDC( NULL, hdc );
			return NULL;
		}
		// Flip the bitmap.
		hOld_bm1 = (HBITMAP)SelectObject( hdcMem1, hbmOrig );
		hOld_bm2 = (HBITMAP)SelectObject( hdcMem2, hbm );
		SetLayout( hdcMem2, LAYOUT_RTL );
		BitBlt( hdcMem2, 0, 0, bm.bmWidth, bm.bmHeight, hdcMem1, 0, 0, SRCCOPY );
		SelectObject( hdcMem1, hOld_bm1 );
		SelectObject( hdcMem2, hOld_bm2 );
		DeleteDC( hdcMem1 );
		DeleteDC( hdcMem2 );
		ReleaseDC( NULL, hdc );
	}
	return hbm;
}

CString CShareazaApp::GetWindowsFolder() const
{
	CString sWindows;
	GetWindowsDirectory( sWindows.GetBuffer( MAX_PATH ), MAX_PATH );
	sWindows.ReleaseBuffer();
	return sWindows;
}

CString CShareazaApp::GetProgramFilesFolder64() const
{
	CString sProgramFiles;
	ExpandEnvironmentStrings( _T("%ProgramW6432%"), sProgramFiles.GetBuffer( MAX_PATH ), MAX_PATH );
	sProgramFiles.ReleaseBuffer();
	sProgramFiles.Trim();
	sProgramFiles.TrimRight( _T( "\\" ) );
	if ( ! sProgramFiles.IsEmpty() )
		return sProgramFiles;

	return GetProgramFilesFolder();
}

CString CShareazaApp::GetProgramFilesFolder() const
{
	CString sProgramFiles;
	if ( m_pfnSHGetFolderPathW )
	{
		HRESULT hr = m_pfnSHGetFolderPathW( NULL, CSIDL_PROGRAM_FILES, NULL, NULL, sProgramFiles.GetBuffer( MAX_PATH ) );
		sProgramFiles.ReleaseBuffer();
		if ( SUCCEEDED( hr ) && ! sProgramFiles.IsEmpty() )
			return sProgramFiles;
	}

	sProgramFiles = GetWindowsFolder().Left( 1 ) + _T(":\\Program Files");
	return sProgramFiles;
}

CString CShareazaApp::GetDocumentsFolder() const
{
	CString sDocuments;
	if ( m_pfnSHGetFolderPathW )
	{
		HRESULT hr = m_pfnSHGetFolderPathW( NULL, CSIDL_PERSONAL, NULL, NULL, sDocuments.GetBuffer( MAX_PATH ) );
		sDocuments.ReleaseBuffer();
		if ( SUCCEEDED( hr ) && ! sDocuments.IsEmpty() )
			return sDocuments;
	}

	sDocuments = CRegistry::GetString( _T("Shell Folders"), _T("Personal"),
		_T(""), _T("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer") );
	return sDocuments;
}

CString CShareazaApp::GetDownloadsFolder() const
{
	TCHAR szProfile[ MAX_PATH ] = {};
	if ( GetEnvironmentVariable( _T("USERPROFILE"), szProfile, MAX_PATH ) )
	{
		CString sDownloads( szProfile );
		sDownloads.TrimRight( _T( "\\" ) );
		return sDownloads + _T("\\Downloads");
	}

	return GetDocumentsFolder() + _T("\\") CLIENT_NAME_T _T(" Downloads");
}

CString CShareazaApp::GetAppDataFolder() const
{
	CString sAppData;
	if ( m_pfnSHGetFolderPathW )
	{
		HRESULT hr = m_pfnSHGetFolderPathW( NULL, CSIDL_APPDATA, NULL, NULL, sAppData.GetBuffer( MAX_PATH ) );
		sAppData.ReleaseBuffer();
		if ( SUCCEEDED( hr ) && ! sAppData.IsEmpty() )
			return sAppData;
	}

	sAppData = CRegistry::GetString( _T("Shell Folders"), _T("AppData"),
		_T(""), _T("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer") );
	return sAppData;
}

CString CShareazaApp::GetLocalAppDataFolder() const
{
	CString sLocalAppData;
	if ( m_pfnSHGetFolderPathW )
	{
		HRESULT hr = m_pfnSHGetFolderPathW( NULL, CSIDL_LOCAL_APPDATA, NULL, NULL, sLocalAppData.GetBuffer( MAX_PATH ) );
		sLocalAppData.ReleaseBuffer();
		if ( SUCCEEDED( hr ) && ! sLocalAppData.IsEmpty() )
			return sLocalAppData;
	}

	sLocalAppData = CRegistry::GetString( _T("Shell Folders"), _T("Local AppData"),
		_T(""), _T("Software\\Microsoft\\Windows\\CurrentVersion\\Explorer") );
	if ( ! sLocalAppData.IsEmpty() )
		return sLocalAppData;

	return GetAppDataFolder();
}
void CShareazaApp::OnRename(LPCTSTR pszSource, LPCTSTR pszTarget)
{
	LibraryBuilder.Remove( pszSource );

	Uploads.OnRename( pszSource, pszTarget );

	Downloads.OnRename( pszSource, pszTarget );
}

CString SafeFilename(CString strName, bool bPath)
{
	// Restore spaces
	strName.Replace( _T("%20"), _T(" ") );

	// Replace incompatible symbols
	for ( ;; )
	{
		int nChar = strName.FindOneOf( bPath ? _T("/:*?\"<>|") : _T("\\/:*?\"<>|") );

		if ( nChar == -1 )
			break;

		strName.SetAt( nChar, _T('_') );
	}

	// Path length not limited since "\\?\" prefix used everywhere

	return strName;
}

BOOL CreateDirectory(LPCTSTR szPath)
{
	CString strDir = szPath;

	DWORD dwAttr = ( strDir.GetLength() == 2 ) ?
		// Disk only
		GetFileAttributes( CString( _T("\\\\?\\") ) + strDir + _T("\\") ) :
		// Normal directory
		GetFileAttributes( CString( _T("\\\\?\\") ) + strDir );
	if ( ( dwAttr != INVALID_FILE_ATTRIBUTES ) &&
		( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) )
		return TRUE;

	for ( int nStart = 3; ; )
	{
		int nSlash = strDir.Find( _T('\\'), nStart );
		if ( ( nSlash == -1 ) || ( nSlash == strDir.GetLength() - 1 ) )
			break;
		CString strSubDir( strDir.Left( nSlash + 1 ) );
		dwAttr = GetFileAttributes( CString( _T("\\\\?\\") ) + strSubDir );
		if ( ( dwAttr == INVALID_FILE_ATTRIBUTES ) ||
			! ( dwAttr & FILE_ATTRIBUTE_DIRECTORY ) )
			if ( ! CreateDirectory( CString( _T("\\\\?\\") ) + strSubDir, NULL ) )
				return FALSE;
		nStart = nSlash + 1;
	}
	return CreateDirectory( CString( _T("\\\\?\\") ) + szPath, NULL );
}

BOOL DeleteFileEx(LPCTSTR szFileName, BOOL bShared, BOOL bToRecycleBin, BOOL bEnableDelayed)
{
	// Should be double zeroed long path
	CString strFileName = CString( _T("\\\\?\\") ) + szFileName;
	BOOL bLong;
	DWORD len = GetLongPathName( strFileName, NULL, 0 );
	if ( len )
	{
		bLong = TRUE;
	}
	else
	{
		len = lstrlen( strFileName );
		bLong = FALSE;
	}
	CAutoVectorPtr< TCHAR > szPath( new TCHAR[ len + 1 ] );
	if ( ! szPath )
		return FALSE;
	if ( bLong )
	{
		GetLongPathName( strFileName, szPath, len );
	}
	else
	{
		lstrcpy( szPath, strFileName );
	}
	szPath[ len ] = 0;

	if ( bShared )
	{
		// Stop uploads
		theApp.OnRename( szPath + 4, NULL );
	}

	DWORD dwAttr = GetFileAttributes( szPath );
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
				CString sJob;
				sJob.Format( _T("%d%d"), bShared, bToRecycleBin );
				theApp.WriteProfileString( _T("Delete"), szPath + 4, sJob );
			}
			return FALSE;
		}
	}

	// Cancel delayed deletion (if any)
	theApp.WriteProfileString( _T("Delete"), szPath + 4, NULL );

	return TRUE;
}

void PurgeDeletes()
{
	HKEY hKey = NULL;
	LSTATUS nResult = RegOpenKeyEx( HKEY_CURRENT_USER,
		REGISTRY_KEY _T("\\Delete"), 0, KEY_ALL_ACCESS, &hKey );
	if ( ERROR_SUCCESS == nResult )
	{
		CListCompat< CString > pRemove;
		for ( DWORD nIndex = 0 ; ; ++nIndex )
		{
			DWORD nPath = MAX_PATH * 2;
			TCHAR szPath[ MAX_PATH * 2 ] = {};
			DWORD nType;
			DWORD nMode = 8;
			TCHAR szMode[ 8 ] = {};
			nResult = RegEnumValue( hKey, nIndex, szPath, &nPath, 0,
				&nType, (LPBYTE)szMode, &nMode );
			if ( ERROR_SUCCESS != nResult )
				break;

			BOOL bShared = ( nType == REG_SZ ) && ( szMode[ 0 ] == '1' );
			BOOL bToRecycleBin = ( nType == REG_SZ ) && ( szMode[ 1 ] == '1' );
			if ( DeleteFileEx( szPath, bShared, bToRecycleBin, TRUE ) )
			{
				pRemove.push_back( szPath );
			}
		}

		while ( ! pRemove.IsEmpty() )
		{
			nResult = RegDeleteValue( hKey, pRemove.RemoveHead() );
		}

		nResult = RegCloseKey( hKey );
	}
}

CString LoadHTML(HINSTANCE hInstance, UINT nResourceID)
{
	CString strBody;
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
		DWORD nSize			= SizeofResource( hInstance, hRes );
		HGLOBAL hMemory		= LoadResource( hInstance, hRes );
		if ( hMemory )
		{
			LPCSTR pszInput	= (LPCSTR)LockResource( hMemory );
			if ( pszInput )
			{
				if ( bGZIP )
				{
					CBuffer buf;
					buf.Add( pszInput, nSize );
					if ( buf.Ungzip() )
					{
						int nWide = MultiByteToWideChar( 0, 0, (LPCSTR)buf.m_pBuffer, buf.m_nLength, NULL, 0 );
						LPTSTR pszOutput = strBody.GetBuffer( nWide + 1 );
						MultiByteToWideChar( 0, 0, (LPCSTR)buf.m_pBuffer, buf.m_nLength, pszOutput, nWide );
						pszOutput[ nWide ] = _T('\0');
						strBody.ReleaseBuffer();
					}
				}
				else
				{
					int nWide = MultiByteToWideChar( 0, 0, pszInput, nSize, NULL, 0 );
					LPTSTR pszOutput = strBody.GetBuffer( nWide + 1 );
					MultiByteToWideChar( 0, 0, pszInput, nSize, pszOutput, nWide );
					pszOutput[ nWide ] = _T('\0');
					strBody.ReleaseBuffer();
				}
			}
			FreeResource( hMemory );
		}
	}
	return strBody;
}

CString LoadRichHTML(UINT nResourceID, CString& strResponse, CShareazaFile* pFile)
{
	CString strBody = LoadHTML( GetModuleHandle( NULL ), nResourceID );

	bool bWindowsEOL = true;
	int nBreak = strBody.Find( _T("\r\n") );
	if ( nBreak == -1 )
	{
		nBreak = strBody.Find( _T("\n") );
		bWindowsEOL = false;
	}
	strResponse	= strBody.Left( nBreak + ( bWindowsEOL ? 2 : 1 ) );
	strBody = strBody.Mid( nBreak + ( bWindowsEOL ? 2 : 1 ) );

	for (;;)
	{
		int nStart = strBody.Find( _T("<%") );
		if ( nStart < 0 ) break;

		int nEnd = strBody.Find( _T("%>") );
		if ( nEnd < nStart ) break;

		CString strReplace = strBody.Mid( nStart + 2, nEnd - nStart - 2 );

		strReplace.TrimLeft();
		strReplace.TrimRight();

		if ( strReplace.CompareNoCase( _T("Client") ) == 0 )
			strReplace = MOD_CLIENT_NAME_T;
		else if ( strReplace.CompareNoCase( _T("SmartAgent") ) == 0 )
			strReplace = theApp.m_sSmartAgent;
		else if ( strReplace.CompareNoCase( _T("Name") ) == 0 )
			strReplace = pFile ? pFile->m_sName : _T("");
		else if ( strReplace.CompareNoCase( _T("SHA1") ) == 0 )
            strReplace = pFile ? pFile->m_oSHA1.toString() : _T("");
		else if ( strReplace.CompareNoCase( _T("URN") ) == 0 )
			strReplace = pFile ? pFile->m_oSHA1.toUrn() : _T("");
		else if ( strReplace.CompareNoCase( _T("Version") ) == 0 )
			strReplace = theApp.m_sVersion;
		else if ( strReplace.Find( _T("Neighbours") ) == 0 )
			strReplace = Neighbours.GetNeighbourList( strReplace.Right( strReplace.GetLength() - 11 ) );
		else if ( strReplace.CompareNoCase( _T("ListenIP") ) == 0 )
		{
			if ( Network.IsListening() )
			{
				strReplace.Format( _T("%s:%u"),
					(LPCTSTR)CString( inet_ntoa( Network.m_pHost.sin_addr ) ),
					htons( Network.m_pHost.sin_port ) );
			}
			else
				strReplace.Empty();
		}

		strBody = strBody.Left( nStart ) + strReplace + strBody.Mid( nEnd + 2 );
	}

	return strBody;
}

const struct
{
	LPCTSTR szPath;
	UINT	nID;
	LPCTSTR	szType;
	LPCTSTR	szContentType;
} WebResources [] =
{
	{ _T("/style.css"),		IDR_HTML_STYLE,		RT_GZIP,		_T("text/css") },
	{ _T("/header_1.png"),	IDR_HOME_HEADER_1,	RT_PNG,			_T("image/png") },
	{ _T("/header_2.png"),	IDR_HOME_HEADER_2,	RT_PNG,			_T("image/png") },
	{ _T("/favicon.ico"),	IDR_MAINFRAME,		RT_GROUP_ICON,	_T("image/x-icon") },
	{ NULL, NULL, NULL, NULL }
};

bool ResourceRequest(const CString& strPath, CBuffer& pResponse, CString& sHeader)
{
	bool ret = false;
	for ( int i = 0; WebResources[ i ].szPath; i++ )
	{
		if ( strPath.Compare( WebResources[ i ].szPath ) == 0 )
		{
			HMODULE hModule = ::GetModuleHandle( NULL );
			if ( HRSRC hRes = FindResource( hModule,
				MAKEINTRESOURCE( WebResources[ i ].nID ), WebResources[ i ].szType ) )
			{
				DWORD nSize			= SizeofResource( hModule, hRes );
				HGLOBAL hMemory		= LoadResource( hModule, hRes );
				if ( hMemory )
				{
					BYTE* pSource	= (BYTE*)LockResource( hMemory );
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
							DWORD dwTotalSize = sizeof( ICONDIR ) +
								sizeof( ICONDIRENTRY ) * piDir->idCount;
							pResponse.EnsureBuffer( dwTotalSize );
							CopyMemory( pResponse.m_pBuffer, piDir, sizeof( ICONDIR ) );

							GRPICONDIRENTRY* piDirEntry = (GRPICONDIRENTRY*)
								( pSource + sizeof( ICONDIR ) );

							// Find all subicons
							for ( WORD j = 0; j < piDir->idCount; j++ )
							{
								// pResponse.m_pBuffer may be changed
								ICONDIRENTRY* piEntry = (ICONDIRENTRY*)
									( pResponse.m_pBuffer + sizeof( ICONDIR ) );

								// Load subicon
								HRSRC hResIcon = FindResource( hModule, MAKEINTRESOURCE(
									piDirEntry[ j ].nID ), RT_ICON );
								if ( hResIcon )
								{
									DWORD nSizeIcon = SizeofResource( hModule, hResIcon );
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
						sHeader.Format(
							_T("Content-Type: %s\r\n"),
							WebResources[ i ].szContentType);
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

BOOL SaveIcon(HICON hIcon, CBuffer& oBuffer, int colors)
{
	ASSERT( hIcon );
	ASSERT( colors == -1 || colors == 1 || colors == 4 || colors == 8 || colors == 16 || colors == 24 || colors == 32 );

	ICONINFO ii = {};
	if ( ! GetIconInfo( hIcon, &ii ) )
		return FALSE;

	BITMAP biColor = {};
	if ( GetObject( ii.hbmColor, sizeof( BITMAP ), &biColor ) != sizeof( BITMAP ) )
		return FALSE;

	int cx = biColor.bmWidth;
	if ( colors == -1 )
		colors = biColor.bmBitsPixel;
	int palette = ( colors == 8 ) ? 256 : ( ( colors == 4 ) ? 16 : ( ( colors == 1 ) ? 2 : 0 ) );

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
	DWORD nImageSize = bih.bmiHeader.biSizeImage;

	// Calculate image size
	bih.bmiHeader.biBitCount = (WORD)colors;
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
	bih.bmiHeader.biBitCount = (WORD)colors;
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
		(BYTE)( ( cx < 256 ) ? cx : 0 ),
		(BYTE)( ( cx < 256 ) ? cx : 0 ),
		(BYTE)( ( colors < 8 ) ? ( 1 << colors ) : 0 ),
		0,
		1,
		(WORD)colors,
		sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * palette + nImageSize,
		sizeof( ICONDIR ) + sizeof( ICONDIRENTRY )
	};

	oBuffer.Add( &id, sizeof( ICONDIR ) );
	oBuffer.Add( &ide, sizeof( ICONDIRENTRY ) );
	oBuffer.Add( &bih, sizeof( BITMAPINFOHEADER ) + sizeof( RGBQUAD ) * palette );
	oBuffer.Add( pBuffer, nImageSize );

	return TRUE;
}

bool MarkFileAsDownload(const CString& sFilename)
{
	bool bSuccess = false;

	if ( Settings.Library.MarkFileAsDownload )
	{
		// Temporary clear R/O attribute
		BOOL bChanged = FALSE;
		DWORD dwOrigAttr = GetFileAttributes( CString( _T("\\\\?\\") ) + sFilename );
		if ( dwOrigAttr != INVALID_FILE_ATTRIBUTES && ( dwOrigAttr & FILE_ATTRIBUTE_READONLY ) )
			bChanged = SetFileAttributes( CString( _T("\\\\?\\") ) + sFilename, dwOrigAttr & ~FILE_ATTRIBUTE_READONLY );

		HANDLE hStream = CreateFile( CString( _T("\\\\?\\") ) + sFilename + _T(":Zone.Identifier"),
			GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

		if ( hStream == INVALID_HANDLE_VALUE )
		{
			HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + sFilename, GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS, NULL );

			if ( hFile != INVALID_HANDLE_VALUE )
			{
				hStream = CreateFile( CString( _T("\\\\?\\") ) + sFilename + _T(":Zone.Identifier"),
					GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
					NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				CloseHandle( hFile );
			}
		}

		if ( hStream != INVALID_HANDLE_VALUE )
		{
			DWORD dwWritten = 0;
			bSuccess = ( WriteFile( hStream, "[ZoneTransfer]\r\nZoneID=3\r\n", 26,
				&dwWritten, NULL ) && dwWritten == 26 );
			CloseHandle( hStream );
		}
		else
			TRACE( "MarkFileAsDownload() : CreateFile \"%s\" error %d\n", (LPCSTR)CT2A( sFilename ), GetLastError() );

		if ( bChanged )
			SetFileAttributes( CString( _T("\\\\?\\") ) + sFilename, dwOrigAttr );
	}
	return bSuccess;
}

bool LoadGUID(const CString& sFilename, Hashes::Guid& oGUID)
{
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + sFilename + _T(":") CLIENT_NAME_T _T(".GUID"),
			GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
			NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE )
		{
			Hashes::Guid oTmpGUID;
			DWORD dwReaded = 0;
			bSuccess = ( ReadFile( hFile, &*oTmpGUID.begin(), oTmpGUID.byteCount,
				&dwReaded, NULL ) && dwReaded == oTmpGUID.byteCount );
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

bool SaveGUID(const CString& sFilename, const Hashes::Guid& oGUID)
{
	bool bSuccess = false;
	if ( Settings.Library.UseFolderGUID )
	{
		Hashes::Guid oCurrentGUID;
		if ( LoadGUID( sFilename, oCurrentGUID ) && oCurrentGUID == oGUID )
			return true;

		// Temporary clear R/O attribute
		BOOL bChanged = FALSE;
		DWORD dwOrigAttr = GetFileAttributes( CString( _T("\\\\?\\") ) + sFilename );
		if ( dwOrigAttr != 0xffffffff && ( dwOrigAttr & FILE_ATTRIBUTE_READONLY ) )
			bChanged = SetFileAttributes( CString( _T("\\\\?\\") ) + sFilename, dwOrigAttr & ~FILE_ATTRIBUTE_READONLY );

		HANDLE hStream = CreateFile( CString( _T("\\\\?\\") ) + sFilename + _T(":") CLIENT_NAME_T _T(".GUID"),
			GENERIC_WRITE,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

		if ( hStream == INVALID_HANDLE_VALUE )
		{
			HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + sFilename, GENERIC_WRITE,
				FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
				OPEN_EXISTING,
				FILE_ATTRIBUTE_NORMAL | FILE_FLAG_BACKUP_SEMANTICS, NULL );

			if ( hFile != INVALID_HANDLE_VALUE )
			{
				hStream = CreateFile( CString( _T("\\\\?\\") ) + sFilename + _T(":") CLIENT_NAME_T _T(".GUID"),
					GENERIC_WRITE,
					FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
					NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
				CloseHandle( hFile );
			}
		}

		if ( hStream != INVALID_HANDLE_VALUE )
		{
			DWORD dwWritten = 0;
			bSuccess = ( WriteFile( hStream, &*oGUID.begin(), oGUID.byteCount,
				&dwWritten, NULL ) && dwWritten == oGUID.byteCount );
			CloseHandle( hStream );
		}

		if ( bChanged )
			SetFileAttributes( CString( _T("\\\\?\\") ) + sFilename, dwOrigAttr );
	}
	return bSuccess;
}

// BrowseCallbackProc - BrowseForFolder callback function
static int CALLBACK BrowseCallbackProc(HWND hWnd, UINT uMsg, LPARAM lParam, LPARAM lpData)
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
			TCHAR szDir[ MAX_PATH ] = {};
			BOOL bResult = SHGetPathFromIDList( (LPITEMIDLIST)lParam, szDir );
			if ( bResult )
			{
				// Fail if folder not accessible
				bResult = ( _taccess( szDir, 4 ) == 0 );
				if ( bResult )
				{
					// Fail if pidl is a link
					SHFILEINFO sfi = {};
					bResult = ( SHGetFileInfo( (LPCTSTR)lParam, 0, &sfi, sizeof( sfi ),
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
CString BrowseForFolder(UINT nTitle, LPCTSTR szInitialPath, HWND hWnd)
{
	CString strTitle;
	LoadString( strTitle, nTitle );
	return BrowseForFolder( strTitle, szInitialPath, hWnd );
}

// Displays a dialog box enabling the user to select a Shell folder
CString BrowseForFolder(LPCTSTR szTitle, LPCTSTR szInitialPath, HWND hWnd)
{
	// Get last used folder
	static TCHAR szDefaultPath[ MAX_PATH ] = {};
	if ( ! szInitialPath || ! *szInitialPath )
	{
		if ( ! *szDefaultPath )
			_tcsncpy_s( szDefaultPath, MAX_PATH, (LPCTSTR)theApp.GetDocumentsFolder(), MAX_PATH - 1 );
		szInitialPath = szDefaultPath;
	}

	TCHAR szDisplayName[ MAX_PATH ] = {};
	BROWSEINFO pBI = {};
	pBI.hwndOwner = hWnd ? hWnd : g_hMainWnd;
	pBI.pszDisplayName = szDisplayName;
	pBI.lpszTitle = szTitle;
	pBI.ulFlags = BIF_RETURNONLYFSDIRS | BIF_EDITBOX | BIF_NEWDIALOGSTYLE;
	pBI.lpfn = BrowseCallbackProc;
	pBI.lParam = (LPARAM)szInitialPath;
	LPITEMIDLIST pPath = SHBrowseForFolder( &pBI );
	if ( pPath == NULL )
		return CString();

	TCHAR szPath[ MAX_PATH ] = {};
	BOOL bResult = SHGetPathFromIDList( pPath, szPath );

	ILFree( pPath );

	if ( ! bResult )
		return CString();

	// Save last used folder
	_tcsncpy_s( szDefaultPath, MAX_PATH, szPath, MAX_PATH - 1 );

	return CString( szPath );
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
__int8 GetRandomNum<__int8>(const __int8& min, const __int8& max)
{
	return (__int8)GetRandomNum<unsigned __int8>( min, max );
}

template <>
__int16 GetRandomNum<__int16>(const __int16& min, const __int16& max)
{
	return (__int16)GetRandomNum<unsigned __int16>( min, max );
}

template <>
__int32 GetRandomNum<__int32>(const __int32& min, const __int32& max)
{
	return (__int32)GetRandomNum<unsigned __int32>( min, max );
}

template <>
__int64 GetRandomNum<__int64>(const __int64& min, const __int64& max)
{
	return (__int64)GetRandomNum<unsigned __int64>( min, max );
}

INT_PTR MsgBox(LPCTSTR lpszText, UINT nType, UINT nIDHelp, DWORD* pnDefault, DWORD nTimer)
{
	if ( pnDefault != NULL )
		*pnDefault = MB_OK;
	// MFC 移除阶段 6：原 AfxMessageBox 由 MFC 静态库提供，改为直接调 Win32 MessageBox。
	return ::MessageBox( g_hMainWnd, lpszText, CLIENT_NAME_T, nType );
}

INT_PTR MsgBox(UINT nIDPrompt, UINT nType, UINT nIDHelp, DWORD* pnDefault, DWORD nTimer)
{
	return MsgBox( LoadString( nIDPrompt ), nType, nIDHelp, pnDefault, nTimer );
}

/////////////////////////////////////////////////////////////////////////////
// Headless URL handling and AddDownload API
// 原 MFC 版 WM_URL 由 CURLActionDlg 弹窗询问用户“下载/搜索/打开”；无界面版直接执行默认动作。

static BOOL PrepareTargetFolder(CString& strDir)
{
	if ( strDir.IsEmpty() )
		return FALSE;

	TCHAR szFull[ MAX_PATH * 4 ];
	DWORD nFull = ::GetFullPathName( strDir, _countof( szFull ), szFull, NULL );
	if ( nFull > 0 && nFull < _countof( szFull ) )
		strDir = szFull;

	while ( strDir.GetLength() > 3 &&
		( strDir.GetAt( strDir.GetLength() - 1 ) == _T( '\\' ) ||
		  strDir.GetAt( strDir.GetLength() - 1 ) == _T( '/' ) ) )
		strDir = strDir.Left( strDir.GetLength() - 1 );

	if ( ::PathIsDirectory( strDir ) )
		return TRUE;

	int nError = ::SHCreateDirectoryEx( NULL, strDir, NULL );
	return ( nError == ERROR_SUCCESS || nError == ERROR_ALREADY_EXISTS || nError == ERROR_FILE_EXISTS );
}

static BOOL AddParsedDownload(CShareazaURL* pURL, LPCTSTR pszDestDir)
{
	if ( pURL == NULL )
		return FALSE;

	switch ( pURL->m_nAction )
	{
	case CShareazaURL::uriDownload:
	case CShareazaURL::uriSource:
		{
			CString strTarget;
			if ( pszDestDir != NULL && *pszDestDir != 0 )
			{
				strTarget = pszDestDir;
				if ( ! PrepareTargetFolder( strTarget ) )
				{
					theApp.Message( MSG_WARNING, _T("AddDownload: cannot create target folder \"%s\"."), pszDestDir );
					strTarget.Empty();
				}
			}

			if ( ! Network.IsWellConnected() )
				Network.Connect( TRUE );

			CDownload* pDownload = Downloads.Add( *pURL, TRUE,
				strTarget.IsEmpty() ? NULL : (LPCTSTR)strTarget );
			if ( pDownload == NULL )
			{
				theApp.Message( MSG_ERROR, _T("AddDownload: failed to add download.") );
				return FALSE;
			}

			theApp.Message( MSG_NOTICE, _T("AddDownload: \"%s\""), (LPCTSTR)pDownload->GetDisplayName() );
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
		DiscoveryServices.Add( pURL->m_sURL, (CDiscoveryService::Type)(int)pURL->m_nSize, pURL->m_nProtocol );
		return TRUE;

	case CShareazaURL::uriHost:
		Network.ConnectTo( pURL->m_sName, pURL->m_nPort, pURL->m_nProtocol );
		return TRUE;

	default:
		break;
	}

	return FALSE;
}

static BOOL AddDownloadString(const CString& strURL, const CString& strDestDir)
{
	if ( strURL.IsEmpty() )
		return FALSE;

	CAutoPtr< CShareazaURL > pURL( new CShareazaURL() );
	if ( ! pURL || ! pURL->Parse( strURL ) )
	{
		theApp.Message( MSG_NOTICE, IDS_URL_PARSE_ERROR );
		return FALSE;
	}

	return AddParsedDownload( pURL, strDestDir.IsEmpty() ? NULL : (LPCTSTR)strDestDir );
}

static CString NativeStringFromAnsiOrUtf8(const char* pszText)
{
	CString strResult;
	if ( pszText == NULL || *pszText == 0 )
		return strResult;

	const int nLength = (int)strlen( pszText );
	UINT nCodePage = CP_UTF8;
	DWORD nFlags = MB_ERR_INVALID_CHARS;
	int nWide = ::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, NULL, 0 );
	if ( nWide <= 0 )
	{
		nCodePage = CP_ACP;
		nFlags = 0;
		nWide = ::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, NULL, 0 );
	}
	if ( nWide <= 0 )
		return strResult;

	LPWSTR pszBuf = strResult.GetBuffer( nWide );
	::MultiByteToWideChar( nCodePage, nFlags, pszText, nLength, pszBuf, nWide );
	strResult.ReleaseBuffer( nWide );
	return strResult;
}

extern "C" __declspec(dllexport) BOOL AddDownload(const char* url, const char* destdir)
{
	if ( url == NULL || *url == 0 )
		return FALSE;

	const CString strURL = NativeStringFromAnsiOrUtf8( url );
	if ( strURL.IsEmpty() )
		return FALSE;

	const CString strDestDir = NativeStringFromAnsiOrUtf8( destdir );
	return AddDownloadString( strURL, strDestDir );
}

/////////////////////////////////////////////////////////////////////////////
// MFC 移除 phase 0：进程入口
// 原由 MFC 静态库的 AfxWinMain 提供（依赖 CWinApp 继承和 CRuntimeClass 链表）。
// CShareazaApp 不再继承 CWinApp 后，需要自己提供入口。
//
// 调用序列：InitInstance() → Run()（内部自己会在 WM_QUIT 时调 ExitInstance）

extern "C" INT WINAPI _tWinMain(HINSTANCE hInstance, HINSTANCE /*hPrevInstance*/, LPTSTR lpCmdLine, int nCmdShow)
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
