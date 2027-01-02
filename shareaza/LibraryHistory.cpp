#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "Library.h"
#include "LibraryHistory.h"
#include "SharedFile.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CLibraryHistory LibraryHistory;

//////////////////////////////////////////////////////////////////////
// CLibraryHistory construction

CLibraryHistory::CLibraryHistory()
{
	LastSeededTorrent.m_sName.clear();
	LastSeededTorrent.m_sPath.clear();

	LastSeededTorrent.m_oBTH.clear();
	LastSeededTorrent.m_tLastSeeded		= 0;
	LastSeededTorrent.m_nUploaded		= 0;
	LastSeededTorrent.m_nDownloaded		= 0;

	LastCompletedTorrent.m_sName.clear();
	LastCompletedTorrent.m_sPath.clear();
	LastCompletedTorrent.m_oBTH.clear();
	LastCompletedTorrent.m_tLastSeeded	= 0;
	LastCompletedTorrent.m_nUploaded	= 0;
	LastCompletedTorrent.m_nDownloaded	= 0;
}

CLibraryHistory::~CLibraryHistory()
{
	assert( m_pList.empty() );
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory file list

intptr_t CLibraryHistory::GetCount() const
{
	return m_pList.size();
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory clear

void CLibraryHistory::Clear()
{
	for ( CLibraryRecent* pRecent : m_pList )
		delete pRecent;
	m_pList.clear();
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory check

bool CLibraryHistory::Check(CLibraryRecent* pRecent, int32_t nScope) const
{
	if ( nScope == 0 )
		return ( std::find( m_pList.begin(), m_pList.end(), pRecent ) != m_pList.end() );

	for ( CLibraryRecent* pExisting : m_pList )
	{
		if ( nScope <= 0 )
			break;
		if ( pRecent == pExisting )
			return true;
		if ( pExisting->m_pFile != nullptr )
			nScope--;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory lookups

CLibraryRecent* CLibraryHistory::GetByPath(const wchar_t* pszPath) const
{
	for ( CLibraryRecent* pRecent : m_pList )
	{
		if ( RazaStrICmp( pRecent->m_sPath.c_str(), pszPath ) == 0 )
			return pRecent;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory add new download

void CLibraryHistory::Add(const wchar_t* pszPath, const CDownload* pDownload)
{
	std::unique_lock< decltype(Library.m_pSection) > pLock( Library.m_pSection );

	CLibraryRecent* pRecent = GetByPath( pszPath );
	if ( pRecent == nullptr )
	{
		pRecent = new CLibraryRecent( pszPath, pDownload );
		if ( pRecent )
		{
			m_pList.push_front( pRecent );
			Prune();
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory submit a library file

void CLibraryHistory::Submit(CLibraryFile* pFile)
{
	std::unique_lock< decltype(Library.m_pSection) > pLock( Library.m_pSection );

	if ( CLibraryRecent* pRecent = GetByPath( pFile->GetPath().c_str() ) )
	{
		if ( pRecent->m_pFile == nullptr )
		{
			pRecent->m_pFile = pFile;

			pFile->OnVerifyDownload( pRecent );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory prune list to a fixed size

void CLibraryHistory::Prune()
{
	const auto tNow = std::chrono::system_clock::now();

	for ( auto it = m_pList.end() ; it != m_pList.begin() ; )
	{
		--it;
		CLibraryRecent* pRecent = *it;

		if ( ! pRecent->m_pFile )
			// Keep not verified files
			continue;

		const uint32_t nDays = static_cast< uint32_t >(
			std::chrono::duration_cast< std::chrono::hours >( tNow - pRecent->m_tAdded ).count() / 24 );
		if ( nDays > Settings.Library.HistoryDays ||
			GetCount() > (int32_t)Settings.Library.HistoryTotal )
		{
			delete pRecent;
			it = m_pList.erase( it );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory file delete handler

void CLibraryHistory::OnFileDelete(CLibraryFile* pFile)
{
	std::unique_lock< decltype(Library.m_pSection) > pLock( Library.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); ++it )
	{
		CLibraryRecent* pRecent = *it;

		if ( pRecent->m_pFile == pFile )
		{
			delete pRecent;
			m_pList.erase( it );
			break;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryHistory serialize

//////////////////////////////////////////////////////////////////////
// CLibraryHistory XML serialization

void CLibraryHistory::ToXML(tinyxml2::XMLElement* pNode)
{
	for ( CLibraryRecent* pRecent : m_pList )
	{
		if ( pRecent->m_pFile != nullptr )
			pRecent->ToXML( (pNode)->InsertNewChildElement( "recent" ) );
	}

	if ( ! LastSeededTorrent.m_sPath.empty() )
	{
		tinyxml2::XMLElement* pElem = (pNode)->InsertNewChildElement( "seededTorrent" );
		{ std::string strVal = Conv::Utf8( LastSeededTorrent.m_sPath ); if ( !strVal.empty() ) (pElem)->SetAttribute( "path", strVal.c_str() ); };
		{ std::string strVal = Conv::Utf8( LastSeededTorrent.m_sName ); if ( !strVal.empty() ) (pElem)->SetAttribute( "name", strVal.c_str() ); };
		{ std::string strTime = Conv::UnixTimeToIso( LastSeededTorrent.m_tLastSeeded ); if ( !strTime.empty() ) (pElem)->SetAttribute( "lastSeeded", strTime.c_str() ); };
		if ( LastSeededTorrent.m_oBTH ) (pElem)->SetAttribute( "bth", Conv::Utf8( (LastSeededTorrent.m_oBTH).toString< Hashes::base16Encoding >() ).c_str() );
	}
}

bool CLibraryHistory::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return false;

	Clear();

	for ( const tinyxml2::XMLElement* pRecentElem = pNode->FirstChildElement( "recent" ) ; pRecentElem ; pRecentElem = pRecentElem->NextSiblingElement( "recent" ) )
	{
		CLibraryRecent* pRecent = new CLibraryRecent();
		if ( ! pRecent )
			RazaThrowMemoryException();
		if ( pRecent->FromXML( pRecentElem ) && pRecent->m_pFile )
			m_pList.push_back( pRecent );
		else
			delete pRecent;
	}

	if ( const tinyxml2::XMLElement* pElem = pNode->FirstChildElement( "seededTorrent" ) )
	{
		LastSeededTorrent.m_sPath = Conv::Wide( (pElem)->Attribute( "path" ) );
		LastSeededTorrent.m_sName = Conv::Wide( (pElem)->Attribute( "name" ) );
		LastSeededTorrent.m_tLastSeeded = Conv::IsoToUnixTime( (pElem)->Attribute( "lastSeeded" ) );
		Hashes::BtPureHash tmp;
		{ const char* pszHash = (pElem)->Attribute( "bth" ); if ( pszHash && *pszHash ) (tmp).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };
		LastSeededTorrent.m_oBTH = tmp;
	}

	Prune();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryRecent construction

CLibraryRecent::CLibraryRecent()
	: m_pFile		( nullptr )
{
	std::memset( &m_tAdded, 0,  sizeof( m_tAdded ) );
}

CLibraryRecent::CLibraryRecent(const wchar_t* pszPath, const CDownload* pDownload)
	: m_pFile		( nullptr )
	, m_sPath		( pszPath )
{
	if ( pDownload )
	{
		m_oSHA1 = pDownload->m_oSHA1;
		if ( pDownload->m_bSHA1Trusted ) m_oSHA1.signalTrusted();
		m_oTiger = pDownload->m_oTiger;
		if ( pDownload->m_bTigerTrusted ) m_oTiger.signalTrusted();
		m_oED2K = pDownload->m_oED2K;
		if ( pDownload->m_bED2KTrusted ) m_oED2K.signalTrusted();
		m_oBTH = pDownload->m_oBTH;
		if ( pDownload->m_bBTHTrusted ) m_oBTH.signalTrusted();
		m_oMD5 = pDownload->m_oMD5;
		if ( pDownload->m_bMD5Trusted ) m_oMD5.signalTrusted();
		m_sSources = pDownload->GetSourceURLs();
	}
	m_tAdded = std::chrono::system_clock::now();	
}

//////////////////////////////////////////////////////////////////////
// CLibraryRecent XML serialization

void CLibraryRecent::ToXML(tinyxml2::XMLElement* pNode) const
{
	{ std::string strTime = Conv::FileTimeToIso( m_tAdded ); if ( !strTime.empty() ) (pNode)->SetAttribute( "added", strTime.c_str() ); };
	(pNode)->SetAttribute( "index", (uint32_t)m_pFile->m_nIndex );
}

bool CLibraryRecent::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return false;

	Conv::IsoToFileTime( (pNode)->Attribute( "added" ), m_tAdded );

	const uint32_t nIndex = (uint32_t)(pNode)->UnsignedAttribute( "index" );
	if ( ( m_pFile = Library.LookupFile( nIndex ) ) != nullptr )
	{
		m_sPath = m_pFile->GetPath();
		m_oSHA1 = m_pFile->m_oSHA1;
		m_oTiger = m_pFile->m_oTiger;
		m_oED2K = m_pFile->m_oED2K;
		m_oBTH = m_pFile->m_oBTH;
		m_oMD5 = m_pFile->m_oMD5;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryRecent serialize

