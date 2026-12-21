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
	, m_nLimitGeneric		( 0 )
	, m_nLimitDonkey		( 0 )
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

POSITION CDownloads::GetIterator() const
{
	ASSUME_LOCK( Transfers.m_pSection );

	return m_pList.GetHeadPosition();
}

POSITION CDownloads::GetReverseIterator() const
{
	ASSUME_LOCK( Transfers.m_pSection );

	return m_pList.GetTailPosition();
}

CDownload* CDownloads::GetNext(POSITION& pos) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	return m_pList.GetNext( pos );
}

CDownload* CDownloads::GetPrevious(POSITION& pos) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	return m_pList.GetPrev( pos );
}

BOOL CDownloads::Check(CDownload* pDownload) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	return std::find( m_pList.begin(), m_pList.end(), pDownload ) != m_pList.end();
}

//////////////////////////////////////////////////////////////////////
// CDownloads add an empty download (privileged)

CDownload* CDownloads::Add(BOOL bAddToHead)
{
	ASSUME_LOCK( Transfers.m_pSection );

	CDownload* pDownload = new CDownload();
	if ( ! pDownload )
		// Out of memory
		return NULL;

	if ( bAddToHead )
		m_pList.push_front( pDownload );
	else
		m_pList.push_back( pDownload );

	return pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads add download from a hit or from a file

CDownload* CDownloads::Add(CQueryHit* pHit, BOOL bAddToHead)
{
	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	CDownload* pDownload = NULL;
	BOOL bNew = TRUE;

	if ( pDownload == NULL && pHit->m_oSHA1 )
		pDownload = FindBySHA1( pHit->m_oSHA1 );
	if ( pDownload == NULL && pHit->m_oTiger )
		pDownload = FindByTiger( pHit->m_oTiger );
	if ( pDownload == NULL && pHit->m_oED2K )
		pDownload = FindByED2K( pHit->m_oED2K );
	if ( pDownload == NULL && pHit->m_oBTH )
		pDownload = FindByBTH( pHit->m_oBTH );
	if ( pDownload == NULL && pHit->m_oMD5 )
		pDownload = FindByMD5( pHit->m_oMD5 );

	if ( pDownload != NULL && ! pDownload->IsSeeding() )
	{
		wprintf( L"The file \"%s\" is already being downloaded, adding sources.\n", pDownload->GetDisplayName().c_str() );

		bNew = FALSE;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return NULL;
	}

	pDownload->AddSourceHit( pHit, bNew );

	if ( bNew )
	{
		wprintf( L"Added \"%s\" to download queue with %i source(s).\n", pDownload->GetDisplayName().c_str(), pDownload->GetEffectiveSourceCount() );

		if ( pDownload->m_oSHA1 ) pDownload->m_bSHA1Trusted = true;
		if ( pDownload->m_oTiger ) pDownload->m_bTigerTrusted = true;
		if ( pDownload->m_oED2K ) pDownload->m_bED2KTrusted = true;
		if ( pDownload->m_oBTH ) pDownload->m_bBTHTrusted = true;
		if ( pDownload->m_oMD5 ) pDownload->m_bMD5Trusted = true;
	}

	pHit->m_bDownload = TRUE;

	DownloadGroups.Link( pDownload );
	Transfers.StartThread();

	if ( bAddToHead )
		pDownload->Resume();

	return pDownload;
}

CDownload* CDownloads::Add(CMatchFile* pFile, BOOL bAddToHead)
{
	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	CDownload* pDownload = NULL;
	BOOL bNew = TRUE;

	if ( pDownload == NULL && pFile->m_oSHA1 )
		pDownload = FindBySHA1( pFile->m_oSHA1 );
	if ( pDownload == NULL && pFile->m_oTiger )
		pDownload = FindByTiger( pFile->m_oTiger );
	if ( pDownload == NULL && pFile->m_oED2K )
		pDownload = FindByED2K( pFile->m_oED2K );
	if ( pDownload == NULL && pFile->m_oBTH )
		pDownload = FindByBTH( pFile->m_oBTH );
	if ( pDownload == NULL && pFile->m_oMD5 )
		pDownload = FindByMD5( pFile->m_oMD5 );

	if ( pDownload )
	{
		wprintf( L"The file \"%s\" is already being downloaded, adding sources.\n", pDownload->GetDisplayName().c_str() );

		bNew = FALSE;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return NULL;
	}

	pDownload->AddSourceHit( pFile, bNew );

	if ( bNew )
	{
		wprintf( L"Added \"%s\" to download queue with %i source(s).\n", pDownload->GetDisplayName().c_str(), pDownload->GetEffectiveSourceCount() );

		if ( pDownload->m_oSHA1 ) pDownload->m_bSHA1Trusted = true;
		if ( pDownload->m_oTiger ) pDownload->m_bTigerTrusted = true;
		if ( pDownload->m_oED2K ) pDownload->m_bED2KTrusted = true;
		if ( pDownload->m_oBTH ) pDownload->m_bBTHTrusted = true;
		if ( pDownload->m_oMD5 ) pDownload->m_bMD5Trusted = true;
	}

	pFile->m_bDownload = TRUE;

	DownloadGroups.Link( pDownload );
	Transfers.StartThread();

	if ( bAddToHead )
		pDownload->Resume();

	return pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads add download from a URL

CDownload* CDownloads::Add(const CShareazaURL& oURL, BOOL bAddToHead, const wchar_t* pszTargetFolder)
{
	if ( oURL.m_nAction != CShareazaURL::uriDownload &&
		 oURL.m_nAction != CShareazaURL::uriSource ) return NULL;

	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	CDownload* pDownload = NULL;
	BOOL bNew = TRUE;

	if ( pDownload == NULL && oURL.m_oSHA1 )
		pDownload = FindBySHA1( oURL.m_oSHA1 );
	if ( pDownload == NULL && oURL.m_oTiger )
		pDownload = FindByTiger( oURL.m_oTiger );
	if ( pDownload == NULL && oURL.m_oED2K )
		pDownload = FindByED2K( oURL.m_oED2K );
	if ( pDownload == NULL && oURL.m_oBTH )
		pDownload = FindByBTH( oURL.m_oBTH );
	if ( pDownload == NULL && oURL.m_oMD5 )
		pDownload = FindByMD5( oURL.m_oMD5 );

	if ( pDownload )
	{
		wprintf( L"The file \"%s\" is already being downloaded, adding sources.\n", pDownload->GetDisplayName().c_str() );

		bNew = FALSE;
	}
	else
	{
		pDownload = Add( bAddToHead );
		if ( ! pDownload )
			return NULL;
	}

	if ( pszTargetFolder != NULL && *pszTargetFolder )
		pDownload->m_sTargetFolder = pszTargetFolder;

	pDownload->AddSourceHit( oURL, bNew );

	if ( bNew )
	{
		wprintf( L"Added \"%s\" to download queue with %i source(s).\n", pDownload->GetDisplayName().c_str(), pDownload->GetEffectiveSourceCount() );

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

void CDownloads::PauseAll()
{
	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		GetNext( pos )->Pause( FALSE );
	}
}

void CDownloads::ClearCompleted()
{
	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( ( pDownload->IsCompleted() ) && ( !pDownload->IsSeeding() ) ) pDownload->Remove();
	}
}

void CDownloads::ClearPaused()
{
	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( pDownload->IsPaused() ) pDownload->Remove();
	}
}

void CDownloads::Clear(bool bShutdown)
{
	CQuickLock pLock( Transfers.m_pSection );

	m_bClosing = true;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		Remove( GetNext( pos ) );
	}

	m_pList.clear();
	m_bClosing = bShutdown;
}

void CDownloads::CloseTransfers()
{
	CQuickLock pLock( Transfers.m_pSection );

	m_bClosing = true;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		GetNext( pos )->CloseTransfers();
	}

	m_bClosing = false;
	m_nComplete	= 0;
	m_nTotal	= 0;
	m_nTransfers = 0;
	m_nBandwidth = 0;
}

//////////////////////////////////////////////////////////////////////
// CDownloads list access

int32_t CDownloads::GetSeedCount() const
{
	int32_t nCount = 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );

		if ( pDownload->IsSeeding() ) nCount++;
	}

	return nCount;
}

int32_t CDownloads::GetActiveTorrentCount() const
{
	int32_t nCount = 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );

		if ( pDownload->IsDownloading() && pDownload->IsTorrent() &&
			! pDownload->IsSeeding()	&& ! pDownload->IsCompleted() &&
			! pDownload->IsMoving()		&& ! pDownload->IsPaused() )
				nCount++;
	}

	return nCount;
}

INT_PTR CDownloads::GetCount(BOOL bActiveOnly) const
{
	if ( ! bActiveOnly )
		return m_pList.size();

	INT_PTR nCount = 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		const CDownload* pDownload = GetNext( pos );

		if ( ! pDownload->IsMoving() && ! pDownload->IsPaused() && pDownload->GetEffectiveSourceCount() > 0 )
				nCount++;
	}

	return nCount;
}

/*DWORD CDownloads::GetTransferCount() const
{
	DWORD nCount = 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		nCount += GetNext( pos )->GetTransferCount();
	}

	return nCount;
}*/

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

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		const CDownload* pDownload = GetNext( pos );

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

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		const CDownload* pDownload = GetNext( pos );

		nCount += pDownload->GetTransferCount( dtsConnecting, NULL, nLimit > 0 ? nLimit - nCount: 0 );

		if ( nLimit > 0 && nLimit <= nCount )
			break;
	}

	return nCount;
}

void CDownloads::Remove(CDownload* pDownload)
{
	ASSUME_LOCK( Transfers.m_pSection );

	if ( auto it = std::find( m_pList.begin(), m_pList.end(), pDownload ); it != m_pList.end() )
		m_pList.erase( it );

	delete pDownload;
}

//////////////////////////////////////////////////////////////////////
// CDownloads find by pointer or hash

BOOL CDownloads::Check(CDownloadSource* pSource) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		if ( GetNext( pos )->CheckSource( pSource ) )
			return TRUE;
	}

	return FALSE;
}

bool CDownloads::CheckActive(CDownload* pDownload, int32_t nScope) const
{
	for ( POSITION pos = GetReverseIterator() ; pos && nScope > 0 ; )
	{
		CDownload* pTest = GetPrevious( pos );
		bool bActive = !pTest->IsPaused() && !pTest->IsCompleted();

		if ( pDownload == pTest )
			return bActive;

		if ( bActive )
			--nScope;
	}

	return false;
}

CDownload* CDownloads::FindBySDName(const std::wstring& sSDName) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( _wcsicmp( sSDName.c_str(), PathFindFileName( pDownload->m_sPath.c_str() ) ) == 0 )
			return pDownload;
	}
	return NULL;
}

CDownload* CDownloads::FindByPath(const std::wstring& sPath) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( pDownload->FindByPath( sPath ) )
			return pDownload;
	}
	return NULL;
}

CDownload* CDownloads::FindByURN(const wchar_t* pszURN, BOOL bSharedOnly) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	CDownload* pDownload;
	Hashes::TigerHash oTiger;
	Hashes::Sha1Hash oSHA1;
	Hashes::Ed2kHash oED2K;
	Hashes::BtHash oBTH;
	Hashes::Md5Hash oMD5;

	if ( oSHA1.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindBySHA1( oSHA1, bSharedOnly ) ) != NULL ) return pDownload;
	}

	if ( oTiger.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByTiger( oTiger, bSharedOnly ) ) != NULL ) return pDownload;
	}

	if ( oED2K.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByED2K( oED2K, bSharedOnly ) ) != NULL ) return pDownload;
	}

	if ( oBTH.fromUrn( pszURN ) || oBTH.fromUrn< Hashes::base16Encoding >( pszURN ) )
	{
		if ( ( pDownload = FindByBTH( oBTH, bSharedOnly ) ) != NULL ) return pDownload;
	}

	if ( oMD5.fromUrn( pszURN ) )
	{
		if ( ( pDownload = FindByMD5( oMD5, bSharedOnly ) ) != NULL ) return pDownload;
	}

	return NULL;
}

CDownload* CDownloads::FindBySHA1(const Hashes::Sha1Hash& oSHA1, BOOL bSharedOnly) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( validAndEqual( pDownload->m_oSHA1, oSHA1 ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() ) )
				return pDownload;
		}
	}

	return NULL;
}

CDownload* CDownloads::FindByTiger(const Hashes::TigerHash& oTiger, BOOL bSharedOnly) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( validAndEqual( pDownload->m_oTiger, oTiger ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() ) )
				return pDownload;
		}
	}

	return NULL;
}

CDownload* CDownloads::FindByED2K(const Hashes::Ed2kHash& oED2K, BOOL bSharedOnly) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( validAndEqual( pDownload->m_oED2K, oED2K ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() && pDownload->IsStarted() )
				&& ( pDownload->m_nSize > ED2K_PART_SIZE || pDownload->IsCompleted() ) )
				return pDownload;
		}
	}

	return NULL;
}

CDownload* CDownloads::FindByBTH(const Hashes::BtHash& oBTH, BOOL bSharedOnly) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( validAndEqual( pDownload->m_oBTH, oBTH ) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() ) )
				return pDownload;
		}
	}

	return NULL;
}

CDownload* CDownloads::FindByMD5(const Hashes::Md5Hash& oMD5, BOOL bSharedOnly) const
{
	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( validAndEqual( pDownload->m_oMD5, oMD5) )
		{
			if ( ! bSharedOnly || ( pDownload->IsShared() ) )
				return pDownload;
		}
	}

	return NULL;
}


//////////////////////////////////////////////////////////////////////
// CDownloads serialization ID

CDownload* CDownloads::FindBySID(uint32_t nSerID) const
{
	ASSUME_LOCK( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( pDownload->m_nSerID == nSerID ) return pDownload;
	}

	return NULL;
}

uint32_t CDownloads::GetFreeSID()
{
	ASSUME_LOCK( Transfers.m_pSection );

	for ( ;; )
	{
		uint32_t nSerID = GetRandomNum( 0ui32, _UI32_MAX );
		for ( POSITION pos = GetIterator() ; pos ; )
		{
			CDownload* pDownload = GetNext( pos );
			if ( pDownload->m_nSerID == nSerID ) { nSerID = 0; break; }
		}

		if ( nSerID ) return nSerID;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloads ordering

BOOL CDownloads::Move(CDownload* pDownload, int32_t nDelta)
{
	CQuickLock pLock( Transfers.m_pSection );

	auto itMe = std::find( m_pList.begin(), m_pList.end(), pDownload );
	if ( itMe == m_pList.end() ) return FALSE;

	auto itOther = itMe;

	if ( nDelta == -1 )
	{
		if ( itMe == m_pList.begin() ) return FALSE;
		--itOther;
	}
	else if ( nDelta == 1 )
	{
		++itOther;
		if ( itOther == m_pList.end() ) return FALSE;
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

	return TRUE;
}

BOOL CDownloads::Swap(CDownload* p1, CDownload*p2)
{
	CQuickLock pLock( Transfers.m_pSection );

	auto it1 = std::find( m_pList.begin(), m_pList.end(), p1 );
	if ( it1 == m_pList.end() ) return FALSE;

	auto it2 = std::find( m_pList.begin(), m_pList.end(), p2 );
	if ( it2 == m_pList.end() ) return FALSE;

	m_pList.insert( std::next( it2 ), p1 );
	m_pList.erase( it2 );
	m_pList.insert( std::next( it1 ), p2 );
	m_pList.erase( it1 );
	return TRUE;
}

BOOL CDownloads::Reorder(CDownload* pDownload, CDownload* pBefore)
{
	CQuickLock pLock( Transfers.m_pSection );

	auto it1 = std::find( m_pList.begin(), m_pList.end(), pDownload );
	if ( it1 == m_pList.end() ) return FALSE;

	if ( pBefore != NULL )
	{
		auto it2 = std::find( m_pList.begin(), m_pList.end(), pBefore );
		if ( it2 == m_pList.end() || it1 == it2 ) return FALSE;
		m_pList.erase( it1 );
		m_pList.insert( it2, pDownload );
	}
	else
	{
		m_pList.erase( it1 );
		m_pList.push_back( pDownload );
	}

	DownloadGroups.IncBaseCookie();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloads find amount downloaded from a user

QWORD CDownloads::GetAmountDownloadedFrom(IN_ADDR* pAddress)
{
	QWORD nTotal = 0;

	if ( pAddress == NULL ) return 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );

		nTotal += pDownload->GetAmountDownloadedFrom(pAddress);
	}

	return nTotal;
}

//////////////////////////////////////////////////////////////////////
// CDownloads bandwidth

uint32_t CDownloads::GetBandwidth() const
{
	uint32_t nTotal = 0;

	CQuickLock pLock( Transfers.m_pSection );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		nTotal += GetNext( pos )->GetMeasuredSpeed();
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

bool CDownloads::AllowMoreTransfers(IN_ADDR* pAddress, bool bFirstAttempt) const
{
	uint32_t nCount = 0, nLimit = 0;

	CRazaSingleLock oLock( &Transfers.m_pSection );
	if ( ! oLock.Lock( 100 ) )
		return false;

	if ( pAddress == NULL || bFirstAttempt )
	{
		if ( Settings.Downloads.MaxTransfers == 0 )
			return false;

		nLimit = Settings.Downloads.MaxTransfers;
	}
	else
	{
		auto it = m_pHostLimits.find( pAddress->S_un.S_addr );
		if ( it != m_pHostLimits.end() ) nLimit = it->second;
	}

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		nCount += GetNext( pos )->GetTransferCount( dtsCountAll, pAddress, nLimit > 0 ? nLimit - nCount : 1 );

		if ( nLimit > 0 && nCount >= nLimit )
			return false;
		else if ( nLimit == 0 && nCount > nLimit )
			return false;
	}

	return true;
}

void CDownloads::SetPerHostLimit(IN_ADDR* pAddress, uint32_t nLimit)
{
	m_pHostLimits[ pAddress->S_un.S_addr ] = nLimit;
}

//////////////////////////////////////////////////////////////////////
// CDownloads disk space helper

BOOL CDownloads::IsSpaceAvailable(QWORD nVolume, int32_t nPath)
{
	QWORD nMargin = 10485760;

	ULARGE_INTEGER nFree, nNull;

	if ( ( !nPath || nPath == dlPathIncomplete )
		&& GetDiskFreeSpaceEx( Settings.Downloads.IncompletePath.c_str(), &nFree,
			&nNull, &nNull ) )
	{
		if ( nFree.QuadPart < nVolume + nMargin )
			return FALSE;
	}

	if ( ( !nPath || nPath == dlPathComplete )
		&& GetDiskFreeSpaceEx( Settings.Downloads.CompletePath.c_str(), &nFree,
			&nNull, &nNull ) )
	{
		if ( nFree.QuadPart < nVolume + nMargin )
			return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloads run callback (threaded)

void CDownloads::OnRun()
{
	CRazaSingleLock oLock( &Transfers.m_pSection );
	if ( ! oLock.Lock( 250 ) )
		return;

	uint32_t tNow = GetTickCount();

	m_nTryingNoSourcesCount = 0;

	// Re-calculating bandwidth may be a little CPU heavy if there are a lot of transfers- limit
	// it to 4 times per second
	if ( ( ( tNow - m_tBandwidthLastCalc ) < 250 ) && ( tNow > m_tBandwidthLastCalc ) )
	{
		// Just run the downloads, don't bother re-calculating bandwidth
		++m_nRunCookie;

		QWORD nComplete = 0, nTotal = 0;
		for ( POSITION pos = GetIterator(); pos; )
		{
			CDownload* pDownload = GetNext( pos );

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
		uint32_t nRunningTransfers		= 0;	// Number of transfers that are downloading and transfering data
		uint32_t nRunningTransfersED2K	= 0;	// Number of ed2k transfers that are downloading and transfering data
		uint32_t nTotalBandwidthED2K	= 0;	// Total ed2k bandwidth in use.

		uint32_t nBandwidthAvailable	= min( ( Settings.Bandwidth.Downloads ?
			Settings.Bandwidth.Downloads : 0xffffffffu ),
			Settings.Connection.InSpeed * Kilobits / Bytes );
		uint32_t nBandwidthAvailableED2K = 0;
		BOOL bDonkeyRatioActive		= FALSE;

		{	// Lock transfers section
			CListCompat<CDownloadTransfer*> pTransfersToLimit;
			++m_nRunCookie;

			// Run all the downloads, select the transfers that need bandwidth limiting
			for ( POSITION pos = GetIterator(); pos; )
			{
				CDownload* pDownload = GetNext( pos );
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
						++nRunningTransfers;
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
				nBandwidthAvailableED2K = max( UploadQueues.GetMinimumDonkeyBandwidth(), UploadQueues.GetCurrentDonkeyBandwidth() );
				if ( nBandwidthAvailableED2K < 10240 )
				{
					bDonkeyRatioActive = TRUE;
					// ED2K 3:1 ratio if you aren't uploading at 10KB/s
					nBandwidthAvailableED2K *= 3;
				}
				else
					nBandwidthAvailableED2K = 0;
			}

			// Limit the transfers. Faster transfers get a bigger share of the bandwidth
			for ( POSITION pos = pTransfersToLimit.GetHeadPosition() ; pos ; )
			{
				CDownloadTransfer* pTransfer = pTransfersToLimit.GetNext( pos );

				uint32_t nCurrentSpeed = pTransfer->GetMeasuredSpeed();
				uint32_t nLimit;

				if ( nTotalBandwidth == 0 )
				{
					nLimit = nBandwidthAvailable / (uint32_t)pTransfersToLimit.size();
				}
				else
				{
					double nPercentageUsed = (double)nCurrentSpeed / (double)nTotalBandwidth;
					nPercentageUsed = min(nPercentageUsed, 0.90);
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
						nPercentageUsed = min(nPercentageUsed, 0.90);
						nLimitED2K = (uint32_t)(nBandwidthAvailableED2K * nPercentageUsed );
					}

					if ( nLimit ) nLimit = min( nLimit, nLimitED2K );
					else nLimit = nLimitED2K;
				}

				// Minimum allocation- 64 bytes / second to prevent time-outs.
				nLimit = max( nLimit, 64ul );

				pTransfer->m_nBandwidth = nLimit;
			}

		} 	// End of transfers section lock

		// Update limit assigned to new transfers
//		if ( nBandwidthAvailable > nTotalBandwidth )
//			m_nLimitNew = nBandwidthAvailable - nTotalBandwidth;
//		else
//			m_nLimitNew = Settings.Bandwidth.Request;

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

		DownloadGroups.Save( FALSE );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloads query hit handler

bool CDownloads::OnQueryHits(const CQueryHit* pHits)
{
	CRazaSingleLock pLock( &Transfers.m_pSection );
	if ( ! pLock.Lock( 250 ) )
		return false;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( ! pDownload->IsCompleted() && ! pDownload->IsMoving() )
			pDownload->OnQueryHits( pHits );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloads push handler

BOOL CDownloads::OnPush(const Hashes::Guid& oGUID, CConnection* pConnection)
{
	CRazaSingleLock pLock( &Transfers.m_pSection );
	if ( ! pLock.Lock( 250 ) ) return FALSE;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( pDownload->OnAcceptPush( oGUID, pConnection ) ) return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloads eDonkey2000 callback handler

BOOL CDownloads::OnDonkeyCallback(CEDClient* pClient, CDownloadSource* pExcept)
{
	CRazaSingleLock pLock( &Transfers.m_pSection );
	if ( ! pLock.Lock( 250 ) ) return FALSE;

	if ( m_bClosing ) return FALSE;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( pDownload->OnDonkeyCallback( pClient, pExcept ) ) return TRUE;
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownloads verification handler

void CDownloads::OnVerify(const CLibraryFile* pFile, TRISTATE bVerified)
{
	CRazaSingleLock pLock( &Transfers.m_pSection );
	if ( ! pLock.Lock( 500 ) ) return;

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		if ( GetNext( pos )->OnVerify( pFile, bVerified ) ) break;
	}
}

void CDownloads::OnRename(const wchar_t* pszSource, const wchar_t* /*pszTarget*/)
{
	CQuickLock oTransfersLock( Transfers.m_pSection );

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
//	m_nLimitNew = Settings.Bandwidth.Downloads;
	m_nLimitGeneric = Settings.Bandwidth.Downloads;
	m_nLimitDonkey = Settings.Bandwidth.Downloads;

	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	DownloadGroups.CreateDefault();

	const std::wstring strRootPath = Settings.Downloads.IncompletePath + L"\\";

	WIN32_FIND_DATA pFind = {};
	HANDLE hSearch = FindFirstFile( ( L"\\\\?\\" + strRootPath + L"*.sd" ).c_str(), &pFind );
	if ( hSearch != INVALID_HANDLE_VALUE )
	{
		do
		{
			Load( strRootPath + pFind.cFileName );
		}
		while ( FindNextFile( hSearch, &pFind ) );

		FindClose( hSearch );
	}

	Save( FALSE );
	DownloadGroups.Load();
	Transfers.StartThread();
}

CDownload* CDownloads::Load(const std::wstring& strPath)
{
	ASSUME_LOCK( Transfers.m_pSection );

	CAutoPtr< CDownload > pDownload ( new CDownload() );
	if ( pDownload->Load( strPath.c_str() ) )
	{
		if ( pDownload->IsSeeding() )
		{
			if ( ! Settings.BitTorrent.AutoSeed )
			{
				wprintf( L"Cleared download \"%s\".\n", pDownload->m_sName.c_str() );
				DeleteFileEx( strPath.c_str(), FALSE, TRUE, TRUE );
				DeleteFileEx( ( strPath + L".sav" ).c_str(), FALSE, FALSE, TRUE );
				DeleteFileEx( ( strPath + L".png" ).c_str(), FALSE, FALSE, TRUE );
				return NULL;
			}
			pDownload->m_bComplete = true;
			pDownload->m_bVerify = TRI_TRUE;
		}
		m_pList.push_back( pDownload );
		return pDownload.Detach();
	}
	else
	{
		wprintf( L"Cleared download \"%s\".\n", (  pDownload->m_sName.empty() ? strPath : pDownload->m_sName  ).c_str() );
		DeleteFileEx( strPath.c_str(), FALSE, TRUE, TRUE );
		DeleteFileEx( ( strPath + L".sav" ).c_str(), FALSE, FALSE, TRUE );
		DeleteFileEx( ( strPath + L".png" ).c_str(), FALSE, FALSE, TRUE );
		return NULL;
	}
}

void CDownloads::Save(BOOL bForce)
{
	CRazaSingleLock pLock( &Transfers.m_pSection, TRUE );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CDownload* pDownload = GetNext( pos );
		if ( bForce || pDownload->IsModified() )
			pDownload->Save( TRUE );
	}
}
