#include "StdAfx.h"
#include "UVLoop.h"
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
	, m_sName			( RazaPathFindFileName( m_sPath.c_str() ) )
	, m_bShared			( pParent ? TRI_UNKNOWN : TRI_TRUE )
	, m_bExpanded		( pParent ? FALSE : TRUE )
	, m_nFiles			( 0 )
	, m_nVolume			( 0 )
	, m_pMonitor		( nullptr )
	, m_bForceScan		( TRUE )
	, m_bOffline		( FALSE )
{
	RenewGUID();
}

CLibraryFolder::~CLibraryFolder()
{
	Clear();
}

// Unified libuv directory watcher: every uv handle is created and closed on
// the UVLoop thread through UVLoop.Post; the owning folder only reads the
// atomic bChanged flag and posts start/stop requests.
struct FolderWatchState
{
	uv_fs_event_t oEvent{};
	std::string sPathUtf8;
	std::atomic< bool > bChanged{ false };
	bool bStarted = false;	// UVLoop thread only
	bool bStop = false;		// UVLoop thread only
};

static void FolderOnChanged(uv_fs_event_t* pHandle, const char*, int, int)
{
	if ( auto* pState = static_cast< FolderWatchState* >( pHandle->data ) )
		pState->bChanged.store( true, std::memory_order_relaxed );
}

static void FolderOnClose(uv_handle_t* pHandle)
{
	delete static_cast< FolderWatchState* >( pHandle->data );
}

static void FolderOnCloseHandle(uv_handle_t*)
{
	// Handle close without releasing state; FolderStopThunk owns deletion.
}

static void FolderStartThunk(void* pContext)
{
	auto* pState = static_cast< FolderWatchState* >( pContext );
	if ( ! pState || pState->bStop )
		return;	// Stop arrived first; FolderStopThunk owns deletion
	if ( uv_fs_event_init( UVLoop.GetLoop(), &pState->oEvent ) != 0 )
		return;	// Keep state alive until FolderStopThunk deletes it
	pState->oEvent.data = pState;
	if ( uv_fs_event_start( &pState->oEvent, FolderOnChanged,
		pState->sPathUtf8.c_str(), UV_FS_EVENT_RECURSIVE ) == 0 )
	{
		pState->bStarted = true;
		return;
	}
	uv_close( reinterpret_cast< uv_handle_t* >( &pState->oEvent ), FolderOnCloseHandle );
}

static void FolderStopThunk(void* pContext)
{
	auto* pState = static_cast< FolderWatchState* >( pContext );
	if ( ! pState ) return;
	pState->bStop = true;
	if ( pState->bStarted )
	{
		pState->bStarted = false;
		uv_close( reinterpret_cast< uv_handle_t* >( &pState->oEvent ), FolderOnClose );
	}
	else
	{
		delete pState;
	}
}

void CLibraryFolder::CloseMonitor()
{
	if ( m_pMonitor != nullptr )
	{
		FolderWatchState* pState = m_pMonitor;
		m_pMonitor = nullptr;
		m_bForceScan = FALSE;
		UVLoop.Post( FolderStopThunk, pState );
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
	const wchar_t* szNextName = std::wcspbrk( pszName, L"/\\" );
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
	// Test for exact match
	if ( RazaStrICmp( m_sPath.c_str(), strPath.c_str() ) == 0 )
		return const_cast< CLibraryFolder* >( this );

	// Test for partial match
	if ( m_sPath.length() > strPath.length() )
	{
		const std::wstring strPart = m_sPath.substr( m_sPath.size() - std::min( size_t(  strPath.length()  ), m_sPath.size() ) );
		const wchar_t cDel = m_sPath[  m_sPath.length() - strPath.length() - 1  ];
		if ( RazaIsPathSep( cDel ) && RazaStrICmp( strPart.c_str(), strPath.c_str() ) == 0 )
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
	return (uint32_t)m_pFolders.size();
}

//////////////////////////////////////////////////////////////////////
// CLibraryFolder file list

CLibraryFile* CLibraryFolder::GetFile(const wchar_t* pszName) const
{
	auto it = m_pFiles.find( pszName );
	return ( it != m_pFiles.end() ) ? it->second : NULL;
}

uint32_t CLibraryFolder::GetFileCount() const
{
	return (uint32_t)m_pFiles.size();
}

uint32_t CLibraryFolder::GetSharedCount(BOOL bRecursive) const
{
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
	m_sName = RazaPathFindFileName( m_sPath.c_str() );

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
	if ( RazaStrICmp( m_sPath.c_str(), Settings.Downloads.IncompletePath.c_str() ) == 0 )
		return FALSE;

	m_nScanCookie	= nScanCookie;
	nScanCookie		= Library.GetScanCookie();

	BOOL bChanged = FALSE;

	for ( const std::wstring& sName : RazaListDirectory( m_sPath ) )
	{
		if ( ! Library.IsThreadEnabled() ) break;
		uv_fs_t oStat = {};
		const int nStat = uv_fs_stat( nullptr, &oStat,
			RazaUtf16ToUtf8( RazaJoinPath( m_sPath, sName ).c_str() ).c_str(), nullptr );
		const uint32_t nStatMode = ( nStat == 0 ) ? static_cast< uint32_t >( oStat.statbuf.st_mode ) : 0;
		const QWORD nLongSize = ( nStat == 0 ) ? static_cast< QWORD >( oStat.statbuf.st_size ) : 0;
		const auto tLastWrite = ( nStat == 0 )
			? ( std::chrono::system_clock::from_time_t( static_cast< std::time_t >( oStat.statbuf.st_mtim.tv_sec ) )
				+ std::chrono::duration_cast< std::chrono::system_clock::duration >(
					std::chrono::nanoseconds( oStat.statbuf.st_mtim.tv_nsec ) ) )
			: std::chrono::system_clock::time_point();
		uv_fs_req_cleanup( &oStat );
		if ( CLibrary::IsBadFile( sName.c_str(), m_sPath.c_str(), nStatMode ) )
			continue;

		if ( ( nStatMode & 0x4000 ) != 0 )
			{
				CLibraryFolder* pFolder = GetFolderByName( sName.c_str() );
				if ( pFolder != NULL )
				{
					m_nFiles	-= pFolder->m_nFiles;
					m_nVolume	-= pFolder->m_nVolume;

					if ( RazaStrICmp( pFolder->m_sName, sName.c_str() ) != 0 )
					{
						Verify( m_pFolders.erase( pFolder->m_sName ) == 1 );
						pFolder->OnDelete( Settings.Library.CreateGhosts ? TRI_TRUE : TRI_FALSE );
						pFolder = new CLibraryFolder( this, ( m_sPath + L"\\" + sName ).c_str() );
						m_pFolders[  pFolder->m_sName ] =  pFolder ;
						bChanged = TRUE;
					}
				}
				else
				{
					pFolder = new CLibraryFolder( this, ( m_sPath + L"\\" + sName ).c_str() );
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
				CLibraryFile* pFile = AddFile( sName.c_str(), bNew );
				if ( ! bNew )
				{
					m_nVolume -= pFile->m_nSize;
					if ( RazaStrICmp( pFile->m_sName.c_str(), sName.c_str() ) )
					{
						Library.RemoveFile( pFile );
						pFile->m_sName = sName;
						Library.AddFile( pFile );
						bChanged = TRUE;
					}
				}
				else
					bChanged = TRUE;

				

				if ( pFile->ThreadScan( nScanCookie, nLongSize, &tLastWrite ) )
					bChanged = TRUE;

				m_nVolume += pFile->m_nSize;
			}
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
	std::lock_guard< decltype(Library.m_pSection) > oLock( Library.m_pSection );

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

	if ( Settings.Library.WatchFolders )
	{
		if ( m_pMonitor == nullptr )
		{
			auto* pState = new FolderWatchState();
			pState->sPathUtf8 = RazaUtf16ToUtf8( m_sPath.c_str() );
			m_pMonitor = pState;
			UVLoop.Post( FolderStartThunk, pState );
		}
		else if ( m_pMonitor->bChanged.exchange( false, std::memory_order_relaxed ) )
		{
			bChanged = TRUE;
		}
	}
	else if ( m_pMonitor != nullptr )
	{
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

void CLibraryFolder::Maintain(BOOL /*bAdd*/)
{
	// Headless build: Windows Explorer desktop.ini customization is not applicable.
}
