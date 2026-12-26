#pragma once

#include "Resource.h"
#include "ComObject.h"

#include <atomic>

class CBuffer;

class CShareazaFile;
class CShareazaURL;


;


// MFC 移除阶段 6：CCommandLineInfo 的最小等价实现（替换 MFC 同名基类）。
// 语义对齐 MFC appcore.cpp：默认 m_nShellCommand=FileNew、m_bShowSplash=TRUE；
// ParseParamFlag 识别打印/DDE/嵌入/自动化开关（OLE 开关不再存在，
// 对应分支仅保留命令状态设置）；最后一个参数到达时 FileNew+文件名 → FileOpen。
class CRazaCommandLineInfo
{
public:
	CRazaCommandLineInfo();
	virtual ~CRazaCommandLineInfo() {}

	virtual void ParseParam(const wchar_t* pszParam, BOOL bFlag, BOOL bLast);

	BOOL m_bShowSplash;
	BOOL m_bRunEmbedded;
	BOOL m_bRunAutomated;
	enum
	{
		FileNew, FileOpen, FilePrint, FilePrintTo, FileDDE, FileDDENoShow,
		RestartByRestartManager, FileNothing = -1
	} m_nShellCommand;
	std::wstring m_strFileName;
	std::wstring m_strPrinterName;
	std::wstring m_strDriverName;
	std::wstring m_strPortName;

protected:
	void ParseParamFlag(const char* pszParam);
	void ParseParamNotFlag(const wchar_t* pszParam);
	void ParseLast(BOOL bLast);
};

class CShareazaCommandLineInfo : public CRazaCommandLineInfo
{
public:
	CShareazaCommandLineInfo();

	virtual void ParseParam(const wchar_t* pszParam, BOOL bFlag, BOOL bLast);

	BOOL	m_bNoSplash;
	BOOL	m_bHelp;
	std::wstring	m_sTask;
	BOOL	m_bWait;
	std::wstring	m_sDestDir;	// -destdir <path>: target folder for AddDownload (URL/magnet on command line)

private:
	CShareazaCommandLineInfo(const CShareazaCommandLineInfo&);
	CShareazaCommandLineInfo& operator=(const CShareazaCommandLineInfo&);
};


// MFC 移除阶段 3.3：CShareazaApp 不再继承 CWinApp，改为普通类。
// DECLARE_DYNAMIC / DECLARE_MESSAGE_MAP 一并去除；Run()/InitInstance()/ExitInstance()
// 仍保留为普通成员函数，wmain 入口在 Shareaza.cpp 底部手动提供。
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
	std::wstring				m_sVersion;					// x.x.x.x
	std::wstring				m_sVersionLong;				// x.x.x.x Release/Debug 32-bit/64-bit (rXXXX date)
	std::wstring				m_sSmartAgent;				// Shareaza x.x.x.x
	std::wstring				m_strBinaryPath;			// Shareaza.exe path
	// 深度去 GUI：无主窗口句柄，交互与退出信号经 m_hMainWakeup/m_bShutdownRequested
	volatile bool		m_bInteractive;				// Shareaza begins initialization
	volatile bool		m_bLive;					// Shareaza fully initialized
	volatile bool		m_bClosing;					// Shareaza begins closing
	bool				m_bIsVistaOrNewer;			// Is OS Vista or newer
	bool				m_bLimitedConnections;		// Networking is limited (XP SP2)
	
	CShareazaCommandLineInfo m_cmdInfo;				// Command-line options

	// Cryptography Context handle
	HCRYPTPROV			m_hCryptProv;

	// Kernel functions
	HRESULT		(WINAPI *m_pRegisterApplicationRestart)( __in_opt PCWSTR pwzCommandline, __in uint32_t dwFlags );

	// 深度去 GUI：主线程任务与优雅退出信号（替代内部 WM_* 消息）
	HANDLE				m_hMainWakeup;
	std::atomic<bool>	m_bShutdownRequested;
	std::atomic<bool>	m_bSanityRequested;
	void				SignalMainThread();
	void				RequestShutdown();
	void				ScheduleSanityCheck();
	void				DrainMainTasks();
	void				OnNowUploading(const std::wstring& sPath);
	void				HandleURL(CShareazaURL* pURL);
	void				HandleTorrent(const std::wstring& sPath);
	void				HandleImport(const std::wstring& sPath);
	bool				IsShutdownRequested() const { return m_bShutdownRequested.load(); }

	void				ShowStartupText();
	// Log to file and to system window

	void				SplashStep(const wchar_t* pszMessage = NULL, int32_t nMax = 0, bool bClosing = false);
	void				SplashAbort();

	// MFC 移除 phase 0：OpenDocumentFile 是 CWinApp 文档/视图入口，已随 ProcessShellCommand 移除
	// virtual CDocument*	OpenDocumentFile(LPCTSTR lpszFileName);
	// Open file or url (generic function)
	BOOL				Open(const wchar_t* lpszFileName, BOOL bDoIt, BOOL bDispay = FALSE);
	// Show file in Library
	BOOL				DisplayFile(const wchar_t* lpszFileName, BOOL bDoIt);
	// Open host list file
	BOOL				OpenImport(const wchar_t* lpszFileName, BOOL bDoIt);
	// Open .url file
	BOOL				OpenInternetShortcut(const wchar_t* lpszFileName, BOOL bDoIt);
	// Open .torrent file
	BOOL				OpenTorrent(const wchar_t* lpszFileName, BOOL bDoIt);
	// Open URL
	BOOL				OpenURL(const wchar_t* lpszFileName, BOOL bDoIt, BOOL bSilent = FALSE);
	// Open Shareaza Download file
	BOOL				OpenDownload(const wchar_t* lpszFileName, BOOL bDoIt);

	std::wstring				GetAppDataFolder() const;

	// Rename, delete or release file.
	// pszTarget == 0 - delete file; pszTarget == 1 - release file.
	void				OnRename(const wchar_t* strSource, const wchar_t* pszTarget = (const wchar_t*)1);

	// MFC 移除 phase 0：GetProfileString/WriteProfileString 原是 CWinApp 成员，
	// 现改为普通函数。读写路径 HKCU\Software\Shareaza\Shareaza\<section>\<key>
	std::wstring				GetProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszDefault = NULL);
	BOOL				WriteProfileString(const wchar_t* lpszSection, const wchar_t* lpszEntry, const wchar_t* lpszValue = NULL);

	// MFC 移除 phase 0：InitInstance/ExitInstance/Run 原是 CWinApp 虚函数 override，
	// 现在改为 public 普通成员——自由函数入口 wmain 直接调用。
	BOOL				InitInstance();
	int32_t					ExitInstance();
	int32_t					Run();

protected:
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
std::wstring GetShareazaAppDataPath();

// 深度去 GUI 阶段 4：内部核心事件（完全脱离 Windows 消息与窗口句柄）
enum CoreEvent : uint32_t
{
	CORE_SHUTDOWN		= 1,
	CORE_SANITY_CHECK,
	CORE_NOW_UPLOADING,
	CORE_URL,
	CORE_TORRENT,
	CORE_IMPORT,
};
BOOL PostCoreEvent(CoreEvent eEvent, uintptr_t wParam = 0, uintptr_t lParam = 0);

BOOL	LoadString(std::wstring& str, UINT nID);
std::wstring	LoadString(UINT nID);
BOOL	LoadSourcesString(std::wstring& str, uint32_t num, bool bFraction=false);

uint32_t	TimeFromString(const wchar_t* psz);
std::wstring	TimeToString(time_t tVal);
BOOL	TimeFromString(const wchar_t* psz, FILETIME* pTime);
std::wstring	TimeToString(FILETIME* pTime);

// Load 16x16, 32x32, 48x48 icons from .ico, .exe, .dll files
// Create mirrored icon. Returns:
// mirrored icon (original destroyed if needed) if succeed or original icon otherwise

// Add a download from an URL (magnet:, ed2k:, http://, ftp://, btc://, foxy: etc.).
// url     - URL string (UTF-8, falls back to ANSI if not valid UTF-8)
// destdir - optional target folder for the completed file(s), NULL/empty = default
// Returns TRUE if the URL parsed and the download was added to the queue.
extern "C" __declspec(dllexport) BOOL AddDownload(const char* url, const char* destdir);

//LRESULT CALLBACK KbdHook(int nCode, WPARAM wParam, LPARAM lParam);
//LRESULT CALLBACK MouseHook(int nCode, WPARAM wParam, LPARAM lParam);

// Generate safe file name for file system (bPath == true - allow path i.e. "\" symbol)
std::wstring SafeFilename(std::wstring strName, bool bPath = false);

// Create directory. If one or more of the intermediate folders do not exist, they are created as well.
BOOL CreateDirectory(const wchar_t* szPath);

// Delete file in many ways
BOOL DeleteFileEx(const wchar_t* szFileName, BOOL bShared, BOOL bToRecycleBin, BOOL bEnableDelayed);

// Delete postponed file
void PurgeDeletes();

// Loads RT_HTML or RT_GZIP resource as string
std::wstring LoadHTML(HINSTANCE hInstance, UINT nResourceID);
std::wstring LoadRichHTML(UINT nResourceID, std::wstring& strResponse, CShareazaFile* pFile = NULL);

// Loads well-known resource for HTTP-uploading
bool ResourceRequest(const std::wstring& strPath, CBuffer& pResponse, std::wstring& sHeader);

// Mark file as downloaded from Internet (using NTFS stream)
bool MarkFileAsDownload(const std::wstring& sFilename);

// Load GUID from NTFS stream of file
bool LoadGUID(const std::wstring& sFilename, Hashes::Guid& oGUID);

// Save GUID to NTFS stream of file
bool SaveGUID(const std::wstring& sFilename, const Hashes::Guid& oGUID);

// Get Win32 API error description
std::wstring GetErrorString(uint32_t dwError = GetLastError());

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



#define HTTP_HEADER_MAX_LINE	(256 * 1024)// Maximum allowed size of single HTTP-header line (256 Kb)


// Client's name
inline constexpr const char CLIENT_NAME[] = "Shareaza";
inline constexpr const wchar_t CLIENT_NAME_T[] = L"Shareaza";

inline constexpr const wchar_t MOD_CLIENT_NAME_T[] = L"iShareaza";

// Client's settings key
inline constexpr const wchar_t REGISTRY_KEY[] = L"Software\\Shareaza\\Shareaza";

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

inline constexpr const char WEB_SITE[] = "https://github.com/ansani/Shareaza/releases";
inline constexpr const wchar_t WEB_SITE_T[] = L"https://github.com/ansani/Shareaza/releases";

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


extern const wchar_t* const RT_BMP;
extern const wchar_t* const RT_JPEG;
extern const wchar_t* const RT_PNG;
extern const wchar_t* const RT_GZIP;
