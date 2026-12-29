#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "SharedFolder.h"
#include "SharedFile.h"
#include "Library.h"
#include "LibraryDictionary.h"
#include "LibraryFolders.h"
#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"


//////////////////////////////////////////////////////////////////////
// CLibraryFolder construction

CLibraryFolder::CLibraryFolder(CLibraryFolder* pParent, const wchar_t* pszPath)
	: m_nScanCookie		( 0 )
	, m_nUpdateCookie	( 0 )
	, m_nSelectCookie	( 0 )
	, m_pParent			( pParent )
	, m_sPath			( pszPath )
	, m_sName			( PathFindFileName( m_sPath.c_str() ) )
	, m_bShared			( pParent ? TRI_UNKNOWN : TRI_TRUE )
	, m_bExpanded		( pParent ? FALSE : TRUE )
	, m_nFiles			( 0 )
	, m_nVolume			( 0 )
	, m_hMonitor		( INVALID_HANDLE_VALUE )
	, m_bForceScan		( TRUE )
	, m_bOffline		( FALSE )
{
	RenewGUID();
}

CLibraryFolder::~CLibraryFolder()
{
	Clear();
}

void CLibraryFolder::CloseMonitor()
{
	if ( m_hMonitor != INVALID_HANDLE_VALUE )
	{
		FindCloseChangeNotification( m_hMonitor );
		m_hMonitor = INVALID_HANDLE_VALUE;
		m_bForceScan = FALSE;
	}
}

bool CLibraryFolder::Equals(const CLibraryFolder& val) const
{
	return ( m_oGUID == val.m_oGUID );
}

void CLibraryFolder::RenewGUID()
{
	ShareazaCreateGuid( reinterpret_cast< GUID* > ( &*m_oGUID.begin() ) );
	m_oGUID.validate();
}

CXMLElement* CLibraryFolder::CreateXML(CXMLElement* pRoot, BOOL bSharedOnly, XmlType nType) const
{
	if ( bSharedOnly && ! IsShared() )
		return NULL;

	CXMLElement* pFolder;

	switch ( nType )
	{
	case xmlDC:
		pFolder = pRoot->AddElement( L"Directory" );
		if ( pFolder )
		{
			pFolder->AddAttribute( L"Name", m_sName );
		}
		break;

	default:
		pFolder = pRoot->AddElement( L"folder" );
		if ( pFolder )
		{
			pFolder->AddAttribute( L"name", m_sName );
		}
	}

	if ( pFolder )
	{
		for ( const auto& entry : m_pFolders )
		{
			entry.second->CreateXML( pFolder, bSharedOnly, nType );
		}

		for ( const auto& entry : m_pFiles )
		{
			entry.second->CreateXML( pFolder, bSharedOnly, nType );
		}
	}

	return pFolder;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder folder list

CLibraryFolder* CLibraryFolder::GetFolderByName(const wchar_t* pszName) const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	const wchar_t* szNextName = wcschr( pszName, L'\\' );
	if ( szNextName )
	{
		std::wstring strName( pszName, (int32_t)( szNextName - pszName ) );
		auto it = m_pFolders.find( strName );
		if ( it != m_pFolders.end() )
			return it->second->GetFolderByName( szNextName + 1 );
	}
	else
	{
		auto it = m_pFolders.find( pszName );
		if ( it != m_pFolders.end() )
			return it->second;
	}
	return NULL;
}

CLibraryFolder* CLibraryFolder::GetFolderByPath(const std::wstring& strPath) const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	// Test for exact match
	if ( _wcsicmp( m_sPath.c_str(), strPath.c_str() ) == 0 )
		return const_cast< CLibraryFolder* >( this );

	// Test for partial match
	if ( m_sPath.length() > strPath.length() )
	{
		const std::wstring strPart = m_sPath.substr( m_sPath.size() - std::min( size_t(  strPath.length()  ), m_sPath.size() ) );
		const wchar_t cDel = m_sPath[  m_sPath.length() - strPath.length() - 1  ];
		if ( cDel == L'\\' && _wcsicmp( strPart.c_str(), strPath.c_str() ) == 0 )
			return const_cast< CLibraryFolder* >( this );
	}

	// Test for nested folders
	for ( const auto& entry : m_pFolders )
	{
		CLibraryFolder* pFolder = entry.second->GetFolderByPath( strPath );
		if ( pFolder ) return pFolder;
	}

	return NULL;
}

BOOL CLibraryFolder::CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive) const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	for ( const auto& entry : m_pFolders )
	{
		CLibraryFolder* pCheck = entry.second;
		if ( pCheck == pFolder ) return TRUE;
		if ( bRecursive && pCheck->CheckFolder( pFolder, TRUE ) ) return TRUE;
	}

	return FALSE;
}

uint32_t CLibraryFolder::GetFolderCount() const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	return (uint32_t)m_pFolders.size();
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder file list

CLibraryFile* CLibraryFolder::GetFile(const wchar_t* pszName) const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	auto it = m_pFiles.find( pszName );
	return ( it != m_pFiles.end() ) ? it->second : NULL;
}

uint32_t CLibraryFolder::GetFileCount() const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	return (uint32_t)m_pFiles.size();
}

uint32_t CLibraryFolder::GetSharedCount(BOOL bRecursive) const
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	uint32_t nCount = 0;

	for ( const auto& entry : m_pFiles )
	{
		if ( entry.second->IsShared() ) nCount++;
	}

	if ( bRecursive )
	{
		for ( const auto& entry : m_pFolders )
		{
			nCount += entry.second->GetSharedCount( bRecursive );
		}
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder clear

void CLibraryFolder::Clear()
{
	CloseMonitor();

	while ( ! m_pFiles.empty() )
	{
		auto it = m_pFiles.begin();
		CLibraryFile* pFile = it->second;
		m_pFiles.erase( it );
		delete pFile;
	}

	while ( ! m_pFolders.empty() )
	{
		auto it = m_pFolders.begin();
		CLibraryFolder* pFolder = it->second;
		m_pFolders.erase( it );
		delete pFolder;
	}

	m_nFiles	= 0;
	m_nVolume	= 0;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder serialize


//////////////////////////////////////////////////////////////////////
// CLibraryFolder XML serialization

void CLibraryFolder::ToXML(tinyxml2::XMLElement* pNode)
{
	SaveGUID( m_sPath, m_oGUID );

	{ std::string strVal = Conv::Utf8( m_sPath ); if ( !strVal.empty() ) (pNode)->SetAttribute( "path", strVal.c_str() ); };
	(pNode)->SetAttribute( "shared", Conv::TriToStr( m_bShared ) );
	(pNode)->SetAttribute( "expanded", m_bExpanded != FALSE );

	for ( const auto& entry : m_pFolders )
	{
		entry.second->ToXML( (pNode)->InsertNewChildElement( "folder" ) );
	}

	for ( const auto& entry : m_pFiles )
	{
		entry.second->ToXML( (pNode)->InsertNewChildElement( "file" ) );
	}
}

bool CLibraryFolder::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	Clear();

	m_sPath = Conv::Wide( (pNode)->Attribute( "path" ) );
	m_sName = PathFindFileName( m_sPath.c_str() );

	LoadGUID( m_sPath, m_oGUID );

	m_bShared = Conv::StrToTri( (pNode)->Attribute( "shared" ), TRI_UNKNOWN );
	m_bExpanded = (pNode)->BoolAttribute( "expanded", false ) ? TRUE : FALSE;

	for ( const tinyxml2::XMLElement* pSub = pNode->FirstChildElement( "folder" ) ; pSub ; pSub = pSub->NextSiblingElement( "folder" ) )
	{
		CLibraryFolder* pFolder = new CLibraryFolder( this );
		if ( ! pFolder->FromXML( pSub ) )
		{
			delete pFolder;
			continue;
		}

		m_nFiles	+= pFolder->m_nFiles;
		m_nVolume	+= pFolder->m_nVolume;
		m_pFolders[  pFolder->m_sName ] = pFolder;
		pFolder = NULL;	// Ownership transferred to m_pFolders
	}

	for ( const tinyxml2::XMLElement* pFileElem = pNode->FirstChildElement( "file" ) ; pFileElem ; pFileElem = pFileElem->NextSiblingElement( "file" ) )
	{
		CLibraryFile* pFile = new CLibraryFile( this );
		if ( ! pFile->FromXML( pFileElem ) )
		{
			delete pFile;
			continue;
		}

		m_pFiles[  pFile->m_sName ] = pFile;

		m_nFiles	++;
		m_nVolume	+= pFile->m_nSize;

		Library.AddFile( pFile );
		pFile = NULL;	// Ownership transferred to the library
	}

	return true;
}

std::wstring CLibraryFolder::GetRelativeName() const
{
	if ( m_pParent )
		return m_pParent->GetRelativeName() + L"\\" + m_sName;
	else
		return m_sName;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder threaded scan

BOOL CLibraryFolder::ThreadScan(uint32_t nScanCookie)
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	if ( _wcsicmp( m_sPath.c_str(), Settings.Downloads.IncompletePath.c_str() ) == 0 )
		return FALSE;

	WIN32_FIND_DATA pFind;
	HANDLE hSearch = FindFirstFile( ( std::wstring( L"\\\\?\\" ) + m_sPath + L"\\*.*" ).c_str(), &pFind );

	m_nScanCookie	= nScanCookie;
	nScanCookie		= Library.GetScanCookie();

	BOOL bChanged = FALSE;

	if ( hSearch != INVALID_HANDLE_VALUE )
	{
		do
		{
			if ( CLibrary::IsBadFile( pFind.cFileName, m_sPath.c_str(), pFind.dwFileAttributes )  )
				continue;

			if ( pFind.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY )
			{
				CLibraryFolder* pFolder = GetFolderByName( pFind.cFileName );
				if ( pFolder != NULL )
				{
					m_nFiles	-= pFolder->m_nFiles;
					m_nVolume	-= pFolder->m_nVolume;

					if ( _wcsicmp( pFolder->m_sName, pFind.cFileName ) != 0 )
					{
						Verify( m_pFolders.erase( pFolder->m_sName ) == 1 );
						pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );
						pFolder = new CLibraryFolder( this, ( m_sPath + L"\\" + pFind.cFileName ).c_str() );
						m_pFolders[  pFolder->m_sName ] =  pFolder ;
						bChanged = TRUE;
					}
				}
				else
				{
					pFolder = new CLibraryFolder( this, ( m_sPath + L"\\" + pFind.cFileName ).c_str() );
					m_pFolders[  pFolder->m_sName ] =  pFolder ;
					bChanged = TRUE;
				}

				if ( pFolder->ThreadScan( nScanCookie ) )
					bChanged = TRUE;

				m_nFiles	+= pFolder->m_nFiles;
				m_nVolume	+= pFolder->m_nVolume;
			}
			else
			{
				BOOL bNew;
				CLibraryFile* pFile = AddFile( pFind.cFileName, bNew );
				if ( ! bNew )
				{
					m_nVolume -= pFile->m_nSize;
					if ( _wcsicmp( pFile->m_sName.c_str(), pFind.cFileName ) )
					{
						Library.RemoveFile( pFile );
						pFile->m_sName = pFind.cFileName;
						Library.AddFile( pFile );
						bChanged = TRUE;
					}
				}
				else
					bChanged = TRUE;

				QWORD nLongSize = (QWORD)pFind.nFileSizeLow |
					( (QWORD)pFind.nFileSizeHigh << 32 );

				if ( pFile->ThreadScan( nScanCookie, nLongSize, &pFind.ftLastWriteTime ) )
					bChanged = TRUE;

				m_nVolume += pFile->m_nSize;
			}
		}
		while ( Library.IsThreadEnabled() && FindNextFile( hSearch, &pFind ) );

		FindClose( hSearch );
	}

	if ( ! Library.IsThreadEnabled() ) return FALSE;

	std::list< CLibraryFolder* > pExtraFolders;
	for ( const auto& entry : m_pFolders )
	{
		if ( entry.second->m_nScanCookie != nScanCookie )
		{
			pExtraFolders.push_back( entry.second );
		}
	}

	std::list< CLibraryFile* > pExtraFiles;
	for ( const auto& entry : m_pFiles )
	{
		if ( entry.second->m_nScanCookie != nScanCookie )
		{
			pExtraFiles.push_back( entry.second );
		}
	}

	for ( CLibraryFolder* pFolder : pExtraFolders )
	{
		m_nFiles	-= pFolder->m_nFiles;
		m_nVolume	-= pFolder->m_nVolume;

		Verify( m_pFolders.erase( pFolder->m_sName ) == 1 );
		pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );

		bChanged = TRUE;
	}

	for ( CLibraryFile* pFile : pExtraFiles )
	{
		pFile->OnDelete( TRUE, Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );

		bChanged = TRUE;
	}

	if ( bChanged ) m_nUpdateCookie++;

	return bChanged;
}

CLibraryFile* CLibraryFolder::AddFile(const wchar_t* szName, BOOL& bNew)
{
	CQuickLock oLock( Library.m_pSection );

	CLibraryFile* pFile = GetFile( szName );
	if ( pFile == NULL )
	{
		pFile = new CLibraryFile( this, szName );
		m_pFiles[  pFile->m_sName ] =  pFile ;
		m_nFiles++;
		m_nUpdateCookie++;
		bNew = TRUE;
	}
	else
	{
		bNew = FALSE;
	}
	return pFile;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder monitor

BOOL CLibraryFolder::IsChanged()
{
	BOOL bChanged = FALSE;

	// Monitor changes
	if ( m_hMonitor != INVALID_HANDLE_VALUE )
	{
		switch ( WaitForSingleObject( m_hMonitor, 0 ) )
		{
		case WAIT_TIMEOUT:
			// No changes
			break;

		case WAIT_OBJECT_0:
			// Changes detected
			bChanged = TRUE;

			// Reset monitor
			if ( FindNextChangeNotification( m_hMonitor ) )
				break;

		default:
			// Errors
			CloseMonitor();
		}
	}

	if ( m_hMonitor == INVALID_HANDLE_VALUE && Settings.Library.WatchFolders )
	{
		// Enable monitor
		m_hMonitor = FindFirstChangeNotification( m_sPath.c_str(), TRUE,
			FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME |
			FILE_NOTIFY_CHANGE_ATTRIBUTES | FILE_NOTIFY_CHANGE_LAST_WRITE );
	}
	else if ( m_hMonitor != INVALID_HANDLE_VALUE && ! Settings.Library.WatchFolders )
	{
		// Disable monitor
		CloseMonitor();
	}

	if ( m_bForceScan )
	{
		// Change status forced
		bChanged = TRUE;
		m_bForceScan = FALSE;
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder scan


//////////////////////////////////////////////////////////////////////
// CLibraryFolder shared status managing

BOOL CLibraryFolder::IsShared() const
{
	if ( m_bOffline )
		return FALSE;

	for ( const CLibraryFolder* pFolder = this ; pFolder ; pFolder = pFolder->m_pParent )
	{
		if ( pFolder->m_bShared )
		{
			if ( pFolder->m_bShared == TRI_TRUE )
				return TRUE;
			if ( pFolder->m_bShared == TRI_FALSE )
				return FALSE;
		}
	}

	return TRUE;
}


void CLibraryFolder::SetShared(TRISTATE bShared)
{
	if ( m_bShared != bShared )
	{
		m_bShared = bShared;
		m_nUpdateCookie++;

		LibraryDictionary.Invalidate();
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder offline status managing

BOOL CLibraryFolder::IsOffline() const
{
	return m_bOffline;
}

BOOL CLibraryFolder::SetOffline()
{
	if ( ! m_bOffline )
	{
		m_bOffline = TRUE;
		m_nUpdateCookie++;

		for ( const auto& entry : m_pFolders )
		{
			entry.second->SetOffline();
		}

		LibraryDictionary.Invalidate();

		return TRUE;
	}
	return FALSE;
}

BOOL CLibraryFolder::SetOnline()
{
	if ( m_bOffline )
	{
		m_bOffline = FALSE;
		m_nUpdateCookie++;

		for ( const auto& entry : m_pFolders )
		{
			entry.second->SetOnline();
		}

		LibraryDictionary.Invalidate();

		return TRUE;
	}
	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder callbacks

void CLibraryFolder::OnDelete(TRISTATE bCreateGhost)
{
	while ( ! m_pFiles.empty() )
	{
		auto it = m_pFiles.begin();
		CLibraryFile* pFile = it->second;
		m_pFiles.erase( it );
		pFile->OnDelete( FALSE, bCreateGhost );
	}

	while ( ! m_pFolders.empty() )
	{
		auto it = m_pFolders.begin();
		CLibraryFolder* pFolder = it->second;
		m_pFolders.erase( it );
		pFolder->OnDelete( bCreateGhost );
	}

	delete this;
}

BOOL CLibraryFolder::OnFileDelete(CLibraryFile* pRemovingFile)
{
	auto it = m_pFiles.find( pRemovingFile->m_sName );
	if ( it != m_pFiles.end() )
	{
		CLibraryFile* pFile = it->second;
		if ( pFile == pRemovingFile )
		{
			m_nFiles --;
			m_nVolume -= pFile->m_nSize;
			m_pFiles.erase( it );
			m_nUpdateCookie++;
			return TRUE;
		}
	}

	for ( const auto& entry : m_pFolders )
	{
		if ( entry.second->OnFileDelete( pRemovingFile ) )
			return TRUE;
	}

	return FALSE;
}

void CLibraryFolder::OnFileRename(CLibraryFile* pFile)
{
	for ( auto it = m_pFiles.begin(); it != m_pFiles.end(); ++it )
	{
		if ( pFile == it->second )
		{
			m_pFiles.erase( it );
			m_pFiles[  pFile->m_sName ] =  pFile ;
			break;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders maintain physical folder

void CLibraryFolder::Maintain(BOOL bAdd)
{
	std::wstring sIconIndex, sIconFile;
	std::wstring sIconResource = theApp.m_strBinaryPath + L",0";
	int32_t nPos = sIconResource.rfind(  L','  );
	if ( nPos != -1 && nPos > sIconResource.rfind(  L'\\'  ) )
	{
		sIconIndex = sIconResource.substr( std::min( size_t(  nPos + 1  ), sIconResource.size() ) );
		sIconFile = sIconResource.substr( 0,  nPos  );
	}
	else
	{
		sIconIndex = L"0";
		sIconFile = sIconResource;
	}
	sIconFile.erase( 0, sIconFile.find_first_not_of( L"\"" ) ), sIconFile.erase( sIconFile.find_last_not_of( L"\"" ) + 1 );
	std::wstring sTip = L"Files shared over the Internet";

	std::wstring sDesktopINI( m_sPath + L"\\desktop.ini" );
	uint32_t dwDesktopINIAttr = GetFileAttributes( sDesktopINI.c_str() );
	BOOL bPresent = ( dwDesktopINIAttr != INVALID_FILE_ATTRIBUTES );

	if ( ! Settings.Library.UseCustomFolders )
		bAdd = FALSE;

	if ( bAdd && ! bPresent )
	{
		// Unicode file
		uint16_t wMark = 0xfeff;
		HANDLE hFile = CreateFileW( sDesktopINI.c_str(), GENERIC_WRITE, 0, NULL,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL );
		if ( hFile != INVALID_HANDLE_VALUE )
		{
			DWORD dwWritten = 0;
			WriteFile( hFile, &wMark, 2, &dwWritten, NULL );
			CloseHandle( hFile );
		}

		// Windows 2000/XP
		WritePrivateProfileString( L".ShellClassInfo", L"ConfirmFileOp", L"0", sDesktopINI.c_str() );
		WritePrivateProfileString( L".ShellClassInfo", L"IconFile", sIconFile.c_str(), sDesktopINI.c_str() );
		WritePrivateProfileString( L".ShellClassInfo", L"IconIndex", sIconIndex.c_str(), sDesktopINI.c_str() );
		WritePrivateProfileString( L".ShellClassInfo", L"InfoTip", sTip.c_str(), sDesktopINI.c_str() );

		// Windows Vista
		WritePrivateProfileString( L".ShellClassInfo", L"IconResource", sIconResource.c_str(), sDesktopINI.c_str() );

		SetFileAttributes( sDesktopINI.c_str(), dwDesktopINIAttr | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM );
		PathMakeSystemFolder( m_sPath.c_str() );
	}
	else if ( ! bAdd && bPresent  )
	{
		// Check if this is our desktop.ini
		BOOL bOur;

		// Windows 2000/XP
		std::wstring sPath;
		GetPrivateProfileString( L".ShellClassInfo", L"IconFile", L"", ( sPath.resize( std::max( size_t( MAX_PATH ), sPath.size() ) ), &sPath[0] ), MAX_PATH, sDesktopINI.c_str() );
		sPath.resize( wcslen( sPath.c_str() ) );
		sPath.erase( 0, sPath.find_first_not_of( L" \t\r\n" ) ), sPath.erase( sPath.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( ! sPath.empty() )
			bOur = ( _wcsicmp( sPath.c_str(), sIconFile.c_str() ) == 0 ) || ( StrIStr( sPath.c_str(), L"shareaza" ) != NULL );
		else
		{
			// Windows Vista
			GetPrivateProfileString( L".ShellClassInfo", L"IconResource", L"", ( sPath.resize( std::max( size_t( MAX_PATH ), sPath.size() ) ), &sPath[0] ), MAX_PATH, sDesktopINI.c_str() );
			sPath.resize( wcslen( sPath.c_str() ) );
			sPath.erase( 0, sPath.find_first_not_of( L" \t\r\n" ) ), sPath.erase( sPath.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( ! sPath.empty() )
				bOur = ( _wcsicmp( sPath.c_str(), sIconResource.c_str() ) == 0 ) || ( StrIStr( sPath.c_str(), L"shareaza" ) != NULL );
			else
				bOur = FALSE;
		}

		if ( bOur )
		{
			PathUnmakeSystemFolder( m_sPath.c_str() );
			SetFileAttributes( sDesktopINI.c_str(), dwDesktopINIAttr & ~( FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM | FILE_ATTRIBUTE_READONLY ) );

			DeleteFileEx( sDesktopINI.c_str(), FALSE, FALSE, FALSE );
		}
	}
}
