#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Downloads.h"
#include "Download.h"
#include "Transfers.h"
#include "Transfer.h"
#include "DownloadGroups.h"
#include "DownloadTransfer.h"
#include "DownloadTransferED2K.h"
#include "DownloadTransferBT.h"
#include "UploadQueues.h"

#include "Buffer.h"
#include "EDClient.h"
#include "QueryHit.h"
#include "MatchObjects.h"
#include "ShareazaURL.h"

CDownloads Downloads;

//////////////////////////////////////////////////////////////////////
// CDownloads construction

CDownloads::CDownloads()
	: m_tBandwidthAtMax		( 0 )
	, m_tBandwidthAtMaxED2K	( 0 )
	, m_nTransfers			( 0 )
	, m_nBandwidth			( 0 )
	, m_bClosing			( false )
	, m_nRunCookie			( 0 )
	, m_tBandwidthLastCalc	( 0 )
	, m_bAllowMoreDownloads	( true )
	, m_bAllowMoreTransfers	( true )
	, m_nComplete			( 0 )
	, m_nTotal				( 0 )
	, m_nTryingCount		( 0 )
{
}

CDownloads::~CDownloads()
{
}

const std::list< CDownload* >& CDownloads::GetList() const
{
	return m_pList;
}

bool CDownloads::Check(CDownload* pDownload) const
{
	return std::find( m_pList.begin(), m_pList.end(), pDownload ) != m_pList.end();
}

//////////////////////////////////////////////////////////////////////
// CDownloads add an empty download (privileged)

CDownload* CDownloads::Add(bool bAddToHead)
{
	CDownload* pDownload = new CDownload();
	if ( ! pDownload )
		// Out of memory
		return nullptr;

	if ( bAddToHead )
		m_pList.push_front( pDownload );
	else
		m_pList.push_back( pDownload );

	return pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads add download from a hit or from a file

CDownload* CDownloads::Add(CQueryHit* pHit, bool bAddToHead)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	CDownload* pDownload = nullptr;
	bool bNew = true;

	if ( pDownload == nullptr && pHit->m_oSHA1 )
		pDownload = FindBySHA1( pHit->m_oSHA1 );
	if ( pDownload == nullptr && pHit->m_oTiger )
		pDownload = FindByTiger( pHit->m_oTiger );
	if ( pDownload == nullptr && pHit->m_oED2K )
		pDownload = FindByED2K( pHit->m_oED2K );
	if ( pDownload == nullptr && pHit->m_oBTH )
		pDownload = FindByBTH( pHit->m_oBTH );
	if ( pDownload == nullptr && pHit->m_oMD5 )
		pDownload = FindByMD5( pHit->m_oMD5 );

	if ( pDownload != nullptr && ! pDownload->IsSeeding() )
	{

		bNew = false;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return nullptr;
	}

	pDownload->AddSourceHit( pHit, bNew );

	if ( bNew )
	{

		if ( pDownload->m_oSHA1 ) pDownload->m_bSHA1Trusted = true;
		if ( pDownload->m_oTiger ) pDownload->m_bTigerTrusted = true;
		if ( pDownload->m_oED2K ) pDownload->m_bED2KTrusted = true;
		if ( pDownload->m_oBTH ) pDownload->m_bBTHTrusted = true;
		if ( pDownload->m_oMD5 ) pDownload->m_bMD5Trusted = true;
	}

	pHit->m_bDownload = true;

	DownloadGroups.Link( pDownload );
	Transfers.StartThread();

	if ( bAddToHead )
		pDownload->Resume();

	return pDownload;
}

CDownload* CDownloads::Add(CMatchFile* pFile, bool bAddToHead)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	CDownload* pDownload = nullptr;
	bool bNew = true;

	if ( pDownload == nullptr && pFile->m_oSHA1 )
		pDownload = FindBySHA1( pFile->m_oSHA1 );
	if ( pDownload == nullptr && pFile->m_oTiger )
		pDownload = FindByTiger( pFile->m_oTiger );
	if ( pDownload == nullptr && pFile->m_oED2K )
		pDownload = FindByED2K( pFile->m_oED2K );
	if ( pDownload == nullptr && pFile->m_oBTH )
		pDownload = FindByBTH( pFile->m_oBTH );
	if ( pDownload == nullptr && pFile->m_oMD5 )
		pDownload = FindByMD5( pFile->m_oMD5 );

	if ( pDownload )
	{

		bNew = false;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return nullptr;
	}

	pDownload->AddSourceHit( pFile, bNew );

	if ( bNew )
	{

		if ( pDownload->m_oSHA1 ) pDownload->m_bSHA1Trusted = true;
		if ( pDownload->m_oTiger ) pDownload->m_bTigerTrusted = true;
		if ( pDownload->m_oED2K ) pDownload->m_bED2KTrusted = true;
		if ( pDownload->m_oBTH ) pDownload->m_bBTHTrusted = true;
		if ( pDownload->m_oMD5 ) pDownload->m_bMD5Trusted = true;
	}

	pFile->m_bDownload = true;

	DownloadGroups.Link( pDownload );
	Transfers.StartThread();

	if ( bAddToHead )
		pDownload->Resume();

	return pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads add download from a URL

CDownload* CDownloads::Add(const CShareazaURL& oURL, bool bAddToHead, const wchar_t* pszTargetFolder)
{
	if ( oURL.m_nAction != CShareazaURL::uriDownload &&
		 oURL.m_nAction != CShareazaURL::uriSource ) return nullptr;

	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	CDownload* pDownload = nullptr;
	bool bNew = true;

	if ( pDownload == nullptr && oURL.m_oSHA1 )
		pDownload = FindBySHA1( oURL.m_oSHA1 );
	if ( pDownload == nullptr && oURL.m_oTiger )
		pDownload = FindByTiger( oURL.m_oTiger );
	if ( pDownload == nullptr && oURL.m_oED2K )
		pDownload = FindByED2K( oURL.m_oED2K );
	if ( pDownload == nullptr && oURL.m_oBTH )
		pDownload = FindByBTH( oURL.m_oBTH );
	if ( pDownload == nullptr && oURL.m_oMD5 )
		pDownload = FindByMD5( oURL.m_oMD5 );

	if ( pDownload )
	{

		bNew = false;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return nullptr;
	}

	if ( pszTargetFolder != nullptr && *pszTargetFolder )
		pDownload->m_sTargetFolder = pszTargetFolder;

	pDownload->AddSourceHit( oURL, bNew );

	if ( bNew )
	{

		if ( pDownload->m_oSHA1 ) pDownload->m_bSHA1Trusted = true;
		if ( pDownload->m_oTiger ) pDownload->m_bTigerTrusted = true;
		if ( pDownload->m_oED2K ) pDownload->m_bED2KTrusted = true;
		if ( pDownload->m_oBTH ) pDownload->m_bBTHTrusted = true;
		if ( pDownload->m_oMD5 ) pDownload->m_bMD5Trusted = true;
	}

	DownloadGroups.Link( pDownload );
	Transfers.StartThread();

	if ( bAddToHead )
		pDownload->Resume();

	return pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads commands

void CDownloads::Clear(bool bShutdown)
{
	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	m_bClosing = true;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		Remove( *it++ );
	}

	m_pList.clear();
	m_bClosing = bShutdown;
}

void CDownloads::CloseTransfers()
{
	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	m_bClosing = true;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		(*it++)->CloseTransfers();
	}

	m_bClosing = false;
	m_nComplete	= 0;
	m_nTotal	= 0;
	m_nTransfers = 0;
	m_nBandwidth = 0;
}

//////////////////////////////////////////////////////////////////////
// CDownloads list access

intptr_t CDownloads::GetCount(bool bActiveOnly) const
{
	if ( ! bActiveOnly )
		return m_pList.size();

	intptr_t nCount = 0;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CDownload* pDownload = *it++;

		if ( ! pDownload->IsMoving() && ! pDownload->IsPaused() && pDownload->GetEffectiveSourceCount() > 0 )
				nCount++;
	}

	return nCount;
}

uint32_t CDownloads::GetTryingCount(bool bTorrentsOnly, uint32_t nLimit) const
{
	if ( !bTorrentsOnly )
	{
		if ( Settings.Downloads.CountOnlyWithSources )
			return m_nTryingCount - m_nTryingNoSourcesCount;
		else
			return m_nTryingCount;
	}

	uint32_t nCount = 0;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CDownload* pDownload = *it++;

		if ( pDownload->IsTrying() && ! pDownload->IsPaused() && ! pDownload->IsCompleted() && ( ! bTorrentsOnly || pDownload->IsTorrent() ) )
			++nCount;
		
		if ( nLimit > 0 && nCount >= nLimit )
			break; 
	}

	return nCount;
}

uint32_t CDownloads::GetConnectingTransferCount(uint32_t nLimit) const
{
	uint32_t nCount = 0;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		const CDownload* pDownload = *it++;

		nCount += pDownload->GetTransferCount( dtsConnecting, nullptr, nLimit > 0 ? nLimit - nCount: 0 );

		if ( nLimit > 0 && nLimit <= nCount )
			break;
	}

	return nCount;
}

void CDownloads::Remove(CDownload* pDownload)
{
	if ( auto it = std::find( m_pList.begin(), m_pList.end(), pDownload ); it != m_pList.end() )
		m_pList.erase( it );

	delete pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads find by pointer or hash

bool CDownloads::Check(CDownloadSource* pSource) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		if ( (*it++)->CheckSource( pSource ) )
			return true;
	}

	return false;
}

CDownload* CDownloads::FindBySDName(const std::wstring& sSDName) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( RazaStrICmp( sSDName.c_str(), RazaPathFindFileName( pDownload->m_sPath.c_str() ) ) == 0 )
			return pDownload;
	}
	return nullptr;
}

CDownload* CDownloads::FindByPath(const std::wstring& sPath) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( pDownload->FindByPath( sPath ) )
			return pDownload;
	}
	return nullptr;
}

CDownload* CDownloads::FindByURN(const wchar_t* pszURN, bool bSharedOnly) const
{
	CDownload* pDownload;
	Hashes::TigerHash oTiger;
	Hashes::Sha1Hash oSHA1;
	Hashes::Ed2kHash oED2K;
	Hashes::BtHash oBTH;
	Hashes::Md5Hash oMD5;

	if ( oSHA1.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindBySHA1( oSHA1, bSharedOnly ) ) != nullptr ) return pDownload;
	}

	if ( oTiger.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByTiger( oTiger, bSharedOnly ) ) != nullptr ) return pDownload;
	}

	if ( oED2K.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByED2K( oED2K, bSharedOnly ) ) != nullptr ) return pDownload;
	}

	if ( oBTH.fromUrn( pszURN ) || oBTH.fromUrn< Hashes::base16Encoding >( pszURN ) )
	{
		if ( ( pDownload = FindByBTH( oBTH, bSharedOnly ) ) != nullptr ) return pDownload;
	}

	if ( oMD5.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByMD5( oMD5, bSharedOnly ) ) != nullptr ) return pDownload;
	}

	return nullptr;
}

CDownload* CDownloads::FindBySHA1(const Hashes::Sha1Hash& oSHA1, bool bSharedOnly) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( validAndEqual( pDownload->m_oSHA1, oSHA1 ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() ) )
				return pDownload;
		}
	}

	return nullptr;
}

CDownload* CDownloads::FindByTiger(const Hashes::TigerHash& oTiger, bool bSharedOnly) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( validAndEqual( pDownload->m_oTiger, oTiger ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() ) )
				return pDownload;
		}
	}

	return nullptr;
}

CDownload* CDownloads::FindByED2K(const Hashes::Ed2kHash& oED2K, bool bSharedOnly) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( validAndEqual( pDownload->m_oED2K, oED2K ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() )
				&& ( pDownload->m_nSize > ED2K_PART_SIZE || pDownload->IsCompleted() ) )
				return pDownload;
		}
	}

	return nullptr;
}

CDownload* CDownloads::FindByBTH(const Hashes::BtHash& oBTH, bool bSharedOnly) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( validAndEqual( pDownload->m_oBTH, oBTH ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() ) )
				return pDownload;
		}
	}

	return nullptr;
}

CDownload* CDownloads::FindByMD5(const Hashes::Md5Hash& oMD5, bool bSharedOnly) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( validAndEqual( pDownload->m_oMD5, oMD5) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() ) )
				return pDownload;
		}
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CDownloads serialization ID

CDownload* CDownloads::FindBySID(uint32_t nSerID) const
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( pDownload->m_nSerID == nSerID ) return pDownload;
	}

	return nullptr;
}

uint32_t CDownloads::GetFreeSID()
{
	for ( ;; )
	{
		uint32_t nSerID = GetRandomNum( 0u, std::numeric_limits<uint32_t>::max() );
		for ( auto it = m_pList.begin(); it != m_pList.end(); )
		{
			CDownload* pDownload = *it++;
			if ( pDownload->m_nSerID == nSerID ) { nSerID = 0; break; }
		}

		if ( nSerID ) return nSerID;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloads ordering

bool CDownloads::Move(CDownload* pDownload, int32_t nDelta)
{
	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	auto itMe = std::find( m_pList.begin(), m_pList.end(), pDownload );
	if ( itMe == m_pList.end() ) return false;

	auto itOther = itMe;

	if ( nDelta == -1 )
	{
		if ( itMe == m_pList.begin() ) return false;
		--itOther;
	}
	else if ( nDelta == 1 )
	{
		++itOther;
		if ( itOther == m_pList.end() ) return false;
	}
	else if ( nDelta < -1 )
		itOther = m_pList.begin();
	else if ( nDelta > 1 )
		itOther = std::prev( m_pList.end() );

	if ( nDelta <= 0 )
		m_pList.insert( itOther, pDownload );
	else
		m_pList.insert( std::next( itOther ), pDownload );
	m_pList.erase( itMe );

	DownloadGroups.IncBaseCookie();

	return true;
}

bool CDownloads::Reorder(CDownload* pDownload, CDownload* pBefore)
{
	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	auto it1 = std::find( m_pList.begin(), m_pList.end(), pDownload );
	if ( it1 == m_pList.end() ) return false;

	if ( pBefore != nullptr )
	{
		auto it2 = std::find( m_pList.begin(), m_pList.end(), pBefore );
		if ( it2 == m_pList.end() || it1 == it2 ) return false;
		m_pList.erase( it1 );
		m_pList.insert( it2, pDownload );
	}
	else
	{
		m_pList.erase( it1 );
		m_pList.push_back( pDownload );
	}

	DownloadGroups.IncBaseCookie();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloads find amount downloaded from a user

uint64_t CDownloads::GetAmountDownloadedFrom(in_addr* pAddress)
{
	uint64_t nTotal = 0;

	if ( pAddress == nullptr ) return 0;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;

		nTotal += pDownload->GetAmountDownloadedFrom(pAddress);
	}

	return nTotal;
}

//////////////////////////////////////////////////////////////////////
// CDownloads bandwidth

uint32_t CDownloads::GetBandwidth() const
{
	uint32_t nTotal = 0;

	std::lock_guard< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		nTotal += (*it++)->GetMeasuredSpeed();
	}

	return nTotal;
}

//////////////////////////////////////////////////////////////////////
// CDownloads limiting tests

void CDownloads::UpdateAllows()
{
	m_bAllowMoreDownloads = false;
	m_bAllowMoreTransfers = false;
}

bool CDownloads::AllowMoreDownloads() const
{
	return m_bAllowMoreDownloads;
}

bool CDownloads::AllowMoreTransfers() const
{
	return m_bAllowMoreTransfers;
}

bool CDownloads::AllowMoreTransfers(in_addr* pAddress, bool bFirstAttempt) const
{
	uint32_t nCount = 0, nLimit = 0;

	std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(100) ) )
		return false;

	if ( pAddress == nullptr || bFirstAttempt )
	{
		if ( Settings.Downloads.MaxTransfers == 0 )
			return false;

		nLimit = Settings.Downloads.MaxTransfers;
	}
	else
	{
		auto it = m_pHostLimits.find( pAddress->s_addr );
		if ( it != m_pHostLimits.end() ) nLimit = it->second;
	}

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		nCount += (*it++)->GetTransferCount( dtsCountAll, pAddress, nLimit > 0 ? nLimit - nCount : 1 );

		if ( nLimit > 0 && nCount >= nLimit )
			return false;
		else if ( nLimit == 0 && nCount > nLimit )
			return false;
	}

	return true;
}

void CDownloads::SetPerHostLimit(in_addr* pAddress, uint32_t nLimit)
{
	m_pHostLimits[ pAddress->s_addr ] = nLimit;
}

//////////////////////////////////////////////////////////////////////
// CDownloads disk space helper

bool CDownloads::IsSpaceAvailable(uint64_t nVolume, int32_t nPath)
{
	uint64_t nMargin = 10485760;

	uint64_t nFree = 0;

	if ( ( !nPath || nPath == dlPathIncomplete )
		&& RazaGetDiskFreeSpace( Settings.Downloads.IncompletePath.c_str(), nFree ) )
	{
		if ( nFree < nVolume + nMargin )
			return false;
	}

	if ( ( !nPath || nPath == dlPathComplete )
		&& RazaGetDiskFreeSpace( Settings.Downloads.CompletePath.c_str(), nFree ) )
	{
		if ( nFree < nVolume + nMargin )
			return false;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloads run callback (threaded)

void CDownloads::OnRun()
{
	std::unique_lock< decltype(Transfers.m_pSection) > oLock( Transfers.m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return;

	uint64_t tNow = uv_hrtime();

	m_nTryingNoSourcesCount = 0;

	// Re-calculating bandwidth may be a little CPU heavy if there are a lot of transfers- limit
	// it to 4 times per second
	if ( ( ( tNow - m_tBandwidthLastCalc ) < 250ull * 1000000ull ) && ( tNow > m_tBandwidthLastCalc ) )
	{
		// Just run the downloads, don't bother re-calculating bandwidth
		++m_nRunCookie;

		uint64_t nComplete = 0, nTotal = 0;
		for ( auto it = m_pList.begin(); it != m_pList.end(); )
		{
			CDownload* pDownload = *it++;

			if (  pDownload->m_nSize > 0 &&
				  pDownload->m_nSize < SIZE_UNKNOWN &&
				! pDownload->IsMoving() &&
				! pDownload->IsPaused() &&
				! pDownload->IsSeeding() )
			{
				nComplete += pDownload->GetVolumeComplete();
				nTotal += pDownload->m_nSize;
			}

			pDownload->m_nRunCookie = m_nRunCookie;
			pDownload->OnRun();
		}
		m_nComplete = nComplete;
		m_nTotal = nTotal;
	}
	else
	{
		// Run downloads, update bandwidth settings and allows
		m_tBandwidthLastCalc = tNow;

		uint32_t nActiveDownloads		= 0;	// Number of downloads that are doing something
		uint32_t nActiveTransfers		= 0;	// Number of transfers that are in the downloading state
		uint32_t nTotalTransfers		= 0;	// Total transfers
		uint32_t nTotalBandwidth		= 0;	// Total bandwidth in use
		uint32_t nRunningTransfersED2K	= 0;	// Number of ed2k transfers that are downloading and transfering data
		uint32_t nTotalBandwidthED2K	= 0;	// Total ed2k bandwidth in use.

		const uint64_t nInSpeedBytes = (uint64_t)Settings.Connection.InSpeed * Kilobits / Bytes;
		uint32_t nBandwidthAvailable	= std::min( ( Settings.Bandwidth.Downloads ?
			Settings.Bandwidth.Downloads : 0xffffffffu ),
			(uint32_t)std::min( nInSpeedBytes, (uint64_t)0xffffffffu ) );
		uint32_t nBandwidthAvailableED2K = 0;
		bool bDonkeyRatioActive		= false;

		{	// Lock transfers section
			std::list< CDownloadTransfer* > pTransfersToLimit;
			++m_nRunCookie;

			// Run all the downloads, select the transfers that need bandwidth limiting
			for ( auto it = m_pList.begin(); it != m_pList.end(); )
			{
				CDownload* pDownload = *it++;
				pDownload->m_nRunCookie = m_nRunCookie;
				pDownload->OnRun();

				if ( pDownload->IsCompleted() )
					continue;

				int32_t nTemp = 0;

				for ( CDownloadTransfer* pTransfer = pDownload->GetFirstTransfer() ; pTransfer ; pTransfer = pTransfer->m_pDlNext )
				{
					if ( pTransfer->m_nProtocol == PROTOCOL_ED2K )
					{
						CDownloadTransferED2K* pED2K = (CDownloadTransferED2K*)pTransfer;
						if ( !pED2K->m_pClient || !pED2K->m_pClient->m_bConnected )
							continue;

						if ( pTransfer->m_nState == dtsQueued )
							continue;
					}
					else if ( pTransfer->m_nProtocol == PROTOCOL_BT )
					{
						CDownloadTransferBT* pBT = (CDownloadTransferBT*)pTransfer;
						if ( pBT->m_nState == dtsTorrent && pBT->m_bChoked )
							continue;
					}

					++nTemp;

					if ( pTransfer->m_nState == dtsDownloading )
					{
						uint32_t nSpeed = pTransfer->GetMeasuredSpeed();
						nTotalBandwidth += nSpeed;
					++nActiveTransfers;
					pTransfersToLimit.push_back( pTransfer );
						if ( pTransfer->m_nProtocol == PROTOCOL_ED2K )
						{
							nTotalBandwidthED2K += nSpeed;
							++nRunningTransfersED2K;
						}
						// Limit will be set below, once all data is collected
					}
				}

				if ( nTemp )
				{
					++nActiveDownloads;
					nTotalTransfers += nTemp;
				}
			}

			// Set the ed2k ratio, bandwidth available
			if ( UploadQueues.IsDonkeyRatioActive() )
			{
				nBandwidthAvailableED2K = std::max( UploadQueues.GetMinimumDonkeyBandwidth(), UploadQueues.GetCurrentDonkeyBandwidth() );
				if ( nBandwidthAvailableED2K < 10240 )
				{
					bDonkeyRatioActive = true;
					// ED2K 3:1 ratio if you aren't uploading at 10KB/s
					nBandwidthAvailableED2K *= 3;
				}
				else
					nBandwidthAvailableED2K = 0;
			}

			// Limit the transfers. Faster transfers get a bigger share of the bandwidth
			for ( auto it = pTransfersToLimit.begin(); it != pTransfersToLimit.end(); )
			{
				CDownloadTransfer* pTransfer = *it++;

				uint32_t nCurrentSpeed = pTransfer->GetMeasuredSpeed();
				uint32_t nLimit;

				if ( nTotalBandwidth == 0 )
				{
					nLimit = nBandwidthAvailable / (uint32_t)pTransfersToLimit.size();
				}
				else
				{
					double nPercentageUsed = (double)nCurrentSpeed / (double)nTotalBandwidth;
					nPercentageUsed = std::min(nPercentageUsed, 0.90);
					nLimit = (uint32_t)(nBandwidthAvailable * nPercentageUsed);
				}

				// eDonkey ratio
				if ( bDonkeyRatioActive && ( pTransfer->m_nProtocol == PROTOCOL_ED2K ) )
				{
					uint32_t nLimitED2K;
					if ( nRunningTransfersED2K == 0 )
					{
						nLimitED2K = nBandwidthAvailableED2K;
					}
					else if ( nTotalBandwidthED2K == 0 )
					{
						nLimitED2K = nBandwidthAvailableED2K / nRunningTransfersED2K;
					}
					else
					{
						double nPercentageUsed = (double)nCurrentSpeed / (double)nTotalBandwidthED2K;
						nPercentageUsed = std::min(nPercentageUsed, 0.90);
						nLimitED2K = (uint32_t)(nBandwidthAvailableED2K * nPercentageUsed );
					}

					if ( nLimit ) nLimit = std::min( nLimit, nLimitED2K );
					else nLimit = nLimitED2K;
				}

				// Minimum allocation- 64 bytes / second to prevent time-outs.
				nLimit = std::max( nLimit, uint32_t( 64 ) );

				pTransfer->m_nBandwidth = nLimit;
			}

		} 	// End of transfers section lock

		// Update limit assigned to new transfers

		// Save bandwidth stats, Update allows
		m_nTransfers = nActiveTransfers;
		m_nBandwidth = nTotalBandwidth;

		m_bAllowMoreDownloads = nActiveDownloads < Settings.Downloads.MaxFiles;
		m_bAllowMoreTransfers = nTotalTransfers < Settings.Downloads.MaxTransfers;

		// Set "bandwidth use is near maximum" timers
		// beware that the MAX setting uses a limit of 0 internally,
		// so we need to catch that case first
		if ( nBandwidthAvailable != 0 && ( nTotalBandwidth * 1.1 ) >= nBandwidthAvailable )
			m_tBandwidthAtMax = tNow;
		if ( nBandwidthAvailableED2K != 0 && ( nTotalBandwidthED2K * 1.1 ) >= nBandwidthAvailableED2K )
			m_tBandwidthAtMaxED2K = tNow;

		DownloadGroups.Save( false );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloads query hit handler

bool CDownloads::OnQueryHits(const CQueryHit* pHits)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( ! pDownload->IsCompleted() && ! pDownload->IsMoving() )
			pDownload->OnQueryHits( pHits );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloads push handler

bool CDownloads::OnPush(const Hashes::Guid& oGUID, CConnection* pConnection)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) ) return false;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( pDownload->OnAcceptPush( oGUID, pConnection ) ) return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloads eDonkey2000 callback handler

bool CDownloads::OnDonkeyCallback(CEDClient* pClient, CDownloadSource* pExcept)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(250) ) ) return false;

	if ( m_bClosing ) return false;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( pDownload->OnDonkeyCallback( pClient, pExcept ) ) return true;
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CDownloads verification handler

void CDownloads::OnVerify(const CLibraryFile* pFile, TRISTATE bVerified)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(500) ) ) return;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		if ( (*it++)->OnVerify( pFile, bVerified ) ) break;
	}
}

void CDownloads::OnRename(const wchar_t* pszSource, const wchar_t* /*pszTarget*/)
{
	std::lock_guard< decltype(Transfers.m_pSection) > oTransfersLock( Transfers.m_pSection );

	if ( CDownload* pDownload = Downloads.FindByPath( pszSource ) )
	{
		if ( ! pDownload->IsTasking() )
		{
			pDownload->Remove();
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloads load and save

void CDownloads::Load()
{

	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	DownloadGroups.CreateDefault();

	const std::wstring strRootPath = Settings.Downloads.IncompletePath + L"\\";

	for ( const std::wstring& sName : RazaListDirectory( Settings.Downloads.IncompletePath ) )
	{
		if ( RazaStrICmp( RazaPathFindExtension( sName.c_str() ), L".sd" ) == 0 )
			Load( strRootPath + sName );
	}

	Save( false );
	DownloadGroups.Load();
	Transfers.StartThread();
}

CDownload* CDownloads::Load(const std::wstring& strPath)
{
	CDownload* pDownload = new CDownload();
	if ( pDownload->Load( strPath.c_str() ) )
	{
		if ( pDownload->IsSeeding() )
		{
			if ( ! Settings.BitTorrent.AutoSeed )
			{
				DeleteFileEx( strPath.c_str(), false, true, true );
				DeleteFileEx( ( strPath + L".sav" ).c_str(), false, false, true );
				DeleteFileEx( ( strPath + L".png" ).c_str(), false, false, true );
				delete pDownload;
				return nullptr;
			}
			pDownload->m_bComplete = true;
			pDownload->m_bVerify = TRI_TRUE;
		}
		m_pList.push_back( pDownload );
		return pDownload;
	}
	else
	{
		DeleteFileEx( strPath.c_str(), false, true, true );
		DeleteFileEx( ( strPath + L".sav" ).c_str(), false, false, true );
		DeleteFileEx( ( strPath + L".png" ).c_str(), false, false, true );
		delete pDownload;
		return nullptr;
	}
}

void CDownloads::Save(bool bForce)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CDownload* pDownload = *it++;
		if ( bForce || pDownload->IsModified() )
			pDownload->Save( true );
	}
}
