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

bool CLibraryFolder::operator==(const CLibraryFolder& val) const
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
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			GetNextFolder( pos )->CreateXML( pFolder, bSharedOnly, nType );
		}

		for ( POSITION pos = GetFileIterator() ; pos ; )
		{
			GetNextFile( pos )->CreateXML( pFolder, bSharedOnly, nType );
		}
	}

	return pFolder;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder folder list

POSITION CLibraryFolder::GetFolderIterator() const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFolders.GetStartPosition();
}

CLibraryFolder* CLibraryFolder::GetNextFolder(POSITION& pos) const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFolders.GetNextValue( pos );
}

CLibraryFolder* CLibraryFolder::GetFolderByName(const wchar_t* pszName) const
{
	ASSUME_LOCK( Library.m_pSection );

	CLibraryFolder* pOutput;
	const wchar_t* szNextName = _tcschr( pszName, L'\\' );
	if ( szNextName )
	{
		std::wstring strName( pszName, (int32_t)( szNextName - pszName ) );
		if ( m_pFolders.Lookup( strName, pOutput ) )
			return pOutput->GetFolderByName( szNextName + 1 );
	}
	else
	{
		if ( m_pFolders.Lookup( pszName, pOutput ) )
			return pOutput;
	}
	return NULL;
}

CLibraryFolder* CLibraryFolder::GetFolderByPath(const std::wstring& strPath) const
{
	ASSUME_LOCK( Library.m_pSection );

	// Test for exact match
	if ( _wcsicmp( m_sPath.c_str(), strPath.c_str() ) == 0 )
		return const_cast< CLibraryFolder* >( this );

	// Test for partial match
	if ( m_sPath.length() > strPath.length() )
	{
		const std::wstring strPart = m_sPath.substr( m_sPath.size() - (std::min)( size_t(  strPath.length()  ), m_sPath.size() ) );
		const wchar_t cDel = m_sPath[  m_sPath.length() - strPath.length() - 1  ];
		if ( cDel == L'\\' && _wcsicmp( strPart.c_str(), strPath.c_str() ) == 0 )
			return const_cast< CLibraryFolder* >( this );
	}

	// Test for nested folders
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos )->GetFolderByPath( strPath );
		if ( pFolder ) return pFolder;
	}

	return NULL;
}

BOOL CLibraryFolder::CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pCheck = GetNextFolder( pos );
		if ( pCheck == pFolder ) return TRUE;
		if ( bRecursive && pCheck->CheckFolder( pFolder, TRUE ) ) return TRUE;
	}

	return FALSE;
}

uint32_t CLibraryFolder::GetFolderCount() const
{
	ASSUME_LOCK( Library.m_pSection );

	return (uint32_t)m_pFolders.GetCount();
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder file list

POSITION CLibraryFolder::GetFileIterator() const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFiles.GetStartPosition();
}

CLibraryFile* CLibraryFolder::GetNextFile(POSITION& pos) const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFiles.GetNextValue( pos );
}

CLibraryFile* CLibraryFolder::GetFile(const wchar_t* pszName) const
{
	ASSUME_LOCK( Library.m_pSection );

	CLibraryFile* pOutput;
	return ( m_pFiles.Lookup( pszName, pOutput ) ) ? pOutput : NULL;
}

uint32_t CLibraryFolder::GetFileCount() const
{
	ASSUME_LOCK( Library.m_pSection );

	return (uint32_t)m_pFiles.GetCount();
}

uint32_t CLibraryFolder::GetFileList(CLibraryList* pList, BOOL bRecursive) const
{
	uint32_t nCount = 0;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		const CLibraryFile* pFile = GetNextFile( pos );
		pList->CheckAndAdd( pFile );
		nCount++;
	}

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			const CLibraryFolder* pFolder = GetNextFolder( pos );
			nCount += pFolder->GetFileList( pList, bRecursive );
		}
	}

	return nCount;
}

uint32_t CLibraryFolder::GetSharedCount(BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	uint32_t nCount = 0;

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		const CLibraryFile* pFile = GetNextFile( pos );
		if ( pFile->IsShared() ) nCount++;
	}

	if ( bRecursive )
	{
		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			const CLibraryFolder* pFolder = GetNextFolder( pos );
			nCount += pFolder->GetSharedCount( bRecursive );
		}
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder clear

void CLibraryFolder::Clear()
{
	CloseMonitor();

	while ( POSITION pos = GetFileIterator() )
	{
		CLibraryFile* pFile = GetNextFile( pos );
		VERIFY( m_pFiles.RemoveKey( pFile->m_sName ) );
		delete pFile;
	}

	while ( POSITION pos = GetFolderIterator() )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );
		VERIFY( m_pFolders.RemoveKey( pFolder->m_sName ) );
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

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		GetNextFolder( pos )->ToXML( (pNode)->InsertNewChildElement( "folder" ) );
	}

	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		GetNextFile( pos )->ToXML( (pNode)->InsertNewChildElement( "file" ) );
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
		if ( pFolder == NULL )
			break;
		if ( ! pFolder->FromXML( pSub ) )
		{
			delete pFolder;
			continue;
		}

		m_pFolders[  pFolder->m_sName ] =  pFolder ;

		m_nFiles	+= pFolder->m_nFiles;
		m_nVolume	+= pFolder->m_nVolume;
	}

	for ( const tinyxml2::XMLElement* pFileElem = pNode->FirstChildElement( "file" ) ; pFileElem ; pFileElem = pFileElem->NextSiblingElement( "file" ) )
	{
		CAutoPtr< CLibraryFile > pFile( new CLibraryFile( this ) );
		if ( ! pFile )
			RazaThrowMemoryException();
		if ( ! pFile->FromXML( pFileElem ) )
			continue;

		m_pFiles[  pFile->m_sName ] =  pFile ;

		m_nFiles	++;
		m_nVolume	+= pFile->m_nSize;

		Library.AddFile( pFile.Detach() );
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
	ASSUME_LOCK( Library.m_pSection );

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

					if ( _tcsicmp( pFolder->m_sName, pFind.cFileName ) != 0 )
					{
						VERIFY( m_pFolders.RemoveKey( pFolder->m_sName ) );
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

	CListCompat< CLibraryFolder* > pExtraFolders;
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		if ( pFolder->m_nScanCookie != nScanCookie )
		{
			pExtraFolders.push_back( pFolder );
		}
	}

	CListCompat< CLibraryFile* > pExtraFiles;
	for ( POSITION pos = GetFileIterator(); pos; )
	{
		CLibraryFile* pFile = GetNextFile( pos );

		if ( pFile->m_nScanCookie != nScanCookie )
		{
			pExtraFiles.push_back( pFile );
		}
	}

	for ( POSITION pos = pExtraFolders.GetHeadPosition() ; pos ; )
	{
		CLibraryFolder* pFolder = pExtraFolders.GetNext( pos );

		m_nFiles	-= pFolder->m_nFiles;
		m_nVolume	-= pFolder->m_nVolume;

		VERIFY( m_pFolders.RemoveKey( pFolder->m_sName ) );
		pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );

		bChanged = TRUE;
	}

	for ( POSITION pos = pExtraFiles.GetHeadPosition(); pos; )
	{
		CLibraryFile* pFile = pExtraFiles.GetNext( pos );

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

void CLibraryFolder::Scan()
{
	CLibraryFolder* pFolder = this;
	for ( ; pFolder->m_pParent ; pFolder = pFolder->m_pParent );
	if ( pFolder ) pFolder->m_bForceScan = TRUE;
	Library.Wakeup();
}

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

void CLibraryFolder::GetShared(BOOL& bShared) const
{
	if ( m_bOffline )
		bShared = FALSE;
	else if ( m_bShared == TRI_TRUE )
		bShared = TRUE;
	else if ( m_bShared == TRI_FALSE )
		bShared = FALSE;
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

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			GetNextFolder( pos )->SetOffline();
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

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			GetNextFolder( pos )->SetOnline();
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
	while ( POSITION pos = GetFileIterator() )
	{
		CLibraryFile* pFile = GetNextFile( pos );
		VERIFY( m_pFiles.RemoveKey( pFile->m_sName ) );
		pFile->OnDelete( FALSE, bCreateGhost );
	}

	while ( POSITION pos = GetFolderIterator() )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );
		VERIFY( m_pFolders.RemoveKey( pFolder->m_sName ) );
		pFolder->OnDelete( bCreateGhost );
	}

	delete this;
}

BOOL CLibraryFolder::OnFileDelete(CLibraryFile* pRemovingFile)
{
	CLibraryFile* pFile;
	if ( m_pFiles.Lookup( pRemovingFile->m_sName, pFile ) )
	{
		if ( pFile == pRemovingFile )
		{
			m_nFiles --;
			m_nVolume -= pFile->m_nSize;
			VERIFY( m_pFiles.RemoveKey( pFile->m_sName ) );
			m_nUpdateCookie++;
			return TRUE;
		}
	}

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );
		if ( pFolder->OnFileDelete( pRemovingFile ) )
			return TRUE;
	}

	return FALSE;
}

void CLibraryFolder::OnFileRename(CLibraryFile* pFile)
{
	for ( POSITION pos = GetFileIterator() ; pos ; )
	{
		CLibraryFile* pOld;
		std::wstring strName;
		m_pFiles.GetNextAssoc( pos, strName, pOld );

		if ( pFile == pOld )
		{
			VERIFY( m_pFiles.RemoveKey( strName ) );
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
		sIconIndex = sIconResource.substr( (std::min)( size_t(  nPos + 1  ), sIconResource.size() ) );
		sIconFile = sIconResource.substr( 0,  nPos  );
	}
	else
	{
		sIconIndex = L"0";
		sIconFile = sIconResource;
	}
	sIconFile.erase( 0, sIconFile.find_first_not_of( L"\"" ) ), sIconFile.erase( sIconFile.find_last_not_of( L"\"" ) + 1 );
	std::wstring sTip = LoadString( IDS_FOLDER_TIP );

	std::wstring sDesktopINI( m_sPath + L"\\desktop.ini" );
	uint32_t dwDesktopINIAttr = GetFileAttributes( sDesktopINI.c_str() );
	BOOL bPresent = ( dwDesktopINIAttr != INVALID_FILE_ATTRIBUTES );

	if ( ! Settings.Library.UseCustomFolders )
		bAdd = FALSE;

	if ( bAdd && ! bPresent )
	{
		// Unicode file
		CRazaFile file;
		uint16_t wMark = 0xfeff;
		if ( file.Open( sDesktopINI.c_str(), CRazaFile::modeCreate | CRazaFile::modeWrite ) )
		{
			file.Write( &wMark, 2 );
			file.Close();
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
		GetPrivateProfileString( L".ShellClassInfo", L"IconFile", L"", ( sPath.resize( (std::max)( size_t( MAX_PATH ), sPath.size() ) ), &sPath[0] ), MAX_PATH, sDesktopINI.c_str() );
		sPath.resize( wcslen( sPath.c_str() ) );
		sPath.erase( 0, sPath.find_first_not_of( L" \t\r\n" ) ), sPath.erase( sPath.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( ! sPath.empty() )
			bOur = ( _wcsicmp( sPath.c_str(), sIconFile.c_str() ) == 0 ) || ( _tcsistr( sPath.c_str(), L"shareaza" ) != NULL );
		else
		{
			// Windows Vista
			GetPrivateProfileString( L".ShellClassInfo", L"IconResource", L"", ( sPath.resize( (std::max)( size_t( MAX_PATH ), sPath.size() ) ), &sPath[0] ), MAX_PATH, sDesktopINI.c_str() );
			sPath.resize( wcslen( sPath.c_str() ) );
			sPath.erase( 0, sPath.find_first_not_of( L" \t\r\n" ) ), sPath.erase( sPath.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( ! sPath.empty() )
				bOur = ( _wcsicmp( sPath.c_str(), sIconResource.c_str() ) == 0 ) || ( _tcsistr( sPath.c_str(), L"shareaza" ) != NULL );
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
