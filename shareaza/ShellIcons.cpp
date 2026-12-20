#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "ShellIcons.h"

CShellIcons ShellIcons;

#ifndef LVSIL_BIG
#define LVSIL_BIG	2
#endif

static HICON LoadAppIcon(UINT nID, BOOL /*bMirrored*/, int32_t nImageListType)
{
	const int32_t cx = ( nImageListType == LVSIL_SMALL ) ? 16 : ( nImageListType == LVSIL_NORMAL ) ? 32 : 48;
	return (HICON)::LoadImage( ::GetModuleHandle( NULL ), MAKEINTRESOURCE( nID ),
		IMAGE_ICON, cx, cx, LR_DEFAULTCOLOR );
}

// 原全局 AddIcon(HICON, CImageList&) 的本地等价实现：RTL 镜像 + 加入列表 + 销毁源图标
static int32_t AddListIcon(CRazaImageList& list, HICON hIcon)
{
	int32_t n = -1;
	if ( hIcon )
	{
		if ( Settings.General.LanguageRTL )
			hIcon = CreateMirroredIcon( hIcon );
		n = list.Add( hIcon );
		VERIFY( DestroyIcon( hIcon ) );
	}
	return n;
}

//////////////////////////////////////////////////////////////////////
// CShellIcons construction

CShellIcons::CShellIcons()
{
	// experimental values
	m_m16.reserve( 31 );
	m_m32.reserve( 31 );
	m_m48.reserve( 31 );
	m_MIME.reserve( 31 );
	m_Name.reserve( 31 );
}

//////////////////////////////////////////////////////////////////////
// CShellIcons clear

void CShellIcons::Clear()
{
	CQuickLock oLock( m_pSection );
	
	m_m16.RemoveAll();
	m_m32.RemoveAll();
	m_m48.RemoveAll();
	m_MIME.RemoveAll();
	m_Name.RemoveAll();

	if ( m_i16.m_hImageList ) m_i16.DeleteImageList();
	if ( m_i32.m_hImageList ) m_i32.DeleteImageList();
	if ( m_i48.m_hImageList ) m_i48.DeleteImageList();

	m_i16.Create( 16, 16, ILC_COLOR32|ILC_MASK, 0, 16 ) ||
	m_i16.Create( 16, 16, ILC_COLOR24|ILC_MASK, 0, 16 ) ||
	m_i16.Create( 16, 16, ILC_COLOR16|ILC_MASK, 0, 16 );

	m_i32.Create( 32, 32, ILC_COLOR32|ILC_MASK, 0, 16 ) ||
	m_i32.Create( 32, 32, ILC_COLOR24|ILC_MASK, 0, 16 ) ||
	m_i32.Create( 32, 32, ILC_COLOR16|ILC_MASK, 0, 16 );

	m_i48.Create( 48, 48, ILC_COLOR32|ILC_MASK, 0, 16 ) ||
	m_i48.Create( 48, 48, ILC_COLOR24|ILC_MASK, 0, 16 ) ||
	m_i48.Create( 48, 48, ILC_COLOR16|ILC_MASK, 0, 16 );

	// SHI_FILE = 0
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_FILE, FALSE, LVSIL_SMALL) ) == SHI_FILE );
	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_FILE, FALSE, LVSIL_NORMAL) ) == SHI_FILE );
	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_FILE, FALSE, LVSIL_BIG) ) == SHI_FILE );

	// SHI_EXECUTABLE = 1
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_EXECUTABLE, FALSE, LVSIL_SMALL) ) == SHI_EXECUTABLE );
	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_EXECUTABLE, FALSE, LVSIL_NORMAL) ) == SHI_EXECUTABLE );
	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_EXECUTABLE, FALSE, LVSIL_BIG) ) == SHI_EXECUTABLE );

	// SHI_COMPUTER = 2
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_COMPUTER, FALSE, LVSIL_SMALL) ) == SHI_COMPUTER );
	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_COMPUTER, FALSE, LVSIL_NORMAL) ) == SHI_COMPUTER );
	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_COMPUTER, FALSE, LVSIL_BIG) ) == SHI_COMPUTER );

	// SHI_FOLDER_CLOSED = 3
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_FOLDER_CLOSED, FALSE, LVSIL_SMALL) ) == SHI_FOLDER_CLOSED );
	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_FOLDER_CLOSED, FALSE, LVSIL_NORMAL) ) == SHI_FOLDER_CLOSED );
	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_FOLDER_CLOSED, FALSE, LVSIL_BIG) ) == SHI_FOLDER_CLOSED );

	// SHI_FOLDER_OPEN = 4
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_FOLDER_OPEN, FALSE, LVSIL_SMALL) ) == SHI_FOLDER_OPEN );
	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_FOLDER_OPEN, FALSE, LVSIL_NORMAL) ) == SHI_FOLDER_OPEN );
	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_FOLDER_OPEN, FALSE, LVSIL_BIG) ) == SHI_FOLDER_OPEN );

	// SHI_LOCKED = 5 (overlay)
	VERIFY( AddListIcon( m_i16, LoadAppIcon( IDI_LOCKED, FALSE, LVSIL_SMALL) ) == SHI_LOCKED );
//	VERIFY( AddListIcon( m_i32, LoadAppIcon( IDI_LOCKED, FALSE, LVSIL_NORMAL) ) == SHI_LOCKED );
//	VERIFY( AddListIcon( m_i48, LoadAppIcon( IDI_LOCKED, FALSE, LVSIL_BIG) ) == SHI_LOCKED );
	m_i16.SetOverlayImage( SHI_LOCKED, SHI_O_LOCKED );
//	m_i32.SetOverlayImage( SHI_LOCKED, SHI_O_LOCKED );
//	m_i48.SetOverlayImage( SHI_LOCKED, SHI_O_LOCKED );

	m_m16.SetAt( _T(".exe"), SHI_EXECUTABLE );
	m_m32.SetAt( _T(".exe"), SHI_EXECUTABLE );
	m_m48.SetAt( _T(".exe"), SHI_EXECUTABLE );

	m_m16.SetAt( _T(".com"), SHI_EXECUTABLE );
	m_m32.SetAt( _T(".com"), SHI_EXECUTABLE );
	m_m48.SetAt( _T(".com"), SHI_EXECUTABLE );
}

//////////////////////////////////////////////////////////////////////
// CShellIcons get

int32_t CShellIcons::Get(LPCTSTR pszFile, int32_t nSize)
{
	CRazaImageList* pImage;
	CIconMap* pIndex;
	switch ( nSize )
	{
	case 16:
		pImage = &m_i16;
		pIndex = &m_m16;
		break;

	case 32:
		pImage = &m_i32;
		pIndex = &m_m32;
		break;

	case 48:
		pImage = &m_i48;
		pIndex = &m_m48;
		break;

	default:
		assert( FALSE );
		return SHI_FILE;
	}

	LPCTSTR szType = PathFindExtension( pszFile );
	if ( ! *szType )
		// No extension
		return SHI_FILE;

	// Test for individual icons
	LPCTSTR szFilename = ( _tcsicmp( szType, _T(".exe") ) == 0 ) ? pszFile : NULL;

	CQuickLock oLock( m_pSection );

	if ( m_i16.m_hImageList == NULL )
		Clear();

	HICON hIcon = NULL;
	int32_t nIndex = SHI_FILE;

	if ( ! szFilename )
	{
		if ( pIndex->Lookup( szType, nIndex ) )
			return nIndex;
	}
	else
	{
		if ( pIndex->Lookup( szFilename, nIndex ) )
			return nIndex;

		LoadIcon( szFilename,
				( ( nSize == 16 ) ? &hIcon : NULL ),
				( ( nSize == 32 ) ? &hIcon : NULL ),
				( ( nSize == 48 ) ? &hIcon : NULL ) );

		if ( ! hIcon )
		{
			if ( pIndex->Lookup( szType, nIndex ) )
			{
				pIndex->SetAt( szFilename, nIndex );
				return nIndex;
			}
		}
	}

	HICON hShellIcon = NULL;
	if ( ! hIcon )
	{
		SHFILEINFO sfi = {};
		DWORD dwFlags = ( szFilename ? 0 : SHGFI_USEFILEATTRIBUTES ) | SHGFI_ICON | ( ( nSize == 16 ) ? SHGFI_SMALLICON : SHGFI_LARGEICON );
		if ( SHGetFileInfo( ( szFilename ? szFilename : szType ), FILE_ATTRIBUTE_NORMAL, &sfi, sizeof( SHFILEINFO ), dwFlags ) )
		{
			// 注：彻底去 COM 后不再走 SHGetImageList(IImageList) 分支，直接使用 SHGetFileInfo 返回的 hIcon。
			if ( sfi.hIcon )
			{
				hIcon = sfi.hIcon;
			}
		}
	}

	if ( ! hIcon )
	{
		Lookup( szType,
			( ( nSize == 16 ) ? &hIcon : NULL ),
			( ( nSize == 32 ) ? &hIcon : NULL ), NULL, NULL,
			( ( nSize == 48 ) ? &hIcon : NULL ) );
	}

	if ( hShellIcon )
	{
		if ( hIcon )
			DestroyIcon( hShellIcon );
		else
			hIcon = hShellIcon;
	}

	nIndex = hIcon ? pImage->Add( hIcon ) : SHI_FILE;
	pIndex->SetAt( ( szFilename ? szFilename : szType ), nIndex );

#ifdef _DEBUG
	ICONINFO ii = {};
	GetIconInfo( hIcon, &ii );
	BITMAP bi = {};
	GetObject( ii.hbmColor, sizeof( bi ), &bi );
	TRACE( "CShellIcons::Get %dx%d (real %dx%d %dbpp) icon #%d for %s\n", nSize, nSize, bi.bmWidth, bi.bmHeight, bi.bmBitsPixel, nIndex, (LPCSTR)CT2A( szFilename ? szFilename : szType ) );
	if ( ii.hbmMask ) DeleteObject( ii.hbmMask );
	if ( ii.hbmColor ) DeleteObject( ii.hbmColor );
#endif // _DEBUG

	if ( hIcon )
		DestroyIcon( hIcon );

	return nIndex;
}


//////////////////////////////////////////////////////////////////////
// CShellIcons add icon

int32_t CShellIcons::Add(HICON hIcon, int32_t nSize)
{
	CQuickLock oLock( m_pSection );

	if ( m_i16.m_hImageList == NULL )
		Clear();

	switch ( nSize )
	{
	case 16:
		return m_i16.Add( hIcon );
	case 32:
		return m_i32.Add( hIcon );
	case 48:
		return m_i48.Add( hIcon );
	default:
		assert( FALSE );
		return -1;
	}
}

//////////////////////////////////////////////////////////////////////
// CShellIcons icon extractor

HICON CShellIcons::ExtractIcon(int32_t nIndex, int32_t nSize)
{
	CQuickLock oLock( m_pSection );

	HICON hIcon;
	switch ( nSize )
	{
	case 16:
		hIcon = m_i16.ExtractIcon( nIndex );
		if ( Settings.General.LanguageRTL ) hIcon = CreateMirroredIcon( hIcon );
		return hIcon;
	case 32:
		hIcon = m_i32.ExtractIcon( nIndex );
		if ( Settings.General.LanguageRTL ) hIcon = CreateMirroredIcon( hIcon );
		return hIcon;
	case 48:
		hIcon = m_i48.ExtractIcon( nIndex );
		if ( Settings.General.LanguageRTL ) hIcon = CreateMirroredIcon( hIcon );
		return hIcon;
	default:
		return NULL;
	}
}

//////////////////////////////////////////////////////////////////////
// CShellIcons common type string

CString	CShellIcons::GetTypeString(LPCTSTR pszFile)
{
	LPCTSTR pszType = PathFindExtension( pszFile );
	return GetName( pszType ) + _T(" (") + GetMIME( pszType ) + _T(")");
}

CString	CShellIcons::GetName(LPCTSTR pszType)
{
	CQuickLock oLock( m_pSection );

	CString strName;
	if ( ! m_Name.Lookup( pszType, strName ) )
	{
		Lookup( pszType, NULL, NULL, &strName, NULL, NULL );

		if ( strName.IsEmpty() )
		{
			if ( *pszType )
				strName = pszType + 1; // use extension without dot
			else
				strName = LoadString( IDS_STATUS_UNKNOWN );
		}

		m_Name.SetAt( pszType, strName );
	}

	return strName;
}

CString	CShellIcons::GetMIME(LPCTSTR pszType)
{
	CQuickLock oLock( m_pSection );

	CString strMIME;
	if ( ! m_MIME.Lookup( pszType, strMIME ) )
	{
		Lookup( pszType, NULL, NULL, NULL, &strMIME, NULL );

		if ( strMIME.IsEmpty() )
			strMIME = _T("application/x-binary");

		m_MIME.SetAt( pszType, strMIME );
	}

	return strMIME;
}

//////////////////////////////////////////////////////////////////////
// CShellIcons lookup

BOOL CShellIcons::Lookup(LPCTSTR pszType, HICON* phSmallIcon, HICON* phLargeIcon, CString* psName, CString* psMIME, HICON* phHugeIcon)
{
	DWORD nType, nResult;
	TCHAR szResult[ MAX_PATH + 1 ];
	HKEY hKey, hSub;

	if ( phSmallIcon ) *phSmallIcon = NULL;
	if ( phLargeIcon ) *phLargeIcon = NULL;
	if ( phHugeIcon ) *phHugeIcon = NULL;
	if ( psName ) psName->Empty();
	if ( psMIME ) psMIME->Empty();

	if ( pszType == NULL || *pszType == 0 ) return FALSE;

	if ( RegOpenKeyEx( HKEY_CLASSES_ROOT, pszType, 0, KEY_READ, &hKey ) != ERROR_SUCCESS ) return FALSE;

	if ( psMIME )
	{
		nResult = sizeof( TCHAR ) * MAX_PATH;
		if ( RegQueryValueEx( hKey, _T("Content Type"), NULL, &nType, (LPBYTE)szResult, &nResult ) == ERROR_SUCCESS )
		{
			szResult[ nResult / sizeof(TCHAR) ] = 0;
			*psMIME = szResult;
		}
	}

	nResult = sizeof(TCHAR) * MAX_PATH;
	if ( RegQueryValueEx( hKey, _T(""), NULL, &nType, (LPBYTE)szResult, &nResult ) != ERROR_SUCCESS )
	{
		RegCloseKey( hKey );
		return FALSE;
	}

	RegCloseKey( hKey );
	szResult[ nResult / sizeof(TCHAR) ] = 0;

	if ( RegOpenKeyEx( HKEY_CLASSES_ROOT, szResult, 0, KEY_READ, &hKey ) != ERROR_SUCCESS ) return FALSE;

	if ( psName )
	{
		nResult = sizeof( TCHAR ) * MAX_PATH;
		if ( RegQueryValueEx( hKey, _T(""), NULL, &nType, (LPBYTE)szResult, &nResult ) == ERROR_SUCCESS )
		{
			szResult[ nResult / sizeof(TCHAR) ] = 0;
			*psName = szResult;
		}
	}

	if ( RegOpenKeyEx( hKey, _T("DefaultIcon"), 0, KEY_READ, &hSub ) != ERROR_SUCCESS )
	{
		if ( RegOpenKeyEx( hKey, _T("CurVer"), 0, KEY_READ, &hSub ) != ERROR_SUCCESS )
		{
			RegCloseKey( hKey );
			return FALSE;
		}
		nResult = sizeof(TCHAR) * MAX_PATH;
		if ( RegQueryValueEx( hSub, _T(""), NULL, &nType, (LPBYTE)szResult, &nResult ) != ERROR_SUCCESS )
		{
			RegCloseKey( hSub );
			RegCloseKey( hKey );
			return FALSE;
		}
		RegCloseKey( hSub );
		RegCloseKey( hKey );
		szResult[ nResult / sizeof(TCHAR) ] = 0;

		if ( RegOpenKeyEx( HKEY_CLASSES_ROOT, szResult, 0, KEY_READ, &hKey ) != ERROR_SUCCESS ) return FALSE;

		if ( psName )
		{
			nResult = sizeof(TCHAR) * MAX_PATH; nType = REG_SZ;
			if ( RegQueryValueEx( hKey, _T(""), NULL, &nType, (LPBYTE)szResult, &nResult ) == ERROR_SUCCESS )
			{
				szResult[ nResult / sizeof(TCHAR) ] = 0;
				*psName = szResult;
			}
		}

		if ( RegOpenKeyEx( hKey, _T("DefaultIcon"), 0, KEY_READ, &hSub ) != ERROR_SUCCESS )
		{
			RegCloseKey( hSub );
			RegCloseKey( hKey );
			return FALSE;
		}
	}

	nResult = sizeof(TCHAR) * MAX_PATH;
	nType = REG_SZ;
	if ( RegQueryValueEx( hSub, _T(""), NULL, &nType, (LPBYTE)szResult, &nResult ) != ERROR_SUCCESS )
	{
		RegCloseKey( hSub );
		RegCloseKey( hKey );
		return FALSE;
	}
	
	RegCloseKey( hSub );
	RegCloseKey( hKey );
	szResult[ nResult / sizeof(TCHAR) ] = 0;

	if ( ! LoadIcon( szResult, phSmallIcon, phLargeIcon, phHugeIcon ) )
		return FALSE;

	if ( Settings.General.LanguageRTL )
	{
		if ( phSmallIcon && *phSmallIcon )
			*phSmallIcon = CreateMirroredIcon( *phSmallIcon );
		if ( phLargeIcon && *phLargeIcon )
			*phLargeIcon = CreateMirroredIcon( *phLargeIcon );
		if ( phHugeIcon && *phHugeIcon )
			*phHugeIcon = CreateMirroredIcon( *phHugeIcon );
	}

	return TRUE;
}
