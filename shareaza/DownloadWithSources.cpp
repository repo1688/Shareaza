#include "StdAfx.h"

#include "Shareaza.h"

#include "Settings.h"

#include "Download.h"

#include "DownloadGroups.h"

#include "DownloadSource.h"

#include "DownloadTransfer.h"

#include "DownloadWithSources.h"

#include "Downloads.h"

#include "Library.h"

#include "MatchObjects.h"

#include "Neighbours.h"

#include "Network.h"

#include "QueryHashMaster.h"

#include "QueryHit.h"

#include "Registry.h"

#include "Schema.h"

#include "SchemaCache.h"

#include "Security.h"

#include "ShareazaURL.h"

#include "SharedFile.h"

#include "Transfer.h"

#include "Transfers.h"

#include "VendorCache.h"

#include "XML.h"

#include <tinyxml2.h>

#include "ValueConv.h"

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources construction

CDownloadWithSources::CDownloadWithSources()

	: m_nG1SourceCount	( 0 )

	, m_nG2SourceCount	( 0 )

	, m_nEdSourceCount	( 0 )

	, m_nHTTPSourceCount( 0 )

	, m_nBTSourceCount	( 0 )

	, m_nFTPSourceCount	( 0 )

	, m_nDCSourceCount	( 0 )

	, m_pXML			( nullptr )

{

}

CDownloadWithSources::~CDownloadWithSources()

{

	ClearSources();

	delete m_pXML;

	for ( CFailedSource* pFailed : m_pFailedSources )

		delete pFailed;

	m_pFailedSources.clear();

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources list access

const std::list< CDownloadSource* >& CDownloadWithSources::GetList() const

{
	return m_pSources;

}

intptr_t CDownloadWithSources::GetCount() const

{
	return m_pSources.size();

}

bool CDownloadWithSources::HasMetadata() const

{

	return ( m_pXML != nullptr );

}

bool CDownloadWithSources::IsFewOnlineSources() const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	uint32_t nCount = 0;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( pSource->IsOnline() ) 

			nCount++;

		if ( nCount >= Settings.Downloads.MinSources ) 

			return false;

	}

	return true;

}

uint32_t CDownloadWithSources::GetSourceCount(bool bNoPush, bool bSane) const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( ! bNoPush && ! bSane )

		return (uint32_t)GetCount();

	uint64_t tNow = uv_hrtime();

	uint32_t nCount = 0;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( ! bNoPush || ! pSource->m_bPushOnly )

		{

			if ( ! bSane || (

			   ( pSource->m_tAttempt < tNow ||

				 pSource->m_tAttempt - tNow <= 900000ull * 1000000ull ) &&

				 ! pSource->m_bKeep ) )

			{

				nCount++;

			}

		}

	}

	return nCount;

}

uint32_t CDownloadWithSources::GetEffectiveSourceCount() const

{

	bool bIsG1Allowed = Settings.Gnutella1.EnableToday  || ! Settings.Connection.RequireForTransfers;

	bool bIsG2Allowed = Settings.Gnutella2.EnableToday  || ! Settings.Connection.RequireForTransfers;

	bool bIsEdAllowed = Settings.eDonkey.EnableToday    || ! Settings.Connection.RequireForTransfers;

	bool bIsBtAllowed = Settings.BitTorrent.EnableToday || ! Settings.Connection.RequireForTransfers;

	bool bIsDCAllowed = Settings.DC.EnableToday || ! Settings.Connection.RequireForTransfers;

	uint32_t nResult = m_nFTPSourceCount;

	if ( bIsG1Allowed )

		nResult += m_nG1SourceCount;

	if ( bIsG2Allowed )

		nResult += m_nG2SourceCount;

	if ( bIsG1Allowed || bIsG2Allowed )

		nResult += m_nHTTPSourceCount;

	if ( bIsEdAllowed )

		nResult += m_nEdSourceCount;

	if ( bIsBtAllowed )

		nResult += m_nBTSourceCount;

	if ( bIsDCAllowed )

		nResult += m_nDCSourceCount;

	return nResult;

}

uint32_t CDownloadWithSources::GetBTSourceCount(bool bNoPush) const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	uint64_t tNow = uv_hrtime();

	uint32_t nCount = 0;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( ( pSource->m_nProtocol == PROTOCOL_BT ) &&									// Only counting BT sources

			 ( pSource->m_tAttempt < tNow || pSource->m_tAttempt - tNow <= 900000ull * 1000000ull ) &&	// Don't count dead sources

			 ( ! pSource->m_bPushOnly || ! bNoPush ) )									// Push sources might not be counted

		{

			nCount++;

		}

	}

	return nCount;

}

uint32_t CDownloadWithSources::GetED2KCompleteSourceCount() const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	uint64_t tNow = uv_hrtime();

	uint32_t nCount = 0;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( ( ! pSource->m_bPushOnly ) &&						// Push sources shouldn't be counted since you often cannot reach them

			 ( pSource->m_tAttempt < tNow || pSource->m_tAttempt - tNow <= 900000ull * 1000000ull ) &&	// Only count sources that are probably active

			 ( pSource->m_nProtocol == PROTOCOL_ED2K ) &&		// Only count ed2k sources

             ( pSource->m_oAvailable.empty() && pSource->IsOnline() ) )	// Only count complete sources

		{

			nCount++;

		}

	}

	return nCount;

}

bool CDownloadWithSources::CheckSource(CDownloadSource* pCheck) const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	return ( std::find( m_pSources.begin(), m_pSources.end(), pCheck ) != m_pSources.end() );

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources clear

void CDownloadWithSources::ClearSources()

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		pSource->Remove();

	}

	m_pSources.clear();

	m_nG1SourceCount	= 0;

	m_nG2SourceCount	= 0;

	m_nEdSourceCount	= 0;

	m_nHTTPSourceCount	= 0;

	m_nBTSourceCount	= 0;

	m_nFTPSourceCount	= 0;

	m_nDCSourceCount	= 0;

	SetModified();

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources add a query-hit source

bool CDownloadWithSources::AddSource(const CShareazaFile* pHit, bool bForce)

{
	const bool bHasHash = HasHash();

	const bool bHitHasHash = pHit->HasHash();

	const bool bHitHasName = ( pHit->m_sName.length() != 0 );

	const bool bHitHasSize = ( pHit->m_nSize != 0 && pHit->m_nSize != SIZE_UNKNOWN );

	bool bHash = false;

	bool bUpdated = false;

	if ( ! bForce )

	{

		if ( m_oSHA1 && pHit->m_oSHA1 )

		{

			if ( m_oSHA1 != pHit->m_oSHA1 ) return false;

			bHash = true;

		}

		if ( m_oTiger && pHit->m_oTiger )

		{

			if ( m_oTiger != pHit->m_oTiger ) return false;

			bHash = true;

		}

        if ( m_oED2K && pHit->m_oED2K )

		{

			if ( m_oED2K != pHit->m_oED2K ) return false;

			bHash = true;

		}

		if ( m_oMD5 && pHit->m_oMD5 )

		{

			if ( m_oMD5 != pHit->m_oMD5 ) return false;

			bHash = true;

		}

		// BTH check is a last chance

		if ( ! bHash && m_oBTH && pHit->m_oBTH )

		{

			if ( m_oBTH != pHit->m_oBTH ) return false;

			bHash = true;

		}

	}

	if ( ! bHash && ! bForce )

	{

		if ( Settings.General.HashIntegrity ) return false;

		if ( m_sName.empty() || ! bHitHasName ) return false;

		if ( m_nSize == SIZE_UNKNOWN || ! bHitHasSize ) return false;

		if ( m_nSize != pHit->m_nSize ) return false;

		if ( RazaStrICmp( m_sName.c_str(), pHit->m_sName.c_str() ) ) return false;

	}

	if ( m_nSize != SIZE_UNKNOWN && bHasHash && bHitHasSize && m_nSize != pHit->m_nSize )

		return false;

	if ( !m_oSHA1 && pHit->m_oSHA1 )

	{

		m_oSHA1 = pHit->m_oSHA1;

		bUpdated = true;

	}

    if ( !m_oTiger && pHit->m_oTiger )

	{

		m_oTiger = pHit->m_oTiger;

		bUpdated = true;

	}

    if ( !m_oED2K && pHit->m_oED2K )

	{

		m_oED2K = pHit->m_oED2K;

		bUpdated = true;

	}

	if ( !m_oBTH && pHit->m_oBTH )

	{

		m_oBTH = pHit->m_oBTH;

		bUpdated = true;

	}

	if ( !m_oMD5 && pHit->m_oMD5 )

	{

		m_oMD5 = pHit->m_oMD5;

		bUpdated = true;

	}

	if ( ( m_sName.empty() || ( !bHasHash && bHitHasHash ) ) && bHitHasName )

	{

		bUpdated = Rename( pHit->m_sName );

	}

	if ( ( m_nSize == SIZE_UNKNOWN || ( !bHasHash && bHitHasHash ) ) && bHitHasSize )

	{

		bUpdated = Resize( pHit->m_nSize );

	}

	if ( m_nBitrate == 0 && (pHit->m_nBitrate > 0) )

	{

		m_nBitrate = pHit->m_nBitrate;

	}

	if ( bUpdated )

	{

		// Re-link

		DownloadGroups.Link( static_cast< CDownload* >( this ) );

		static_cast< CDownload* >( this )->m_bUpdateSearch = true;

		QueryHashMaster.Invalidate();

	}

	return true;

}

bool CDownloadWithSources::AddSourceHit(const CQueryHit* pHit, bool bForce)

{

	std::lock_guard< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection );

	if ( ! AddSource( pHit, bForce ) )

		return false;

	if ( Settings.Downloads.Metadata && m_pXML == nullptr && pHit->m_pXML && pHit->m_pSchema )

	{

		m_pXML = pHit->m_pSchema->Instantiate( true );

		m_pXML->AddElement( pHit->m_pXML->Clone() );

		pHit->m_pSchema->Validate( m_pXML, true );

	}

	if ( m_nBitrate == 0 && pHit->m_pXML && pHit->m_pSchema ){

		uint64_t nLength = 0;

		std::wstring sMinutes = pHit->m_pXML->GetAttributeValue(L"minutes");

		std::wstring sSeconds = pHit->m_pXML->GetAttributeValue(L"seconds");

		if (!sMinutes.empty())

		{

			double nMins = 0.0;

			std::swscanf( sMinutes.c_str(), L"%lf", &nMins );

			nLength = (uint64_t)( nMins * (double)60 );	// Convert to seconds

		}

		if (!sSeconds.empty())
		{
			int64_t nParsed = 0;
			if ( RazaParseI64( sSeconds.c_str(), &nParsed ) ) nLength = (uint64_t)nParsed;
		}

		if (m_nSize > 0 && nLength > 0)

			m_nBitrate = (m_nSize / nLength) * 8;

	}

	/*

	if ( pHit->m_nProtocol == PROTOCOL_ED2K )

	{

		Neighbours.FindDonkeySources( pHit->m_oED2K,

			(in_addr*)pHit->m_oClientID.begin(), (WORD)pHit->m_oClientID.begin()[1] );

	}

	*/

	// No URL, stop now with success

	if ( pHit->m_sURL.length() )

	{

		if ( ! AddSourceInternal( new CDownloadSource( (CDownload*)this, pHit ) ) )

		{

			return false;

		}

	}

	return true;

}

bool CDownloadWithSources::AddSourceHit(const CMatchFile* pMatchFile, bool bForce)

{

	std::lock_guard< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection );

	bool bRet = AddSource( pMatchFile, bForce );

	// Best goes first if forced

	const CQueryHit* pBestHit = pMatchFile->GetBest();

	if ( bForce && pBestHit )

	{

		bRet = AddSourceHit( pBestHit, true ) || bRet;

	}

	for ( const CQueryHit* pHit = pMatchFile->GetHits() ; pHit; pHit = pHit->m_pNext )

	{

		if ( bForce )

		{

			// Best already added

			if ( pHit != pBestHit )

			{

				bRet = AddSourceHit( pHit, true ) || bRet;

			}

		}

		else

		{

			bRet = AddSourceHit( pHit, false ) || bRet;

		}

	}

	return bRet;

}

bool CDownloadWithSources::AddSourceHit(const CShareazaURL& oURL, bool bForce, int32_t nRedirectionCount)

{

	std::lock_guard< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection );

	if ( ! AddSource( &oURL, bForce ) )

		return false;

	if ( oURL.m_pTorrent )

	{

		((CDownload*)this)->SetTorrent( oURL.m_pTorrent );

	}

	for ( std::wstring sURLs = oURL.m_sURL; sURLs.length(); )

	{

		size_t nStop = sURLs.find_first_of( L"," );

		std::wstring sURL = ( nStop == std::wstring::npos ) ? sURLs : sURLs.substr( 0, nStop );

		sURLs.erase( 0, std::min( size_t( sURL.length() + 1 ), sURLs.size() ) );

		sURL.erase( 0, sURL.find_first_not_of( L" \t\r\n" ) ), sURL.erase( sURL.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( sURL.length() )

		{

			if ( ! AddSourceURL( sURL.c_str(), nullptr, nRedirectionCount, false, bForce ) )

			{

				return false;

			}

		}

	}

	return true;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources add miscellaneous sources

bool CDownloadWithSources::AddSourceED2K(uint32_t nClientID, uint16_t nClientPort, uint32_t nServerIP, uint16_t nServerPort, const Hashes::Guid& oGUID)

{

	return AddSourceInternal( new CDownloadSource( (CDownload*)this, nClientID, nClientPort, nServerIP, nServerPort, oGUID ) );

}

bool CDownloadWithSources::AddSourceBT(const Hashes::BtGuid& oGUID, const in_addr* pAddress, uint16_t nPort, bool bIgnoreLocalIP)

{

	// Unreachable (Push) BT sources should never be added.

	if ( Network.IsFirewalledAddress( pAddress, Settings.Connection.IgnoreOwnIP, bIgnoreLocalIP ) )

		return false;

	return AddSourceInternal( new CDownloadSource( (CDownload*)this, oGUID, pAddress, nPort ) );

}

bool CDownloadWithSources::AddSourceBT(const Hashes::BtGuid& oGUID, const in6_addr* pAddress, uint16_t nPort, bool bIgnoreLocalIP)

{

	// Unreachable (Push) BT sources should never be added.

	if ( Network.IsFirewalledAddress( pAddress, Settings.Connection.IgnoreOwnIP, bIgnoreLocalIP ) )

		return false;

	return AddSourceInternal( new CDownloadSource( (CDownload*)this, oGUID, pAddress, nPort ) );

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources add a single URL source

bool CDownloadWithSources::AddSourceURL(const wchar_t* pszURL, const std::chrono::system_clock::time_point* pLastSeen, int32_t nRedirectionCount, bool bFailed, bool bForce, bool bPartialSame )

{

	if ( pszURL == nullptr || *pszURL == 0 )

		return false;

	if ( nRedirectionCount > 5 )

		return false; // No more than 5 redirections

	bool bHashAuth = false;

	CShareazaURL pURL;

	if ( *pszURL == '@' )

	{

		bHashAuth = true;

		pszURL++;

	}

	if ( ! pURL.Parse( pszURL ) )

		return false;	// Wrong URL

	if ( pURL.m_nAction == CShareazaURL::uriHost &&

		 pURL.m_nProtocol == PROTOCOL_DC )

	{

		// Connect to specified DC++ hub for future searches

		Network.ConnectTo( pURL.m_sName.c_str(), pURL.m_nPort, PROTOCOL_DC );

		return false;

	}

	if ( pURL.m_nAction != CShareazaURL::uriDownload &&

		 pURL.m_nAction != CShareazaURL::uriSource )

		return false;	// Wrong URL type

	if ( pURL.m_pAddress.s_addr == 0x0100007f )

	{

		if ( Settings.Connection.IgnoreOwnIP )

			return false;

	}

	else if ( pURL.m_pAddress.s_addr != INADDR_ANY && pURL.m_pAddress.s_addr != INADDR_NONE )

	{

		if ( Network.IsFirewalledAddress( &pURL.m_pAddress, Settings.Connection.IgnoreOwnIP ) ||

			 Network.IsReserved( &pURL.m_pAddress ) )

			 return false;	// Unreachable URL

	}

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( CFailedSource* pBadSource = LookupFailedSource( pszURL ) )

	{

		// Add a positive vote, add to the downloads if the negative votes compose

		// less than 2/3 of total.

		int32_t nTotal = pBadSource->m_nPositiveVotes + pBadSource->m_nNegativeVotes + 1;

		if ( bFailed )

			pBadSource->m_nNegativeVotes++;

		else

			pBadSource->m_nPositiveVotes++;

		if ( nTotal > 30 && pBadSource->m_nNegativeVotes / nTotal > 2 / 3 )

			return false;

	}

	else if ( bFailed )

	{

		AddFailedSource( pszURL, false );

		VoteSource( pszURL, false );

		return true;

	}

	if ( ! AddSource( &pURL, bForce ) )

		// Not match

		return false;

	return AddSourceInternal( new CDownloadSource( static_cast< const CDownload* >( this ), pszURL, bHashAuth, pLastSeen, nRedirectionCount ) );

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources add several URL sources

int32_t CDownloadWithSources::AddSourceURLs(const wchar_t* pszURLs, bool bFailed, bool bPartialSame)

{

	int32_t nCount = 0;

	std::map< std::wstring, std::chrono::system_clock::time_point > oUrls;

	SplitStringToURLs( pszURLs, oUrls );

	for ( auto& [strURL, tSeen] : oUrls )

	{

		if ( AddSourceURL( strURL.c_str(), ( tSeen != std::chrono::system_clock::time_point() ) ? &tSeen : nullptr, 0, bFailed, 0, bPartialSame ) )

		{

			if ( bFailed )

			{

			}

			else

			{

			}

			nCount++;

		}

	}

	return nCount;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources add pre-configured peers from reg.xml <PreConnect>

bool CDownloadWithSources::AddPreConnectSources()

{

	static std::vector< CPreConnectItem > oItems;

	static bool bLoaded = false;

	if ( ! bLoaded )

	{

		CRegistry::GetPreConnect( oItems );

		bLoaded = true;

	}

	if ( oItems.empty() )

		return false;

	bool bAdded = false;

	const uint64_t tNow = uv_hrtime();

	static std::vector< uint64_t > oLastAdded( oItems.size(), 0 );

	for ( size_t i = 0; i < oItems.size(); ++i )

	{

		const CPreConnectItem& oItem = oItems[ i ];

		if ( oLastAdded[ i ] != 0 && (uint64_t)( tNow - oLastAdded[ i ] ) < 10000ull * 1000000ull )

			continue;

		in_addr addr;

		std::string sHost = Conv::Utf8( oItem.m_sHost );

		if ( inet_pton( AF_INET, sHost.c_str(), &addr ) != 1 )

			continue;

		PROTOCOLID nProto = PROTOCOL_NULL;

		if ( oItem.m_sProtocol == L"bt" )

		{

			if ( ! m_oBTH )

				continue;

			nProto = PROTOCOL_BT;

		}

		else if ( oItem.m_sProtocol == L"ed2k" )

		{

			if ( ! m_oED2K )

				continue;

			nProto = PROTOCOL_ED2K;

		}

		else

			continue;

		// Reuse an existing source for the same endpoint instead of creating and deleting a duplicate

		CDownloadSource* pExisting = nullptr;

		for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

		{

			CDownloadSource* p = *itSource++;

			if ( p->m_pAddress.s_addr == addr.s_addr && p->m_nPort == oItem.m_nPort )

			{

				pExisting = p;

				break;

			}

		}

		if ( pExisting )

		{

			if ( ! pExisting->m_bPreConnect )

			{

				pExisting->m_bPreConnect = true;

				SortSource( pExisting, true );

			}

			continue;

		}

		CDownloadSource* pSource = nullptr;

		if ( nProto == PROTOCOL_BT )

			pSource = new CDownloadSource( (CDownload*)this, Hashes::BtGuid(), &addr, oItem.m_nPort );

		else

			pSource = new CDownloadSource( (CDownload*)this, (uint32_t)addr.s_addr, oItem.m_nPort, 0, 0, Hashes::Guid() );

		if ( pSource == nullptr )

			continue;

		pSource->m_bPreConnect = true;

		if ( AddSourceInternal( pSource ) )

		{

			SortSource( pSource, true );

			oLastAdded[ i ] = tNow;

			bAdded = true;

		}

	}

	return bAdded;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources internal source adder

bool CDownloadWithSources::AddSourceInternal(CDownloadSource* pSource)

{

	if ( ! pSource )

		// Out of memory

		return false;

	//Check/Reject if source is invalid

	if ( ! pSource->m_bPreConnect && ! pSource->m_bPushOnly )

	{

		//Reject invalid IPs (Sometimes ed2k sends invalid 0.x.x.x sources)

		if ( RazaIpv4Octet( pSource->m_pAddress, 1 ) == 0 || pSource->m_nPort == 0 )

		{

			if ( ! pSource->IsIPv6Source() )

			{

				delete pSource;

				return false;

			}

		}

		//Reject if source is the local IP/port

		if ( Network.IsSelfIP( pSource->m_pAddress ) )

		{

			if ( ( pSource->m_nServerPort == 0 &&

				Settings.Connection.InPort == pSource->m_nPort ) ||

				Settings.Connection.IgnoreOwnIP )

			{

				delete pSource;

				return false;

			}

		}

	}

	else if ( ! pSource->m_bPreConnect && pSource->m_nProtocol == PROTOCOL_ED2K )

	{

		//Reject invalid server IPs (Sometimes ed2k sends invalid 0.x.x.x sources)

		if ( RazaIpv4Octet( pSource->m_pServerAddress, 1 ) == 0 )

		{

			delete pSource;

			return false;

		}

	}

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( pSource->m_nRedirectionCount == 0 ) // Don't check for existing sources if source is a redirection

	{

		bool bDeleteSource = false;

		bool bHTTPSource = pSource->IsHTTPSource() || pSource->IsSSLSource();

		bool bNeedHTTPSource = ! bHTTPSource &&

			Settings.Gnutella2.EnableToday &&

			VendorCache.IsExtended( pSource->m_sServer.c_str() );

		// Remove unneeded sources

		for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

		{

			CDownloadSource* pExisting = *itSource++;

			assert( pSource != pExisting );

			if ( pExisting->Equals( pSource ) ) // IPs and ports are equal

			{

				bool bExistingHTTPSource = pExisting->IsHTTPSource() || pExisting->IsSSLSource();

				pExisting->SetLastSeen();

				if ( pSource->m_bPreConnect && pExisting->m_nProtocol == pSource->m_nProtocol )

				{

					pExisting->m_bPreConnect = true;

					SortSource( pExisting, true );

				}

				if ( bNeedHTTPSource && bExistingHTTPSource )

					bNeedHTTPSource = false;

				if ( ( pExisting->m_nProtocol == pSource->m_nProtocol ) ||

					 ( bExistingHTTPSource && bHTTPSource ) )

				{

					// Same protocol

					bDeleteSource = true;

				}

				else if ( ! pExisting->IsIdle() )

				{

					// We already downloading so we can remove new non-HTTP source

					if ( bExistingHTTPSource && ! bHTTPSource )

					{

						bDeleteSource = true;

					}

				}

				else

				{

					// We are not downloading so we can replace non-HTTP source with a new one

					if ( ! bExistingHTTPSource && bHTTPSource )

					{

						// Set connection delay the same as for the old source

						pSource->m_tAttempt = pExisting->m_tAttempt;

						pExisting->Remove( true, false );

					}

				}

			}

		}

		if ( bDeleteSource )

		{

			delete pSource;

			SetModified();

			return false;

		}

		// Make additional G2 source from the existing non-HTTP Shareaza source

		if ( bNeedHTTPSource )

		{

			std::wstring strURL = GetURL( pSource->m_pAddress, pSource->m_nPort );

			if ( strURL.length() )

			{

				if ( CDownloadSource* pG2Source  = new CDownloadSource( (CDownload*)this, strURL.c_str() ) )

				{

					pG2Source->m_sServer = pSource->m_sServer;		// Copy user-agent

					pG2Source->m_tAttempt = pSource->m_tAttempt;	// Set the same connection delay

					pG2Source->m_nProtocol = PROTOCOL_HTTP;

					AddSourceInternal( pG2Source );

				}

			}

		}

	}

	// Trimming extra sources - Idle and bad or busy (PreConnect sources are never trimmed)

	uint32_t nPreConnect = 0;

	for ( CDownloadSource* pExisting : m_pSources )

		if ( pExisting->m_bPreConnect ) nPreConnect++;

	uint32_t nLimit = Settings.Downloads.SourcesWanted + nPreConnect + ( pSource->m_bPreConnect ? 1u : 0u );

	uint32_t nSourceCount = GetEffectiveSourceCount();

#ifdef _DEBUG

	const auto tNow = std::chrono::system_clock::now();

#endif

	if ( nSourceCount >= nLimit )

	{

		CSortedSources oIdleSources;

		for ( auto itSource = m_pSources.rbegin(); itSource != m_pSources.rend() && nSourceCount >= nLimit; )

		{

			CDownloadSource* pExisting = *itSource++;

			if ( pExisting->IsIdle() && ! pExisting->m_bPreConnect )

			{

				if ( pExisting->m_nFailures || pExisting->m_nBusyCount )

				{

#ifdef _DEBUG

					std::wstring strGUID = pExisting->m_oGUID.toString< Hashes::base16Encoding >();

					for ( wchar_t& ch : strGUID ) ch = (wchar_t)RazaToUpper16( ch );

					wprintf( L"Removed extra source %s %s (%lld seconds old)\n", pExisting->m_sURL.c_str(), strGUID.c_str(), (long long)std::chrono::duration_cast< std::chrono::seconds >( tNow - pExisting->m_tLastSeen ).count() );

#endif

					RemoveSource( pExisting, false );

					delete pExisting;

					nSourceCount = GetEffectiveSourceCount();

				}

				else

				{

					oIdleSources.insert( pExisting );

				}

			}

		}

		// Remove older sources first

		for ( CSortedSources::const_iterator i = oIdleSources.begin(); i != oIdleSources.end() && nSourceCount >= nLimit; ++i )

		{

			CDownloadSource* pExisting = (*i);

#ifdef _DEBUG

			std::wstring strGUID = pExisting->m_oGUID.toString< Hashes::base16Encoding >();

			for ( wchar_t& ch : strGUID ) ch = (wchar_t)RazaToUpper16( ch );

			wprintf( L"Removed extra source %s %s (%lld seconds old)\n", pExisting->m_sURL.c_str(), strGUID.c_str(), (long long)std::chrono::duration_cast< std::chrono::seconds >( tNow - pExisting->m_tLastSeen ).count() );

#endif

			RemoveSource( pExisting, false );

			delete pExisting;

			nSourceCount = GetEffectiveSourceCount();

		}

		if ( nSourceCount >= nLimit )

		{

			// Still too many sources

#ifdef _DEBUG

			wprintf( L"Ignored extra source %s %s due sources limit %u\n", pSource->m_sURL.c_str(), pSource->m_oGUID.toString< Hashes::base16Encoding >().c_str(), Settings.Downloads.SourcesWanted );

#endif

			delete pSource;

			return false;

		}

	}

	InternalAdd( pSource );

	SetModified();

	return true;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources query for URLs

std::wstring CDownloadWithSources::GetSourceURLs(std::list< std::wstring >* pState, int32_t nMaximum, PROTOCOLID nProtocol, CDownloadSource* pExcept) const

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	std::wstring strSources;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( pSource != pExcept && pSource->m_bPushOnly == false &&

			 ( ( pSource->m_nFailures == 0 && pSource->m_bReadContent ) || nProtocol == PROTOCOL_NULL ) &&

			 ( pSource->m_bSHA1 || pSource->m_bTiger || pSource->m_bED2K || pSource->m_bBTH  || pSource->m_bMD5 ) &&

			 ( pState == nullptr || std::find( pState->begin(), pState->end(), pSource->m_sURL ) == pState->end() ) )

		{

			// Only return appropriate sources

			if ( ( nProtocol == PROTOCOL_HTTP ) && ( pSource->m_nProtocol != PROTOCOL_HTTP ) ) continue;

			if ((nProtocol == PROTOCOL_SSL) && (pSource->m_nProtocol != PROTOCOL_SSL)) continue;

			if ( ( nProtocol == PROTOCOL_G1 ) && ( pSource->m_nGnutella != 1 ) ) continue;

			if ( pState != nullptr ) pState->push_back( pSource->m_sURL );

			if ( nProtocol == PROTOCOL_G1 )

			{

				if ( strSources.length() )

					strSources += ',';

				strSources += WideFromAscii( inet_ntoa( pSource->m_pAddress  ) );

				std::wstring strURL;

				strURL = std::to_wstring( pSource->m_nPort );

				strSources += L':';

				strSources += strURL;

			}

			else if ( pSource->m_sURL.find(  L"Zhttp://"  ) != std::wstring::npos ||

				pSource->m_sURL.find(  L"Z%2C http://"  ) != std::wstring::npos )

			{

				// Ignore buggy URLs

				#ifndef NDEBUG
				fprintf( stderr, "CDownloadWithSources::GetSourceURLs() Bad URL: %ls\n", pSource->m_sURL.c_str() );
				#else
				;
				#endif

			}

			else

			{

				std::wstring strURL = pSource->m_sURL;

				/* Replace */ for ( size_t rpos = 0; ( rpos = strURL.find(  L",", rpos ) ) != std::wstring::npos; ) { strURL.replace( rpos, wcslen(  L"," ),  L"%2C"  ); rpos += wcslen(  L"%2C"  ); };

				if ( strSources.length() ) strSources += L", ";

				strSources += strURL;

				strSources += ' ';

				strSources += TimeToString( &pSource->m_tLastSeen );

			}

			if ( nMaximum == 1 ) break;

			else if ( nMaximum > 1 ) nMaximum --;

		}

	}

	return strSources;

}

// Returns a string containing the most recent failed sources

std::wstring	CDownloadWithSources::GetTopFailedSources(int32_t nMaximum, PROTOCOLID nProtocol)

{

	// Currently we return only the string for G1, in X-NAlt format

	if ( nProtocol != PROTOCOL_G1 )

		return std::wstring();

	std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );

	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )

		return std::wstring();

	std::wstring strSources, str;

	CFailedSource* pResult = nullptr;

	for ( CFailedSource* pFailed : m_pFailedSources )

	{

		pResult = pFailed;

		// Only return sources which we detected as failed

		if ( pResult && pResult->m_bLocal )

		{

			if ( StrIStr( pResult->m_sURL.c_str(), L"http://" ) != nullptr )

			{

				int32_t nPos = pResult->m_sURL.find(  ':', 8  );

				if ( nPos < 0 ) continue;

				str = pResult->m_sURL.substr( std::min( size_t(  7 ), pResult->m_sURL.size() ),  nPos - 7  );

				int32_t nPosSlash = pResult->m_sURL.find(  '/', nPos  );

				if ( nPosSlash < 0 ) continue;

				if ( strSources.length() )

					strSources += ',';

				strSources += str;

				str = pResult->m_sURL.substr( std::min( size_t(  nPos + 1 ), pResult->m_sURL.size() ),  nPosSlash - nPos - 1  );

				strSources += ':';

				strSources += str;

				if ( nMaximum == 1 ) break;

				else if ( nMaximum > 1 ) nMaximum--;

			}

		}

	}

	return strSources;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources query hit handler

bool CDownloadWithSources::OnQueryHits(const CQueryHit* pHits)

{

	for ( const CQueryHit* pHit = pHits; pHit ; pHit = pHit->m_pNext )

	{

		AddSourceHit( pHit );

	}

	return true;

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources remove overlapping sources

void CDownloadWithSources::RemoveOverlappingSources(uint64_t nOffset, uint64_t nLength)

{

	std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );

	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )

		return;

	for ( auto itSource = m_pSources.begin(); itSource != m_pSources.end(); )

	{

		CDownloadSource* pSource = *itSource++;

		if ( pSource->TouchedRange( nOffset, nLength ) )

		{

			if ( GetTaskType() == dtaskMergeFile )

			{

				// Merging process can produce corrupted blocks

				// Just retry connection after 30 seconds

				pSource->m_nFailures = 0;

				pSource->Close( 30 );

			}

			else

			{

				pSource->Remove( true, false );

			}

		}

	}

}

// The function takes an URL and finds a failed source in the list;

// If bReliable is true, it checks only localy checked failed sources

// and those which have more than 30 votes from other users and negative

// votes compose 2/3 of the total number of votes.

CFailedSource* CDownloadWithSources::LookupFailedSource(const wchar_t* pszUrl, bool bReliable)

{

	std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );

	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )

		return nullptr;

	CFailedSource* pResult = nullptr;

	for ( CFailedSource* pFailed : m_pFailedSources )

	{

		pResult = pFailed;

		if ( pResult && wcscmp( pResult->m_sURL.c_str(), pszUrl ) == 0 )

		{

#ifndef NDEBUG

			wprintf( L"Votes for file %s: negative - %i, positive - %i; offline status: %i\n", pszUrl, pResult->m_nNegativeVotes, pResult->m_nPositiveVotes, pResult->m_bOffline );

#endif

			if ( pResult->m_bLocal )

				break;

			if ( bReliable ) // Not used at the moment anywhere, we check that explicitly

			{

				intptr_t nTotalVotes = pResult->m_nNegativeVotes + pResult->m_nPositiveVotes;

				if ( nTotalVotes > 30 && pResult->m_nNegativeVotes / nTotalVotes > 2 / 3 )

					break;

			}

			break; // temp solution to have the same source not added more than once

				   // we should check IPs which add these sources though, since voting takes place

		}

		else

			pResult = nullptr;

	}

	return pResult;

}

void CDownloadWithSources::AddFailedSource(const CDownloadSource* pSource, bool bLocal, bool bOffline)

{

	std::wstring strURL;

	if ( pSource->m_nProtocol == PROTOCOL_BT && pSource->m_oGUID )

	{

		strURL = std::format( L"btc://{}/{}/", 

            pSource->m_oGUID.toString().c_str(), 

			m_oBTH.toString().c_str()  );

	}

	else

		strURL = pSource->m_sURL;

	AddFailedSource( strURL.c_str(), bLocal, bOffline );

}

void CDownloadWithSources::AddFailedSource(const wchar_t* pszUrl, bool bLocal, bool bOffline)

{
	if ( LookupFailedSource( pszUrl ) == nullptr )

	{

		if ( CFailedSource* pBadSource = new CFailedSource( pszUrl, bLocal, bOffline ) )

		{

			m_pFailedSources.push_back( pBadSource );

		}

	}

}

void CDownloadWithSources::VoteSource(const wchar_t* pszUrl, bool bPositively)

{

	if ( CFailedSource* pBadSource = LookupFailedSource( pszUrl ) )

	{

		if ( bPositively )

			pBadSource->m_nPositiveVotes++;

		else

			pBadSource->m_nNegativeVotes++;

	}

}

void CDownloadWithSources::InternalAdd(CDownloadSource* pSource)

{
	assert( std::find( m_pSources.begin(), m_pSources.end(), pSource ) == m_pSources.end() );

	m_pSources.push_back( pSource );

	switch ( pSource->m_nProtocol )

	{

	case PROTOCOL_G1:

		m_nG1SourceCount++;

		break;

	case PROTOCOL_G2:

		m_nG2SourceCount++;

		break;

	case PROTOCOL_ED2K:

		m_nEdSourceCount++;

		break;

	case PROTOCOL_HTTP:

	case PROTOCOL_SSL:

		m_nHTTPSourceCount++;

		break;

	case PROTOCOL_BT:

		m_nBTSourceCount++;

		break;

	case PROTOCOL_FTP:

	case PROTOCOL_FTPS:

		m_nFTPSourceCount++;

		break;

	case PROTOCOL_DC:

		m_nDCSourceCount++;

		break;

	default:

		assert( false );

	}

}

void CDownloadWithSources::InternalRemove(CDownloadSource* pSource)

{
	auto itSource = std::find( m_pSources.begin(), m_pSources.end(), pSource );

	assert( itSource != m_pSources.end() );

	m_pSources.erase( itSource );

	switch ( pSource->m_nProtocol )

	{

	case PROTOCOL_G1:

		m_nG1SourceCount--;

		break;

	case PROTOCOL_G2:

		m_nG2SourceCount--;

		break;

	case PROTOCOL_ED2K:

		m_nEdSourceCount--;

		break;

	case PROTOCOL_HTTP:

	case PROTOCOL_SSL:

		m_nHTTPSourceCount--;

		break;

	case PROTOCOL_BT:

		m_nBTSourceCount--;

		break;

	case PROTOCOL_FTP:

	case PROTOCOL_FTPS:

		m_nFTPSourceCount--;

		break;

	case PROTOCOL_DC:

		m_nDCSourceCount--;

		break;

	default:

		;

	}

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources remove a source

void CDownloadWithSources::RemoveSource(CDownloadSource* pSource, bool bBan)

{
	InternalRemove( pSource );

	if ( bBan && pSource->m_sURL.length() )

	{

		AddFailedSource( pSource );

	}

	SetModified();

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources sort a source

void CDownloadWithSources::SortSource(CDownloadSource* pSource, bool bTop)

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( m_pSources.size() == 1 )

		// No sorting

		return;

	auto itSource = std::find( m_pSources.begin(), m_pSources.end(), pSource );

	assert( itSource != m_pSources.end() );

	m_pSources.erase( itSource );

	if ( bTop )

		m_pSources.push_front( pSource );

	else

		m_pSources.push_back( pSource );

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources sort a source by state (Downloading, etc...)

void CDownloadWithSources::SortSource(CDownloadSource* pSource)

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( m_pSources.size() == 1 )

		// No sorting

		return;

	auto itSource = std::find( m_pSources.begin(), m_pSources.end(), pSource );

	assert( itSource != m_pSources.end() );

	m_pSources.erase( itSource );

	// Run through the sources to the correct position

	auto itCompare = m_pSources.begin();

	while ( itCompare != m_pSources.end() )

	{

		CDownloadSource* pCompare = *itCompare;

		if ( pCompare->m_nSortOrder > pSource->m_nSortOrder )

			break;

		++itCompare;

	}

	// Insert source in front of current compare source

	m_pSources.insert( itCompare, pSource );

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources source colour selector

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources serialize

void CDownloadWithSources::MergeMetadata(const CXMLElement* pXML)

{

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( m_pXML )

	{

		const CXMLAttribute* pAttr1 = m_pXML->GetAttribute( CXMLAttribute::schemaName );

		const CXMLAttribute* pAttr2 = pXML->GetAttribute( CXMLAttribute::schemaName );

		if ( pAttr1 && pAttr2 && RazaStrICmp( pAttr1->GetValue().c_str(), pAttr2->GetValue().c_str() ) == 0 )

		{

			CXMLElement* pElement1 = m_pXML->GetFirstElement();

			const CXMLElement* pElement2 = pXML->GetFirstElement();

			if ( pElement1 && pElement2 )

			{

				pElement1->Merge( pElement2 );

			}

		}

	}

	else

	{

		m_pXML = pXML->Clone();

	}

}

//////////////////////////////////////////////////////////////////////

// CDownloadWithSources XML persistence

//////////////////////////////////////////////////////////////////////

// CXMLElement <-> tinyxml2 conversion for metadata trees

static CXMLElement* ImportXmlElement(const tinyxml2::XMLElement* pSrc)

{

	if ( pSrc == nullptr )

		return nullptr;

	CXMLElement* pElem = new CXMLElement( nullptr, Conv::Wide( pSrc->Name() ).c_str() );

	for ( const tinyxml2::XMLAttribute* pAttr = pSrc->FirstAttribute() ; pAttr ; pAttr = pAttr->Next() )

		pElem->AddAttribute( Conv::Wide( pAttr->Name() ).c_str(), Conv::Wide( pAttr->Value() ).c_str() );

	for ( const tinyxml2::XMLNode* pChild = pSrc->FirstChild() ; pChild ; pChild = pChild->NextSibling() )

	{

		if ( const tinyxml2::XMLText* pText = pChild->ToText() )

		{

			std::wstring strValue = pElem->GetValue();

			strValue += Conv::Wide( pText->Value() );

			pElem->SetValue( strValue );

		}

		else if ( const tinyxml2::XMLElement* pSub = pChild->ToElement() )

		{

			CXMLElement* pChildElem = ImportXmlElement( pSub );

			if ( pChildElem )

				pElem->AddElement( pChildElem );

		}

	}

	return pElem;

}

static void ExportXmlElement(const CXMLElement* pSrc, tinyxml2::XMLDocument& oDoc, tinyxml2::XMLElement* pParent)

{

	if ( pSrc == nullptr || pParent == nullptr )

		return;

	tinyxml2::XMLElement* pElem = oDoc.NewElement( Conv::Utf8( pSrc->GetName() ).c_str() );

	if ( pElem == nullptr )

		return;

	pParent->InsertEndChild( pElem );

	for ( auto pos = pSrc->GetAttributes().begin() ; pos != pSrc->GetAttributes().end() ; )

	{

		const CXMLAttribute* pAttr = (pos++)->second;

		pElem->SetAttribute( Conv::Utf8( pAttr->GetName() ).c_str(), Conv::Utf8( pAttr->GetValue() ).c_str() );

	}

	std::wstring strValue = pSrc->GetValue();

	if ( ! strValue.empty() )

		pElem->SetText( Conv::Utf8( strValue ).c_str() );

	for ( auto pos = pSrc->GetElements().begin() ; pos != pSrc->GetElements().end() ; )

		ExportXmlElement( *pos++, oDoc, pElem );

}

//////////////////////////////////////////////////////////////////////

void CDownloadWithSources::ToXML(tinyxml2::XMLElement* pNode)

{

	CDownloadBase::ToXML( pNode );

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	// Don't save more than 500 sources

	uintptr_t nSources = std::min( (uintptr_t)GetCount(), (uintptr_t)Settings.Downloads.SourcesWanted );

	if ( nSources )

	{

		tinyxml2::XMLElement* pSources = (pNode)->InsertNewChildElement( "sources" );

		for ( CDownloadSource* pSource : m_pSources )

		{

			if ( ! nSources ) break;

			pSource->ToXML( (pSources)->InsertNewChildElement( "source" ) );

			--nSources;

		}

	}

	if ( m_pXML != nullptr )

	{

		tinyxml2::XMLElement* pMetadata = (pNode)->InsertNewChildElement( "metadata" );

		ExportXmlElement( m_pXML, *pNode->GetDocument(), pMetadata );

	}

}

bool CDownloadWithSources::FromXML(const tinyxml2::XMLElement* pNode)

{

	if ( ! CDownloadBase::FromXML( pNode ) )

		return false;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	if ( const tinyxml2::XMLElement* pSources = (pNode)->FirstChildElement( "sources" ) )

	{

		for ( const tinyxml2::XMLElement* pSourceElem = pSources->FirstChildElement( "source" ) ;

			pSourceElem != nullptr ; pSourceElem = pSourceElem->NextSiblingElement( "source" ) )

		{

			CDownloadSource* pSource = new CDownloadSource( static_cast< CDownload* >( this ) );

			if ( ! pSource->FromXML( pSourceElem ) )

			{

				delete pSource;

				return false;

			}

			// Extract ed2k client ID from url (m_pAddress) because it wasn't saved

			if ( ( ! pSource->m_nPort ) && ( RazaStrNICmp( pSource->m_sURL.c_str(), L"ed2kftp://", 10 ) == 0 ) )

			{

				std::wstring strURL = pSource->m_sURL.substr( std::min( size_t(  10  ), pSource->m_sURL.size() ) );

				if ( strURL.length() )

					std::swscanf( strURL.c_str(), L"%lu", &pSource->m_pAddress.s_addr );

			}

			InternalAdd( pSource );

			pSource = nullptr;	// Ownership transferred to the download

		}

	}

	if ( const tinyxml2::XMLElement* pMetadata = (pNode)->FirstChildElement( "metadata" ) )

	{

		if ( const tinyxml2::XMLElement* pRoot = pMetadata->FirstChildElement() )

		{

			m_pXML = ImportXmlElement( pRoot );

			if ( m_pXML == nullptr )

				RazaThrowMemoryException();

		}

	}

	return true;

}

