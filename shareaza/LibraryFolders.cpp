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
#include "ShellIcons.h"
#include "XML.h"


CLibraryFolders LibraryFolders;


//////////////////////////////////////////////////////////////////////
// CLibraryFolders construction

CLibraryFolders::CLibraryFolders()
{
}

CLibraryFolders::~CLibraryFolders()
{
}

CXMLElement* CLibraryFolders::CreateXML(LPCTSTR szRoot, BOOL bSharedOnly, XmlType nType) const
{
	CXMLElement* pRoot;

	switch ( nType )
	{
	case xmlDC:
		pRoot = new CXMLElement( NULL, _T("FileListing") );
		if ( pRoot )
		{
			pRoot->AddAttribute( _T("Version"), 1 );
			pRoot->AddAttribute( _T("Base"), szRoot );
			pRoot->AddAttribute( _T("Generator"), Settings.SmartAgent() );
			Hashes::Guid oGUID( MyProfile.oGUID );
			pRoot->AddAttribute( _T("CID"), oGUID.toString< Hashes::base32Encoding >() );
		}
		break;

	default:
		pRoot = new CXMLElement( NULL, _T("folders") );
		if ( pRoot )
		{
			pRoot->AddAttribute( _T("xmlns"), CSchema::uriFolder );
		}
	}

	if ( ! pRoot )
		// Out of memory
		return NULL;

	CRazaSingleLock oLock( &Library.m_pSection, TRUE );

	if ( _tcsicmp( szRoot, _T("/") ) == 0 )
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

CLibraryFolder* CLibraryFolders::GetFolder(const CString& strPath) const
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

	if ( m_pFolders.Find( pFolder ) != NULL )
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

CLibraryFolder* CLibraryFolders::GetFolderByName(LPCTSTR pszName) const
{
	ASSUME_LOCK( Library.m_pSection );

	LPCTSTR szNextName = _tcschr( pszName, _T( '\\' ) );
	if ( szNextName )
	{
		CString strName( pszName, (int32_t)( szNextName - pszName ) );

		for ( POSITION pos = GetFolderIterator(); pos; )
		{
			CLibraryFolder* pFolder = GetNextFolder( pos );

			if ( _tcsicmp( pFolder->m_sName, strName ) == 0 )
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

			if ( _tcsicmp( pFolder->m_sName, pszName ) == 0 )
			{
				return pFolder;
			}
		}
	}
	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders add a root physical folder

CLibraryFolder* CLibraryFolders::AddFolder(LPCTSTR pszPath)
{
	CQuickLock oLock( Library.m_pSection );

	CString strPath = pszPath;

	if ( strPath.GetLength() == 3 && strPath.GetAt( 2 ) == '\\' )
		strPath = strPath.Left( 2 );

	if ( IsFolderShared( strPath ) )
		return NULL;

	if ( IsSubFolderShared( strPath ) )
		return NULL;

	CLibraryFolder* pFolder = new CLibraryFolder( NULL, strPath );
	if ( ! pFolder )
		return NULL;

	BOOL bAdded = FALSE;

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		POSITION posAdd = pos;

		if ( _tcsicmp( GetNextFolder( pos )->m_sName, pFolder->m_sName ) >= 0 )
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

CLibraryFolder* CLibraryFolders::AddFolder(LPCTSTR pszPath, BOOL bShared)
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

	POSITION pos = m_pFolders.Find( pFolder );
	if ( pos == NULL ) return FALSE;

	pFolder->Maintain( FALSE );

	pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );
	m_pFolders.RemoveAt( pos );

	Library.Update( true );

	Maintain();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsFolderShared(const CString& strPath) const
{
	CQuickLock oLock( Library.m_pSection );

	const int32_t nLength = strPath.GetLength();

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		const int32_t nOldLength = pFolder->m_sPath.GetLength();
		if ( nLength > nOldLength )
		{
			if ( strPath.GetAt( nOldLength ) == _T('\\') &&
				 strPath.Left( nOldLength ).CompareNoCase( pFolder->m_sPath ) == 0 )
				return pFolder;
		}
		else
		{
			if ( nLength == nOldLength && strPath.CompareNoCase( pFolder->m_sPath ) == 0 )
				return pFolder;
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a subfolder of a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsSubFolderShared(const CString& strPath) const
{
	CQuickLock oLock( Library.m_pSection );

	const int32_t nLength = strPath.GetLength();

	for ( POSITION pos = GetFolderIterator() ; pos ; )
	{
		CLibraryFolder* pFolder = GetNextFolder( pos );

		const int32_t nOldLength = pFolder->m_sPath.GetLength();
		if ( nLength < nOldLength )
		{
			if ( pFolder->m_sPath.GetAt( nLength ) == _T('\\') &&
				 pFolder->m_sPath.Left( nLength ).CompareNoCase( strPath ) == 0 )
				return pFolder;
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if folder is not a system directory, incomplete folder etc...

bool CLibraryFolders::IsShareable(const CString& strPath)
{
	if ( strPath.IsEmpty() )
		return false;

	// Get system paths (to compare)

	const CString sWindows = theApp.GetWindowsFolder();
	if ( _tcsnicmp( sWindows, strPath, strPath.GetLength() ) == 0 )
		return false;

	const CString sProgramFiles64 = theApp.GetProgramFilesFolder64();
	if ( _tcsnicmp( sProgramFiles64, strPath, strPath.GetLength() ) == 0 )
		return false;

	const CString sProgramFiles = theApp.GetProgramFilesFolder();
	if ( _tcsnicmp( sProgramFiles, strPath, strPath.GetLength() ) == 0 )
		return false;

	// Get various Shareaza paths (to compare)

	if ( _tcsnicmp( strPath, Settings.General.Path, Settings.General.Path.GetLength() ) == 0 )
		return false;
	if ( _tcsnicmp( Settings.General.Path, strPath, strPath.GetLength() ) == 0 )
		return false;

	if ( _tcsnicmp( Settings.Downloads.IncompletePath, strPath, strPath.GetLength() ) == 0 )
		return false;

	if ( _tcsicmp( strPath, Settings.General.UserPath ) == 0 )
		return false;
	if ( _tcsicmp( strPath, Settings.General.UserPath + _T("\\Data") ) == 0 )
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

	const DWORD nLimit = bAll ? 0 : Settings.Library.GhostLimit;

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

DWORD CLibraryFolders::GetGhostCount() const
{
	CQuickLock oLock( Library.m_pSection );

	DWORD nCount = 0;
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

		if ( GetFileAttributes( CString( _T("\\\\?\\") ) + pFolder->m_sPath ) != INVALID_FILE_ATTRIBUTES )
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

// 吞掉旧版本 Library.dat 里遗留的虚拟专辑树数据，保持后续读流对齐。
// 读法与旧 CAlbumFolder::Serialize(CArchive&, int) 严格一致：
//   schemaURI + XML(count=1 时读一个 CXMLElement) + [v19..30 collection SHA1]
//   + [v>=24 GUID] + name + expanded + autoDelete + [v>=9 bestView]
//   + 子文件夹(count 个递归) + 文件索引(count 个 DWORD)
// 不再构建任何 CAlbumFolder 对象，从根源上移除退出时的递归析构 UAF。
static void SkipAlbumFolder(CArchive& ar, int32_t nVersion)
{
	CString str;
	ar >> str;

	if ( ar.ReadCount() )
	{
		auto_ptr< CXMLElement > pXML( new CXMLElement() );
		pXML->Serialize( ar );
	}

	if ( nVersion >= 19 && nVersion < 31 )
	{
		Hashes::Sha1Hash oCollSHA1;
		SerializeIn( ar, oCollSHA1, nVersion );
	}

	if ( nVersion >= 24 )
	{
		Hashes::Guid oGUID;
		SerializeIn( ar, oGUID, nVersion );
	}

	BOOL bExpanded, bAutoDelete;
	ar >> str;					// name
	ar >> bExpanded;			// expanded
	ar >> bAutoDelete;			// autoDelete

	if ( nVersion >= 9 )
		ar >> str;				// bestView

	for ( DWORD_PTR nCount = ar.ReadCount() ; nCount > 0 ; nCount-- )
	{
		SkipAlbumFolder( ar, nVersion );
	}

	for ( DWORD_PTR nCount = ar.ReadCount() ; nCount > 0 ; nCount-- )
	{
		DWORD nIndex;
		ar >> nIndex;
	}
}

void CLibraryFolders::Serialize(CArchive& ar, int32_t nVersion)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( ar.IsStoring() )
	{
		ar.WriteCount( GetFolderCount() );

		for ( POSITION pos = GetFolderIterator() ; pos ; )
		{
			GetNextFolder( pos )->Serialize( ar, nVersion );
		}
	}
	else
	{
		for ( DWORD_PTR nCount = ar.ReadCount() ; nCount > 0 ; nCount-- )
		{
			CLibraryFolder* pFolder = new CLibraryFolder( NULL );
			pFolder->Serialize( ar, nVersion );
			m_pFolders.push_back( pFolder );
		}
	}

	// 磁盘格式保持不变（v31）：写一个最小空树，读时吞掉旧档残留数据。
	// 存储时 m_oGUID 为默认 GUID；CXMLElement 为 "0"，避免任何悬空引用。
	if ( nVersion >= 6 )
	{
		if ( ar.IsStoring() )
		{
			CString strSchemaURI, strName, strBestView;
			Hashes::Guid oGUID;
			ar << strSchemaURI;
			ar.WriteCount( 0 );
			SerializeOut( ar, oGUID );
			ar << strName;
			ar << (BOOL)TRUE;		// expanded
			ar << (BOOL)FALSE;		// autoDelete
			ar << strBestView;
			ar.WriteCount( 0 );		// folders
			ar.WriteCount( 0 );		// files
		}
		else
		{
			SkipAlbumFolder( ar, nVersion );
		}
	}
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
