#pragma once

#include "Resource.h"
#include "ComObject.h"

class CBuffer;

class CShareazaFile;


class __declspec(novtable) CLogMessage
{
public:
	CLogMessage(uint16_t nType, const CString& strLog) : m_strLog( strLog ), m_nType( nType ), m_Time( CTime::GetCurrentTime() ) {}
	CString m_strLog;
	uint16_t	m_nType;
	CTime	m_Time;
};

typedef CListCompat< CLogMessage* > CLogMessageList;


// MFC 移除阶段 6：CCommandLineInfo 的最小等价实现（替换 MFC 同名基类）。
// 语义对齐 MFC appcore.cpp：默认 m_nShellCommand=FileNew、m_bShowSplash=TRUE；
// ParseParamFlag 识别打印/DDE/嵌入/自动化开关（OLE 开关不再存在，
// 对应分支仅保留命令状态设置）；最后一个参数到达时 FileNew+文件名 → FileOpen。
class CRazaCommandLineInfo
{
public:
	CRazaCommandLineInfo();
	virtual ~CRazaCommandLineInfo() {}

	virtual void ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast);

	BOOL m_bShowSplash;
	BOOL m_bRunEmbedded;
	BOOL m_bRunAutomated;
	enum
	{
		FileNew, FileOpen, FilePrint, FilePrintTo, FileDDE, FileDDENoShow,
		RestartByRestartManager, FileNothing = -1
	} m_nShellCommand;
	CString m_strFileName;
	CString m_strPrinterName;
	CString m_strDriverName;
	CString m_strPortName;
	CString m_strRestartIdentifier;

protected:
	void ParseParamFlag(const char* pszParam);
	void ParseParamNotFlag(const TCHAR* pszParam);
	void ParseLast(BOOL bLast);
};

class CShareazaCommandLineInfo : public CRazaCommandLineInfo
{
public:
	CShareazaCommandLineInfo();

	virtual void ParseParam(const TCHAR* pszParam, BOOL bFlag, BOOL bLast);

	BOOL	m_bTray;
	BOOL	m_bNoSplash;
	BOOL	m_bNoAlphaWarning;
	INT		m_nGUIMode;
	BOOL	m_bHelp;
	CString	m_sTask;
	BOOL	m_bWait;
	CString	m_sDestDir;	// -destdir <path>: target folder for AddDownload (URL/magnet on command line)

private:
	CShareazaCommandLineInfo(const CShareazaCommandLineInfo&);
	CShareazaCommandLineInfo& operator=(const CShareazaCommandLineInfo&);
};


// MFC 移除阶段 3.3：CShareazaApp 不再继承 CWinApp，改为普通类。
// DECLARE_DYNAMIC / DECLARE_MESSAGE_MAP 一并去除；Run()/InitInstance()/ExitInstance()
// 仍保留为普通成员函数，_tWinMain 入口在 Shareaza.cpp 底部手动提供。
// 传输层仅通过 theApp 访问普通成员（m_hCryptProv/m_nVersion/m_bLive 等），无 MFC 依赖。
class CShareazaApp
{
public:
	CShareazaApp();
	virtual ~CShareazaApp();

	HANDLE				m_pMutex;
	CRazaMutex				m_pSection;
	uint16_t				m_nVersion[4];
	uint8_t				m_pBTVersion[4];			// SZxx
	CString				m_sVersion;					// x.x.x.x
	CString				m_sVersionLong;				// x.x.x.x Release/Debug 32-bit/64-bit (rXXXX date)
	CString				m_sSmartAgent;				// Shareaza x.x.x.x
	CString				m_sBuildDate;
	CString				m_strBinaryPath;			// Shareaza.exe path
	uint8_t				m_nFontQuality;
	// MFC 移除阶段 3.3：m_pSafeWnd/m_bBusy 已移除，主窗口句柄统一由全局 g_hMainWnd 承载
	volatile bool		m_bInteractive;				// Shareaza begins initialization
	volatile bool		m_bLive;					// Shareaza fully initialized
	volatile bool		m_bClosing;					// Shareaza begins closing
	bool				m_bIsServer;				// Is OS a Server version
	bool				m_bIsWin2000;				// Is OS Windows 2000
	bool				m_bIsVistaOrNewer;			// Is OS Vista or newer
	bool				m_bIs7OrNewer;				// Is OS 7 or newer
	bool				m_bLimitedConnections;		// Networking is limited (XP SP2)
	BOOL				m_bMenuWasVisible;			// For the menus in media player window
	uint32_t				m_nLastInput;				// Time of last input event (in secs)
	
	CShareazaCommandLineInfo m_cmdInfo;				// Command-line options

	// Cryptography Context handle
	HCRYPTPROV			m_hCryptProv;

	// Kernel functions
	HRESULT		(WINAPI *m_pRegisterApplicationRestart)( __in_opt PCWSTR pwzCommandline, __in uint32_t dwFlags );

	// For themes functions
	HINSTANCE			m_hTheme;
	HRESULT		(WINAPI *m_pfnSetWindowTheme)(HWND, LPCWSTR, LPCWSTR);
	BOOL		(WINAPI *m_pfnIsThemeActive)(VOID);
	HANDLE		(WINAPI *m_pfnOpenThemeData)(HWND, LPCWSTR);
	HRESULT		(WINAPI *m_pfnCloseThemeData)(HANDLE);
	HRESULT		(WINAPI *m_pfnDrawThemeBackground)(HANDLE, HDC, int32_t, int32_t, const RECT*, const RECT*);
	HRESULT		(WINAPI *m_pfnGetThemeSysFont)(HTHEME, int32_t, __out LOGFONTW* );

	// Shell functions
	HINSTANCE			m_hShlWapi;
	BOOL		(WINAPI *m_pfnAssocIsDangerous)(LPCWSTR);

	HINSTANCE			m_hShell32;
	HRESULT		(WINAPI *m_pfnSHGetFolderPathW)(__reserved HWND hwnd, __in int32_t csidl, __in_opt HANDLE hToken, __in uint32_t dwFlags, __out_ecount(MAX_PATH) LPWSTR pszPath);
	HRESULT		(WINAPI *m_pfnSetCurrentProcessExplicitAppUserModelID)(__in PCWSTR pszAppID);

	HINSTANCE			m_hUser32;
	BOOL		(WINAPI *m_pfnChangeWindowMessageFilter)(UINT message, uint32_t dwFlag);
	BOOL		(WINAPI *m_pfnShutdownBlockReasonCreate)(_In_ HWND hWnd, _In_ LPCWSTR pwszReason);
	BOOL		(WINAPI *m_pfnShutdownBlockReasonDestroy)(_In_ HWND hWnd);

	HINSTANCE			m_hLibGFL;

	HINSTANCE			CustomLoadLibrary(LPCTSTR);
	HWND				SafeMainWnd() const;
	BOOL				InternalURI(LPCTSTR pszURI);

	// Logging functions
	CLogMessageList		m_oMessages;	// Log temporary storage
	CRazaCriticalSection	m_csMessage;	// m_oMessages guard
	bool				IsLogDisabled(uint16_t nType) const;
	void				ShowStartupText();
	void				Message(uint16_t nType, UINT nID, ...);
	void				Message(uint16_t nType, LPCTSTR pszFormat, ...);
	// Log to file and to system window
	void				PrintMessage(uint16_t nType, const CString& strLog);

	void				SplashStep(LPCTSTR pszMessage = NULL, int32_t nMax = 0, bool bClosing = false);
	void				SplashAbort();

	// MFC 移除 phase 0：OpenDocumentFile 是 CWinApp 文档/视图入口，已随 ProcessShellCommand 移除
	// virtual CDocument*	OpenDocumentFile(LPCTSTR lpszFileName);
	// Open file or url (generic function)
	BOOL				Open(LPCTSTR lpszFileName, BOOL bDoIt, BOOL bDispay = FALSE);
	// Show file in Library
	BOOL				DisplayFile(LPCTSTR lpszFileName, BOOL bDoIt);
	// Open host list file
	BOOL				OpenImport(LPCTSTR lpszFileName, BOOL bDoIt);
	// Open .url file
	BOOL				OpenInternetShortcut(LPCTSTR lpszFileName, BOOL bDoIt);
	// Open .torrent file
	BOOL				OpenTorrent(LPCTSTR lpszFileName, BOOL bDoIt);
	// Open URL
	BOOL				OpenURL(LPCTSTR lpszFileName, BOOL bDoIt, BOOL bSilent = FALSE);
	// Open Shareaza Download file
	BOOL				OpenDownload(LPCTSTR lpszFileName, BOOL bDoIt);

	CString				GetWindowsFolder() const;
	CString				GetProgramFilesFolder64() const;
	CString				GetProgramFilesFolder() const;
	CString				GetDocumentsFolder() const;
	CString				GetDownloadsFolder() const;
	CString				GetAppDataFolder() const;
	CString				GetLocalAppDataFolder() const;

	// Rename, delete or release file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	void				OnRename(LPCTSTR strSource, LPCTSTR pszTarget = (LPCTSTR)1);

	// Copy text to clipboard (Unicode)
	BOOL SetClipboardText(const CString& strText);

	// MFC 移除 phase 0：GetProfileString/WriteProfileString 原是 CWinApp 成员，
	// 现改为普通函数。读写路径 HKCU\Software\Shareaza\Shareaza\<section>\<key>
	CString				GetProfileString(LPCTSTR lpszSection, LPCTSTR lpszEntry, LPCTSTR lpszDefault = NULL);
	BOOL				WriteProfileString(LPCTSTR lpszSection, LPCTSTR lpszEntry, LPCTSTR lpszValue = NULL);

	// MFC 移除 phase 0：LoadIcon/LoadCursor 原是 CWinApp 资源加载函数
	HICON				LoadIcon(UINT nIcon);
	HCURSOR				LoadCursor(UINT nCursor);

	// MFC 移除 phase 0：InitInstance/ExitInstance/Run 原是 CWinApp 虚函数 override，
	// 现在改为 public 普通成员——自由函数入口 _tWinMain 直接调用。
	BOOL				InitInstance();
	int32_t					ExitInstance();
	int32_t					Run();

protected:
	void				WinHelp(DWORD_PTR dwData, UINT nCmd = HELP_CONTEXT);
	void				AddToRecentFileList(LPCTSTR lpszPathName);

	void				InitResources();	// Initialize Shareaza version, system info, load DLLs, etc.
	//void				InitFonts();		// Create default fonts
	BOOL				ParseCommandLine();	// Parse and execute command-line

#ifdef SHAREAZA_HAVE_BUGSPLAT
	MiniDmpSender* mpSender;
#endif

private:
	CShareazaApp(const CShareazaApp&);
	CShareazaApp& operator=(const CShareazaApp&);
};

extern CShareazaApp			theApp;						// Shareaza Application
extern SYSTEM_INFO			System;						// System Information


//
// Utility Functions
//

// Detect Administrative privileges
BOOL IsRunAsAdmin();

// Root data directory used by the application (always <workspace>\AppData)
CString GetShareazaAppDataPath();

// Post message to main window in safe way
BOOL PostMainWndMessage(UINT Msg, WPARAM wParam = NULL, LPARAM lParam = NULL);

// MFC 移除阶段 3.0：全局主窗口句柄，替代 AfxGetMainWnd()/SafeMainWnd() 的逐步迁移载体
extern HWND g_hMainWnd;

BOOL	LoadString(CString& str, UINT nID);
CString	LoadString(UINT nID);
BOOL	LoadSourcesString(CString& str, uint32_t num, bool bFraction=false);

uint32_t	TimeFromString(LPCTSTR psz);
CString	TimeToString(time_t tVal);
BOOL	TimeFromString(LPCTSTR psz, FILETIME* pTime);
CString	TimeToString(FILETIME* pTime);

// Load 16x16, 32x32, 48x48 icons from .ico, .exe, .dll files
BOOL LoadIcon(LPCTSTR szFilename, HICON* phSmallIcon, HICON* phLargeIcon, HICON* phHugeIcon, int32_t nIcon = 0);
// Load 16x16 icon from module pointed by its CLSID
HICON LoadCLSIDIcon(LPCTSTR szCLSID);
// Create mirrored icon. Returns:
// mirrored icon (original destroyed if needed) if succeed or original icon otherwise
HICON	CreateMirroredIcon(HICON hIconOrig, BOOL bDestroyOriginal = TRUE);
HBITMAP	CreateMirroredBitmap(HBITMAP hbmOrig);

// Add a download from an URL (magnet:, ed2k:, http://, ftp://, btc://, foxy: etc.).
// url     - URL string (UTF-8, falls back to ANSI if not valid UTF-8)
// destdir - optional target folder for the completed file(s), NULL/empty = default
// Returns TRUE if the URL parsed and the download was added to the queue.
extern "C" __declspec(dllexport) BOOL AddDownload(const char* url, const char* destdir);

//LRESULT CALLBACK KbdHook(int nCode, WPARAM wParam, LPARAM lParam);
//LRESULT CALLBACK MouseHook(int nCode, WPARAM wParam, LPARAM lParam);

// Generate safe file name for file system (bPath == true - allow path i.e. "\" symbol)
CString SafeFilename(CString strName, bool bPath = false);

// Create directory. If one or more of the intermediate folders do not exist, they are created as well.
BOOL CreateDirectory(LPCTSTR szPath);

// Delete file in many ways
BOOL DeleteFileEx(LPCTSTR szFileName, BOOL bShared, BOOL bToRecycleBin, BOOL bEnableDelayed);

// Delete postponed file
void PurgeDeletes();

// Loads RT_HTML or RT_GZIP resource as string
CString LoadHTML(HINSTANCE hInstance, UINT nResourceID);
CString LoadRichHTML(UINT nResourceID, CString& strResponse, CShareazaFile* pFile = NULL);

// Save icon in .ico-format to buffer
BOOL SaveIcon(HICON hIcon, CBuffer& oBuffer, int32_t colors = -1);

// Loads well-known resource for HTTP-uploading
bool ResourceRequest(const CString& strPath, CBuffer& pResponse, CString& sHeader);

// Mark file as downloaded from Internet (using NTFS stream)
bool MarkFileAsDownload(const CString& sFilename);

// Load GUID from NTFS stream of file
bool LoadGUID(const CString& sFilename, Hashes::Guid& oGUID);

// Save GUID to NTFS stream of file
bool SaveGUID(const CString& sFilename, const Hashes::Guid& oGUID);

// Get Win32 API error description
CString GetErrorString(uint32_t dwError = GetLastError());

// Show message box using GetErrorString() message
void ReportError(uint32_t dwError = GetLastError());

// Displays a dialog box enabling the user to select a Shell folder
CString BrowseForFolder(UINT nTitle, LPCTSTR szInitialPath = NULL, HWND hWnd = NULL);
CString BrowseForFolder(LPCTSTR szTitle, LPCTSTR szInitialPath = NULL, HWND hWnd = NULL);

// Do message loop
void SafeMessageLoop();

// Detect full screen application
BOOL IsUserUsingFullscreen();

struct CompareNums
{
	bool operator()(uint16_t lhs, uint16_t rhs) const
	{
		return lhs > rhs;
	}
};

// Use with whole numbers only

template <typename T>
inline T GetRandomNum(const T& min, const T& max)
{
	if ( theApp.m_hCryptProv != 0 )
	{
		T nRandom = 0;
		if ( CryptGenRandom( theApp.m_hCryptProv, sizeof( T ), (uint8_t*)&nRandom ) )
			return static_cast< T >( (double)nRandom  * ( (double)max - (double)min + 1 ) / ( (double)static_cast< T >( -1 ) + 1 ) + min );
	}

	// Fallback to non-secure method
	return static_cast< T >( (double)rand() * ( max - min + 1 ) / ( (double)RAND_MAX + 1 ) + min );
}

template <>
int8_t GetRandomNum<int8_t>(const int8_t& min, const int8_t& max);

template <>
int16_t GetRandomNum<int16_t>(const int16_t& min, const int16_t& max);

template <>
int32_t GetRandomNum<int32_t>(const int32_t& min, const int32_t& max);

template <>
int64_t GetRandomNum<int64_t>(const int64_t& min, const int64_t& max);

#define WM_WINSOCK			(WM_APP+101)	// Winsock messages proxy to Network object ( used by WSAAsyncGetHostByName() function )
#define WM_TRAY				(WM_APP+104)	// Tray icon notification ( WPARAM: unused, LPARAM: uMouseMessage )
#define WM_URL				(WM_APP+105)	// Open URL ( WPARAM: CShareazaURL* pURL, LPARAM: unused )
#define WM_SKINCHANGED		(WM_APP+106)	// Skin change ( WPARAM: unused, LPARAM: unused )
#define WM_OPENSEARCH		(WM_APP+108)	// Open new search ( WPARAM: CQuerySearch* pSearch, LPARAM: unused )
#define WM_LIBRARYSEARCH	(WM_APP+110)	// Start file library search ( WPARAM: LPTSTR pszSearch, LPARAM: unused )
#define WM_PLAYFILE			(WM_APP+111)	// Play file by media system ( WPARAM: TRISTATE bForcePlay - TRI_TRUE - force play, TRI_FALSE - force enqueue, LPARAM: CString* pFilename )
#define WM_SETALPHA			(WM_APP+113)	// Increase/decrease main window transparency ( WPARAM: 0 - to decrease or 1 - to increase, LPARAM: unused )
#define WM_METADATA			(WM_APP+114)	// Set/clear library meatapanel data and status message ( WPARAM: CMetaPanel* pPanelData, LPARAM: LPCTSTR pszMessage )
#define WM_SANITY_CHECK		(WM_APP+115)	// Run allsystem check against banned hosts ( WPARAM: unused, LPARAM: unused )
#define WM_NOWUPLOADING		(WM_APP+117)	// New upload notification ( WPARAM: unused, LPARAM: CString* pFilename )
#define WM_TORRENT			(WM_APP+118)	// Open torrent file ( WPARAM: LPTSTR szFilename, LPARAM: unused )
#define WM_IMPORT			(WM_APP+119)	// Import hub list file ( WPARAM: LPTSTR szFilename, LPARAM: unused )

// WM_COPYDATA types
#define COPYDATA_SCHEDULER	0				// Scheduler task ( lpData: LPCTSTR szTaskData - encoded string )
#define COPYDATA_OPEN		1				// Open file ( lpData: LPCTSTR szFilename - file name or URL )
#define COPYDATA_ADDDOWNLOAD	2			// Add download ( lpData: url\0destdir\0 - UTF-16 string pair )

#define ID_PLUGIN_FIRST	27000
#define ID_PLUGIN_LAST	27999

#define WM_COPYGLOBALDATA	0x0049			// Undocumented way for drag-n-drop

#define PANEL_WIDTH			200				// Left panel default size in pixels (Home, Search, IRC tabs)
#define THUMB_STORE_SIZE	128				// Thumbnail dimensions (128x128 px)

#define HTTP_HEADER_MAX_LINE	(256 * 1024)// Maximum allowed size of single HTTP-header line (256 Kb)


// Client's name
#define CLIENT_NAME			"Shareaza"
#define CLIENT_NAME_T		_T( CLIENT_NAME )

#define MOD_CLIENT_NAME_T	_T("i") CLIENT_NAME_T

// Client's main window class name
#define CLIENT_HWND			CLIENT_NAME_T _T("MainWnd")

// Client's settings key
#define REGISTRY_KEY		_T("Software\\") CLIENT_NAME_T _T("\\") CLIENT_NAME_T

// Network ID stuff

// 4 Character vendor code (used on G1, G2)
// BEAR, LIME, RAZA, RAZB, etc
#define VENDOR_CODE			"RAZI"

// ed2k client ID number.
// 0 = eMule, 1 = cDonkey, 4 = old Shareaza alpha/beta/mod/fork, 0x28 (40) = Shareaza, 0xcb (203) = ShareazaPlus with RazaCB core, etc
#define ED2K_CLIENT_ID		41

// 2 Character BT peer-id code
// SZ = Shareaza, S~ = old Shareaza alpha/beta , CB = ShareazaPlus with RazaCB core, AZ = Azureus, etc
#define BT_ID1				'i'
#define BT_ID2				'S'

#define WEB_SITE			"https://github.com/ansani/Shareaza/releases"
#define WEB_SITE_T			_T( WEB_SITE )
#define CONNECTION_SITE_T	_T("https://connectiontest.kirurusec.com/")

// URLs used by Shareaza
// -----------------------------------------------------------------------
// ID					URL								Notes
// -----------------------------------------------------------------------
//
// Help
//
// ID_HELP_FAQ		help/?faq
// ID_HELP_TEST		help/test/?port=x&lang=x&Version=x.x.x.x
//
// Help/Guides
//
// ID_HELP_GUIDE	help/?guide
// ID_HELP_ROUTER	help/?router
// ID_HELP_SECURITY	help/?security
// ID_HELP_CODEC	help/?codec
//
// Help/Websites
//
// ID_HELP_HOMEPAGE	?Version=x.x.x.x
// ID_HELP_FORUMS	help/?forum
// ID_HELP_UPDATE	help/update/?Version=x.x.x.x			unused
// ID_HELP_WEB_1	help/external/?link1					unused
// ID_HELP_WEB_2	help/external/?link1					unused
// ID_HELP_WEB_3	help/external/?link1					unused
// ID_HELP_WEB_4	help/external/?link1					unused
// ID_HELP_WEB_5	help/external/?link1					unused
// ID_HELP_WEB_6	help/external/?link1					Skin Guide
//
// ID_HELP_TORRENT	help/?torrentencoding					Torrent Encoding Help
// -				?id=support								BugTrap


// Drag-n-drop stuff

#define MAX_DRAG_SIZE		256
#define MAX_DRAG_SIZE_2		(MAX_DRAG_SIZE/2)
#define DRAG_COLOR_KEY		(RGB(250,255,250))	// Light-green
#define DRAG_HOVER_TIME		1000				// Dragging mouse press button after X ms

extern const LPCTSTR RT_BMP;
extern const LPCTSTR RT_JPEG;
extern const LPCTSTR RT_PNG;
extern const LPCTSTR RT_GZIP;
