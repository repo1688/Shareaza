#pragma once


class CShellIcons
{
// Construction
public:
	CShellIcons();

// Operations
public:
	void	Clear();
	int		Get(LPCTSTR pszFile, int nSize);
	int		Add(HICON hIcon, int nSize);
	HICON	ExtractIcon(int nIndex, int nSize);
	CString	GetTypeString(LPCTSTR pszFile);
	CString	GetMIME(LPCTSTR pszType);
	CString	GetName(LPCTSTR pszType);
	void	AttachTo(CListCtrl* const pList, int nSize) const;
	void	AttachTo(CTreeCtrl* const pTree) const;
	BOOL	Draw(CDC* pDC, int nIcon, int nSize, int nX, int nY, COLORREF crBack = CLR_NONE, BOOL bSelected = FALSE) const;

private:
	typedef CAtlMap< CString, int, CStringElementTraitsI< CString > > CIconMap;

	CRazaCriticalSection	m_pSection;
	CImageList			m_i16;
	CImageList			m_i32;
	CImageList			m_i48;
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
