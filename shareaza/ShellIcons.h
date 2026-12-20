#pragma once

// MFC 移除阶段 6：CImageList 的最小 Win32 等价包装（仅实现本工程用到的接口）。
// MFC CImageList 是 HIMAGELIST 的句柄包装，这里直接调 commctrl 的 ImageList_* API；
// 布局保留 m_hImageList 成员名以对应原有判空/初始化检查。
class CRazaImageList
{
public:
	HIMAGELIST m_hImageList;

	CRazaImageList() : m_hImageList( NULL ) {}
	~CRazaImageList() { DeleteImageList(); }

	BOOL Create( int32_t cx, int32_t cy, UINT nFlags, int32_t nInitial, int32_t nGrow )
	{
		HIMAGELIST h = ::ImageList_Create( cx, cy, nFlags, nInitial, nGrow );
		if ( h == NULL ) return FALSE;
		m_hImageList = h;
		return TRUE;
	}
	BOOL DeleteImageList()
	{
		if ( m_hImageList == NULL ) return FALSE;
		BOOL bResult = ::ImageList_Destroy( m_hImageList );
		m_hImageList = NULL;
		return bResult;
	}
	int32_t Add( HICON hIcon )
	{
		assert( m_hImageList != NULL );
		return ::ImageList_AddIcon( m_hImageList, hIcon );
	}
	HICON ExtractIcon( int32_t nImage )
	{
		assert( m_hImageList != NULL );
		return ::ImageList_ExtractIcon( NULL, m_hImageList, nImage );
	}
	BOOL SetOverlayImage( int32_t nImage, int32_t nOverlay )
	{
		assert( m_hImageList != NULL );
		return ::ImageList_SetOverlayImage( m_hImageList, nImage, nOverlay );
	}
	HIMAGELIST GetSafeHandle() const { return m_hImageList; }
};

class CShellIcons
{
// Construction
public:
	CShellIcons();

// Operations
public:
	void	Clear();
	int32_t		Get(LPCTSTR pszFile, int32_t nSize);
	int32_t		Add(HICON hIcon, int32_t nSize);
	HICON	ExtractIcon(int32_t nIndex, int32_t nSize);
	CString	GetTypeString(LPCTSTR pszFile);
	CString	GetMIME(LPCTSTR pszType);
	CString	GetName(LPCTSTR pszType);

private:
	typedef CAtlMapCompat<CString, int32_t> CIconMap;

	CRazaCriticalSection	m_pSection;
	CRazaImageList		m_i16;
	CRazaImageList		m_i32;
	CRazaImageList		m_i48;
	CIconMap			m_m16;
	CIconMap			m_m32;
	CIconMap			m_m48;
	CStringIMap			m_MIME;
	CStringIMap			m_Name;

	BOOL	Lookup(LPCTSTR pszType, HICON* phSmallIcon, HICON* phLargeIcon, CString* psName, CString* psMIME, HICON* phHugeIcon);

	CShellIcons(const CShellIcons&);
	CShellIcons& operator=(const CShellIcons&);
};

extern CShellIcons ShellIcons;

// Predefined icons
enum
{
	SHI_FILE = 0,
	SHI_EXECUTABLE = 1,
	SHI_COMPUTER = 2,
	SHI_FOLDER_CLOSED = 3,
	SHI_FOLDER_OPEN = 4,
	SHI_LOCKED = 5
};

enum
{
	SHI_O_LOCKED = 1
};
