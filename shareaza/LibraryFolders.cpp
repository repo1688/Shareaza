#include "StdAfx.h"
#include "Shareaza.h"

#include "LibraryFolders.h"

#include "GProfile.h"
#include "Settings.h"
#include "Library.h"
#include "LibraryMaps.h"
#include "Schema.h"
#include "SharedFile.h"
#include "SharedFolder.h"
#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"


CLibraryFolders LibraryFolders;


//////////////////////////////////////////////////////////////////////
// CLibraryFolders construction

CLibraryFolders::CLibraryFolders()
{
}

CLibraryFolders::~CLibraryFolders()
{
}

CXMLElement* CLibraryFolders::CreateXML(const wchar_t* szRoot, BOOL bSharedOnly, XmlType nType) const
{
	CXMLElement* pRoot;

	switch ( nType )
	{
	case xmlDC:
		pRoot = new CXMLElement( NULL, L"FileListing" );
		if ( pRoot )
		{
			pRoot->AddAttribute( L"Version", 1 );
			pRoot->AddAttribute( L"Base", szRoot );
			pRoot->AddAttribute( L"Generator", Settings.SmartAgent().c_str() );
			Hashes::Guid oGUID( MyProfile.oGUID );
			pRoot->AddAttribute( L"CID", oGUID.toString< Hashes::base32Encoding >().c_str() );
		}
		break;

	default:
		pRoot = new CXMLElement( NULL, L"folders" );
		if ( pRoot )
		{
			pRoot->AddAttribute( L"xmlns", CSchema::uriFolder );
		}
	}

	if ( ! pRoot )
		// Out of memory
		return NULL;

	CRazaSingleLock oLock( &Library.m_pSection, TRUE );

	if ( _tcsicmp( szRoot, L"/" ) == 0 )
	{
		// All folders
		for ( POSITION pos = LibraryFolders.GetFolderIterator() ; pos ; )
		{
			LibraryFolders.GetNextFolder( pos )->CreateXML( pRoot, bSharedOnly, nType );
		}
	}
	else if ( const CLibraryFolder* pFolder = LibraryFolders.GetFolderByName( szRoot ) )
	{
		// Specified folder
		pFolder->CreateXML( pRoot, bSharedOnly, nType );
	}

	return pRoot;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders physical folder enumeration

POSITION CLibraryFolders::GetFolderIterator() const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFolders.GetHeadPosition();
}

CLibraryFolder* CLibraryFolders::GetNextFolder(POSITION& pos) const
{
	ASSUME_LOCK( Library.m_pSection );

	return m_pFolders.GetNext( pos );
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders physical folder search

CLibraryFolder* CLibraryFolders::GetFolder(const std::wstring& strPath) const
{
	ASSUME_LOCK( Library.m_pSection );

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos )->GetFolderByPath( strPath );
		if ( pFolder != NULL )
			return pFolder;
	}

	return NULL;
}

BOOL CLibraryFolders::CheckFolder(CLibraryFolder* pFolder, BOOL bRecursive) const
{
	ASSUME_LOCK( Library.m_pSection );

	if ( std::find( m_pFolders.begin(), m_pFolders.end(), pFolder ) != m_pFolders.end() )
		return TRUE;

	if ( ! bRecursive )
		return FALSE;

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		if ( GetNextFolder( pos )->CheckFolder( pFolder, TRUE ) )
			return TRUE;
	}

	return FALSE;
}

CLibraryFolder* CLibraryFolders::GetFolderByName(const wchar_t* pszName) const
{
	ASSUME_LOCK( Library.m_pSection );

	const wchar_t* szNextName = _tcschr( pszName, L'\\' );
	if ( szNextName )
	{
		std::wstring strName( pszName, (int32_t)( szNextName - pszName ) );

		for ( POSITION pos = GetFolderIterator(); pos; )
		{
			CLibraryFolder* pFolder = GetNextFolder( pos );

			if ( _wcsicmp( pFolder->m_sName, strName.c_str() ) == 0 )
			{
				return pFolder->GetFolderByName( szNextName + 1 );
			}
		}
	}
	else
	{
		for ( POSITION pos = GetFolderIterator(); pos; )
		{
			CLibraryFolder* pFolder = GetNextFolder( pos );

			if ( _wcsicmp( pFolder->m_sName, pszName ) == 0 )
			{
				return pFolder;
			}
		}
	}
	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders add a root physical folder

CLibraryFolder* CLibraryFolders::AddFolder(const wchar_t* pszPath)
{
	CQuickLock oLock( Library.m_pSection );

	std::wstring strPath = pszPath;

	if ( strPath.length() == 3 && strPath[  2  ] == '\\' )
		strPath = strPath.substr( 0,  2  );

	if ( IsFolderShared( strPath ) )
		return NULL;

	if ( IsSubFolderShared( strPath ) )
		return NULL;

	CLibraryFolder* pFolder = new CLibraryFolder( NULL, strPath.c_str() );
	if ( ! pFolder )
		return NULL;

	BOOL bAdded = FALSE;

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		POSITION posAdd = pos;

		if ( _wcsicmp( GetNextFolder( pos )->m_sName, pFolder->m_sName ) >= 0 )
		{
			m_pFolders.InsertBefore( posAdd, pFolder );
			bAdded = TRUE;
			break;
		}
	}

	if ( ! bAdded ) m_pFolders.push_back( pFolder );

	pFolder->Maintain( TRUE );

	Library.Update( true );

	Maintain();

	return pFolder;
}

CLibraryFolder* CLibraryFolders::AddFolder(const wchar_t* pszPath, BOOL bShared)
{
	CLibraryFolder* pFolder = AddFolder( pszPath );

	if( pFolder )
		pFolder->SetShared( bShared ? TRI_TRUE : TRI_FALSE );

	return pFolder;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders remove a root physical folder

BOOL CLibraryFolders::RemoveFolder(CLibraryFolder* pFolder)
{
	CQuickLock pLock( Library.m_pSection );

	auto it = std::find( m_pFolders.begin(), m_pFolders.end(), pFolder );
	if ( it == m_pFolders.end() ) return FALSE;

	pFolder->Maintain( FALSE );

	pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );
	m_pFolders.erase( it );

	Library.Update( true );

	Maintain();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsFolderShared(const std::wstring& strPath) const
{
	CQuickLock oLock( Library.m_pSection );

	const int32_t nLength = strPath.length();

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		const int32_t nOldLength = pFolder->m_sPath.length();
		if ( nLength > nOldLength )
		{
			if ( strPath[  nOldLength  ] == L'\\' &&
				 _wcsicmp( strPath.substr( 0, nOldLength ).c_str(), pFolder->m_sPath.c_str() ) == 0 )
				return pFolder;
		}
		else
		{
			if ( nLength == nOldLength && _wcsicmp( strPath.c_str(), pFolder->m_sPath.c_str() ) == 0 )
				return pFolder;
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a subfolder of a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsSubFolderShared(const std::wstring& strPath) const
{
	CQuickLock oLock( Library.m_pSection );

	const int32_t nLength = strPath.length();

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		const int32_t nOldLength = pFolder->m_sPath.length();
		if ( nLength < nOldLength )
		{
			if ( pFolder->m_sPath[  nLength  ] == L'\\' &&
				 _wcsicmp( pFolder->m_sPath.substr( 0, nLength ).c_str(), strPath.c_str() ) == 0 )
				return pFolder;
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if folder is not a system directory, incomplete folder etc...

bool CLibraryFolders::IsShareable(const std::wstring& strPath)
{
	if ( strPath.empty() )
		return false;

	// Get system paths (to compare)

	const std::wstring sWindows = theApp.GetWindowsFolder();
	if ( _wcsnicmp( sWindows.c_str(), strPath.c_str(), strPath.length() ) == 0 )
		return false;

	const std::wstring sProgramFiles64 = theApp.GetProgramFilesFolder64();
	if ( _wcsnicmp( sProgramFiles64.c_str(), strPath.c_str(), strPath.length() ) == 0 )
		return false;

	const std::wstring sProgramFiles = theApp.GetProgramFilesFolder();
	if ( _wcsnicmp( sProgramFiles.c_str(), strPath.c_str(), strPath.length() ) == 0 )
		return false;

	// Get various Shareaza paths (to compare)

	if ( _wcsnicmp( strPath.c_str(), Settings.General.Path.c_str(), Settings.General.Path.length() ) == 0 )
		return false;
	if ( _wcsnicmp( Settings.General.Path.c_str(), strPath.c_str(), strPath.length() ) == 0 )
		return false;

	if ( _wcsnicmp( Settings.Downloads.IncompletePath.c_str(), strPath.c_str(), strPath.length() ) == 0 )
		return false;

	if ( _wcsicmp( strPath.c_str(), Settings.General.UserPath.c_str() ) == 0 )
		return false;
	if ( _wcsicmp( strPath.c_str(), ( Settings.General.UserPath + L"\\Data" ).c_str() ) == 0 )
		return false;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders file delete handler

BOOL CLibraryFolders::OnFileDelete(CLibraryFile* pFile, BOOL bDeleteGhost)
{
	ASSUME_LOCK( Library.m_pSection );

	UNUSED( bDeleteGhost );

	for ( POSITION pos = GetFolderIterator() ; pos ; )
		if ( GetNextFolder( pos )->OnFileDelete( pFile ) )
			return TRUE;

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders clear

void CLibraryFolders::Clear()
{
	ASSUME_LOCK( Library.m_pSection );

	for ( POSITION pos = GetFolderIterator() ; pos ; )
		delete GetNextFolder( pos );
	m_pFolders.clear();
}

// Ghost 文件（m_pFolder == NULL，已不在磁盘上）原本由虚拟专辑树的 GhostFolder 承载。
// 专辑树移除后改为直接扫描 LibraryMaps，语义等价：超过 GhostLimit 时按时间删最旧的。
void CLibraryFolders::ClearGhosts(BOOL bAll)
{
	ASSUME_LOCK( Library.m_pSection );

	const uint32_t nLimit = bAll ? 0 : Settings.Library.GhostLimit;

	CListCompat< CLibraryFile* > pList;
	for ( POSITION pos = LibraryMaps.GetFileIterator() ; pos ; )
	{
		CLibraryFile* pFile = LibraryMaps.GetNextFile( pos );
		if ( pFile && ! pFile->IsAvailable() )
			pList.push_back( pFile );
	}

	if ( pList.size() <= nLimit ) return;

	if ( ! bAll )
		pList.sort( Earlier() );

	while ( pList.size() > nLimit )
	{
		CLibraryFile* pFile = pList.front();
		pList.pop_front();
		pFile->Delete( TRUE );
	}
}

uint32_t CLibraryFolders::GetGhostCount() const
{
	CQuickLock oLock( Library.m_pSection );

	uint32_t nCount = 0;
	for ( POSITION pos = LibraryMaps.GetFileIterator() ; pos ; )
	{
		CLibraryFile* pFile = LibraryMaps.GetNextFile( pos );
		if ( pFile && ! pFile->IsAvailable() ) nCount++;
	}

	return nCount;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders thread scan

BOOL CLibraryFolders::ThreadScan(const BOOL bForce)
{
	ASSUME_LOCK( Library.m_pSection );

	BOOL bChanged = FALSE;

	for ( POSITION pos = GetFolderIterator() ; pos && Library.IsThreadEnabled() ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		if ( GetFileAttributes( ( std::wstring( L"\\\\?\\" ) + pFolder->m_sPath ).c_str() ) != INVALID_FILE_ATTRIBUTES )
		{
			if ( pFolder->SetOnline() ) bChanged = TRUE;

			if ( pFolder->IsChanged() || bForce )
			{
				if ( pFolder->ThreadScan() ) bChanged = TRUE;
			}
		}
		else
			if ( pFolder->SetOffline() ) bChanged = TRUE;
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders serialize

//////////////////////////////////////////////////////////////////////
// CLibraryFolders XML serialization

void CLibraryFolders::ToXML(tinyxml2::XMLElement* pNode)
{
	ASSUME_LOCK( Library.m_pSection );

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		GetNextFolder( pos )->ToXML( (pNode)->InsertNewChildElement( "folder" ) );
	}
}

bool CLibraryFolders::FromXML(const tinyxml2::XMLElement* pNode)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( pNode == NULL )
		return false;

	for ( const tinyxml2::XMLElement* pChild = pNode->FirstChildElement( "folder" ) ; pChild ; pChild = pChild->NextSiblingElement( "folder" ) )
	{
		CLibraryFolder* pFolder = new CLibraryFolder( NULL );
		if ( pFolder == NULL )
			break;
		if ( ! pFolder->FromXML( pChild ) )
		{
			delete pFolder;
			continue;
		}
		m_pFolders.push_back( pFolder );
	}

	return true;
}

void CLibraryFolders::Maintain()
{
	CQuickLock oLock( Library.m_pSection );
	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		pFolder->Maintain( TRUE );
	}
}
