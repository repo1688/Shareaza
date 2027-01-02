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

CXMLElement* CLibraryFolders::CreateXML(const wchar_t* szRoot, bool bSharedOnly, XmlType nType) const
{
	CXMLElement* pRoot;

	switch ( nType )
	{
	case xmlDC:
		pRoot = new CXMLElement( nullptr, L"FileListing" );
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
		pRoot = new CXMLElement( nullptr, L"folders" );
		if ( pRoot )
		{
			pRoot->AddAttribute( L"xmlns", CSchema::uriFolder );
		}
	}

	if ( ! pRoot )
		// Out of memory
		return nullptr;

	std::unique_lock< decltype(Library.m_pSection) > oLock( Library.m_pSection );

	if ( RazaStrICmp( szRoot, L"/" ) == 0 )
	{
		// All folders
		for ( CLibraryFolder* pFolder : LibraryFolders.GetList() )
		{
			pFolder->CreateXML( pRoot, bSharedOnly, nType );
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
// CLibraryFolders physical folder search

CLibraryFolder* CLibraryFolders::GetFolder(const std::wstring& strPath) const
{
	for ( CLibraryFolder* pRoot : m_pFolders )
	{
		CLibraryFolder* pFolder = pRoot->GetFolderByPath( strPath );
		if ( pFolder != nullptr )
			return pFolder;
	}

	return nullptr;
}

bool CLibraryFolders::CheckFolder(CLibraryFolder* pFolder, bool bRecursive) const
{
	if ( std::find( m_pFolders.begin(), m_pFolders.end(), pFolder ) != m_pFolders.end() )
		return true;

	if ( ! bRecursive )
		return false;

	for ( CLibraryFolder* pRoot : m_pFolders )
	{
		if ( pRoot->CheckFolder( pFolder, true ) )
			return true;
	}

	return false;
}

CLibraryFolder* CLibraryFolders::GetFolderByName(const wchar_t* pszName) const
{
	const wchar_t* szNextName = std::wcspbrk( pszName, L"/\\" );
	if ( szNextName )
	{
		std::wstring strName( pszName, (int32_t)( szNextName - pszName ) );

		for ( CLibraryFolder* pFolder : m_pFolders )
		{
			if ( RazaStrICmp( pFolder->m_sName, strName.c_str() ) == 0 )
			{
				return pFolder->GetFolderByName( szNextName + 1 );
			}
		}
	}
	else
	{
		for ( CLibraryFolder* pFolder : m_pFolders )
		{
			if ( RazaStrICmp( pFolder->m_sName, pszName ) == 0 )
			{
				return pFolder;
			}
		}
	}
	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders add a root physical folder

CLibraryFolder* CLibraryFolders::AddFolder(const wchar_t* pszPath)
{
	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );

	std::wstring strPath = pszPath;

	if ( strPath.length() == 3 && strPath[  2  ] == '\\' )
		strPath = strPath.substr( 0,  2  );

	if ( IsFolderShared( strPath ) )
		return nullptr;

	if ( IsSubFolderShared( strPath ) )
		return nullptr;

	CLibraryFolder* pFolder = new CLibraryFolder( nullptr, strPath.c_str() );
	if ( ! pFolder )
		return nullptr;

	bool bAdded = false;

	for ( auto it = m_pFolders.begin(); it != m_pFolders.end(); ++it )
	{
		if ( RazaStrICmp( (*it)->m_sName, pFolder->m_sName ) >= 0 )
		{
			m_pFolders.insert( it, pFolder );
			bAdded = true;
			break;
		}
	}

	if ( ! bAdded ) m_pFolders.push_back( pFolder );

	pFolder->Maintain( true );

	Library.Update( true );

	Maintain();

	return pFolder;
}

CLibraryFolder* CLibraryFolders::AddFolder(const wchar_t* pszPath, bool bShared)
{
	CLibraryFolder* pFolder = AddFolder( pszPath );

	if( pFolder )
		pFolder->SetShared( bShared ? TRI_TRUE : TRI_FALSE );

	return pFolder;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders remove a root physical folder

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsFolderShared(const std::wstring& strPath) const
{
	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );

	const int32_t nLength = strPath.length();

	for ( CLibraryFolder* pFolder : m_pFolders )
	{
		const int32_t nOldLength = pFolder->m_sPath.length();
		if ( nLength > nOldLength )
		{
			if ( RazaIsPathSep( strPath[  nOldLength  ] ) &&
				 RazaStrICmp( strPath.substr( 0, nOldLength ).c_str(), pFolder->m_sPath.c_str() ) == 0 )
				return pFolder;
		}
		else
		{
			if ( nLength == nOldLength && RazaStrICmp( strPath.c_str(), pFolder->m_sPath.c_str() ) == 0 )
				return pFolder;
		}
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if a subfolder of a physical folder is part of the library

CLibraryFolder* CLibraryFolders::IsSubFolderShared(const std::wstring& strPath) const
{
	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );

	const int32_t nLength = strPath.length();

	for ( CLibraryFolder* pFolder : m_pFolders )
	{
		const int32_t nOldLength = pFolder->m_sPath.length();
		if ( nLength < nOldLength )
		{
			if ( RazaIsPathSep( pFolder->m_sPath[  nLength  ] ) &&
				 RazaStrICmp( pFolder->m_sPath.substr( 0, nLength ).c_str(), strPath.c_str() ) == 0 )
				return pFolder;
		}
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders check if folder is not a system directory, incomplete folder etc...

//////////////////////////////////////////////////////////////////////
// CLibraryFolders file delete handler

bool CLibraryFolders::OnFileDelete(CLibraryFile* pFile, bool bDeleteGhost)
{
	(void)bDeleteGhost ;

	for ( CLibraryFolder* pFolder : m_pFolders )
		if ( pFolder->OnFileDelete( pFile ) )
			return true;

	return false;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders clear

void CLibraryFolders::Clear()
{
	for ( CLibraryFolder* pFolder : m_pFolders )
		delete pFolder;
	m_pFolders.clear();
}

// Ghost 文件（m_pFolder == NULL，已不在磁盘上）原本由虚拟专辑树的 GhostFolder 承载。
// 专辑树移除后改为直接扫描 LibraryMaps，语义等价：超过 GhostLimit 时按时间删最旧的。
void CLibraryFolders::ClearGhosts(bool bAll)
{
	const uint32_t nLimit = bAll ? 0 : Settings.Library.GhostLimit;

	std::list< CLibraryFile* > pList;
	for ( const auto& entry : LibraryMaps.GetFiles() )
	{
		CLibraryFile* pFile = entry.second;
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
		pFile->Delete( true );
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders thread scan

bool CLibraryFolders::ThreadScan(const bool bForce)
{
	bool bChanged = false;

	for ( CLibraryFolder* pFolder : m_pFolders )
	{
		if ( ! Library.IsThreadEnabled() )
			break;

		if ( RazaPathFileExists(  ( pFolder->m_sPath ).c_str()  ) )
		{
			if ( pFolder->SetOnline() ) bChanged = true;

			if ( pFolder->IsChanged() || bForce )
			{
				if ( pFolder->ThreadScan() ) bChanged = true;
			}
		}
		else
			if ( pFolder->SetOffline() ) bChanged = true;
	}

	return bChanged;
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolders serialize

//////////////////////////////////////////////////////////////////////
// CLibraryFolders XML serialization

void CLibraryFolders::ToXML(tinyxml2::XMLElement* pNode)
{
	for ( CLibraryFolder* pFolder : m_pFolders )
	{
		pFolder->ToXML( (pNode)->InsertNewChildElement( "folder" ) );
	}
}

bool CLibraryFolders::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return false;

	for ( const tinyxml2::XMLElement* pChild = pNode->FirstChildElement( "folder" ) ; pChild ; pChild = pChild->NextSiblingElement( "folder" ) )
	{
		CLibraryFolder* pFolder = new CLibraryFolder( nullptr );
		if ( ! pFolder->FromXML( pChild ) )
		{
			delete pFolder;
			continue;
		}
		m_pFolders.push_back( pFolder );
		pFolder = nullptr;	// Ownership transferred to m_pFolders
	}

	return true;
}

void CLibraryFolders::Maintain()
{
	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );
	for ( CLibraryFolder* pFolder : m_pFolders )
	{
		pFolder->Maintain( true );
	}
}
