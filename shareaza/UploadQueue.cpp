#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Uploads.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "UploadTransferED2K.h"
#include "EDClient.h"
#include "QuerySearch.h"
#include "Neighbours.h"
#include <tinyxml2.h>
#include "ValueConv.h"

//////////////////////////////////////////////////////////////////////
// CUploadQueue construction

CUploadQueue::CUploadQueue() :
	m_nIndex			( 0 )
,	m_bEnable			( true )

,	m_nProtocols		( 0ul )
,	m_nMinSize			( 0ull )
,	m_nMaxSize			( ~0ull )
,	m_nFileStateFlag	( ulqBoth )

,	m_nCapacity			( 20 )
,	m_nMinTransfers		( 1 )
,	m_nMaxTransfers		( 10 )
,	m_nBandwidthPoints	( 10 )
,	m_bRotate			( false )
,	m_nRotateTime		( 300ul )
,	m_nRotateChunk		( 0ul )
,	m_bRewardUploaders	( false )

,	m_bExpanded			( true )
,	m_bSelected			( false )
,	m_nMeasured			( 0ul )
{
}

CUploadQueue::~CUploadQueue()
{
	for ( auto it = m_pActive.begin() ; it != m_pActive.end() ; ++it )
	{
		CUploadTransfer* pUpload = *it;
		pUpload->m_pQueue = nullptr;
	}

	for ( uint32_t nPosition = 0 ; nPosition < GetQueuedCount() ; nPosition++ )
	{
		CUploadTransfer* pUpload = m_pQueued[ nPosition ];
		pUpload->m_pQueue = nullptr;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue string criteria

//////////////////////////////////////////////////////////////////////
// CUploadQueue criteria testing

bool CUploadQueue::CanAccept(PROTOCOLID nProtocol, const wchar_t* pszName, uint64_t nSize, uint32_t nFileState, const wchar_t* pszShareTags) const
{
	if ( ! m_bEnable ) return false;

	if ( nSize < m_nMinSize ) return false;
	if ( nSize > m_nMaxSize ) return false;

	if ( m_nProtocols != 0 &&
		 ( m_nProtocols & ( 1 << nProtocol ) ) == 0 ) return false;

	if ( (m_nFileStateFlag & nFileState) == 0 ) return false;

	if ( m_sShareTag.length() > 0 )
	{
		if ( pszShareTags == nullptr ) return false;
		if ( StrIStr( pszShareTags, m_sShareTag.c_str() ) == nullptr ) return false;
	}

	if ( m_sNameMatch.length() > 0 )
	{
		if ( pszName == nullptr ) return false;
		if ( CQuerySearch::WordMatch( pszName, m_sNameMatch.c_str() ) == false ) return false;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue enqueue

bool CUploadQueue::Enqueue(CUploadTransfer* pUpload, bool bForce, bool bStart)
{
	assert( pUpload != nullptr );
	assert( pUpload->m_pQueue == nullptr );

	if ( ! bForce && ! bStart )	//If this upload isn't forced, check to see if it's valid to queue
	{
		if ( m_bRewardUploaders && ( pUpload->m_nUserRating > urSharing  ) )
		{
			// If reward is on, a non-sharer might not queue.
			// Check if the # already queued plus # reserved by the reward
			// percentage is greater than the queue would be able to hold.
			uint32_t nReserved = m_nCapacity * Settings.Uploads.RewardQueuePercentage / 100ul;
			if ( GetQueuedCount() + nReserved >= m_nCapacity )
			{
				return false;
			}
		}
		else
		{
			// If reward is off, or user is known to share, just check if the queue is full
			if ( IsFull() )
				return false;
		}
	}

	m_pQueued.push_back( pUpload );
	pUpload->m_pQueue = this;

	if ( bStart )
	{
		StartImpl( pUpload );

		if ( GetTransferCount() <= m_nMinTransfers )
			SpreadBandwidth();
		else
			pUpload->m_nBandwidth = Settings.Bandwidth.Uploads / std::max( uint32_t( 1 ), m_nMinTransfers );
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue dequeue

bool CUploadQueue::Dequeue(CUploadTransfer* pUpload)
{
	assert( pUpload != nullptr );
	assert( pUpload->m_pQueue == this );

	if ( auto it = std::find( m_pActive.begin(), m_pActive.end(), pUpload ) ; it != m_pActive.end() )
	{
		pUpload->m_pQueue = nullptr;
		m_pActive.erase( it );
		RescaleBandwidth();
		return true;
	}

	for ( uint32_t nPosition = 0 ; nPosition < GetQueuedCount() ; nPosition++ )
	{
		if ( m_pQueued[ nPosition ] == pUpload )
		{
			pUpload->m_pQueue = nullptr;
			m_pQueued.erase( m_pQueued.begin() + nPosition );
			return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue position lookup (and optional start)

int32_t CUploadQueue::GetPosition(CUploadTransfer* pUpload, bool bStart)
{
	assert( pUpload != nullptr );
	assert( pUpload->m_pQueue == this );

	if ( std::find( m_pActive.begin(), m_pActive.end(), pUpload ) != m_pActive.end() ) return 0;

	for ( uint32_t nPosition = 0 ; nPosition < GetQueuedCount() ; nPosition++ )
	{
		if ( m_pQueued[ nPosition ] == pUpload )
		{
			if ( nPosition == 0 && Start( pUpload, ! bStart ) ) return 0;
			return nPosition + 1;
		}
	}

	return -1;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue position stealing

bool CUploadQueue::StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource)
{
	assert( pTarget != nullptr );
	assert( pSource != nullptr );
	assert( pTarget->m_pQueue == nullptr );
	assert( pSource->m_pQueue == this );

	if ( auto it = std::find( m_pActive.begin(), m_pActive.end(), pSource ) ; it != m_pActive.end() )
	{
		*it = pTarget;
		pTarget->m_pQueue = this;
		pSource->m_pQueue = nullptr;
		pTarget->m_nBandwidth = pSource->m_nBandwidth;
		return true;
	}

	for ( uint32_t nPosition = 0 ; nPosition < GetQueuedCount() ; nPosition++ )
	{
		if ( m_pQueued[ nPosition ] == pSource )
		{
			m_pQueued[ nPosition ] = pTarget;
			pTarget->m_pQueue = this;
			pSource->m_pQueue = nullptr;
			return true;
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue move transfers from queued to active

bool CUploadQueue::Start(CUploadTransfer* pUpload, bool bPeek)
{
	assert( pUpload != nullptr );
	assert( pUpload->m_pQueue == this );
	assert( std::find( m_pActive.begin(), m_pActive.end(), pUpload ) == m_pActive.end() );

	uint32_t nTransfers = GetTransferCount();
	if ( nTransfers >= m_nMaxTransfers ) return false;

	if ( nTransfers < m_nMinTransfers )
	{
		if ( bPeek ) return true;
		StartImpl( pUpload );
		SpreadBandwidth();
		return true;
	}

	if ( uint32_t nAvailable = GetAvailableBandwidth() )
	{
		if ( bPeek ) return true;
		StartImpl( pUpload );
		pUpload->SetSpeedLimit( nAvailable );
		return true;
	}

	return false;
}

void CUploadQueue::StartImpl(CUploadTransfer* pUpload)
{
	assert( pUpload != nullptr );
	assert( pUpload->m_pQueue == this );
	Dequeue( pUpload );
	m_pActive.push_back( pUpload );
	pUpload->m_pQueue = this;
	if ( pUpload->m_nProtocol == PROTOCOL_ED2K )
	{
		CUploadTransferED2K * pEdUpload = static_cast<CUploadTransferED2K *>(pUpload);
		pEdUpload->m_pClient->Connect();
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue bandwidth limiting

uint32_t CUploadQueue::GetBandwidthPoints(uint32_t nTransfers) const
{
	if ( nTransfers == (uint32_t)-1 ) nTransfers = GetTransferCount();

	if ( nTransfers == 0 ) return 0;
	if ( nTransfers >= m_nMinTransfers ) return m_nBandwidthPoints;

	return m_nBandwidthPoints * nTransfers / std::max( uint32_t( 1 ), m_nMinTransfers );
}

uint32_t CUploadQueue::GetBandwidthLimit(uint32_t nTransfers) const
{
	uint32_t nLocalPoints = GetBandwidthPoints( nTransfers );
	if ( nLocalPoints == 0 ) return 0;

	uint32_t nTotalPoints = nLocalPoints;

	std::lock_guard< decltype(UploadQueues.m_pSection) > oLock( UploadQueues.m_pSection );
	for ( auto pos = UploadQueues.GetList().begin(); pos != UploadQueues.GetList().end(); )
	{
		CUploadQueue* pOther = *pos++;
		if ( pOther != this ) nTotalPoints += pOther->GetBandwidthPoints();
	}

	return Uploads.GetBandwidthLimit() *
		( nLocalPoints + Settings.Uploads.ThrottleMode ) / std::max( uint32_t( 1 ), nTotalPoints );
}

uint32_t CUploadQueue::GetAvailableBandwidth() const
{
	uint32_t nTransfers = GetTransferCount();

	if ( nTransfers < m_nMinTransfers )
	{
		nTransfers ++;
		return GetBandwidthLimit( nTransfers ) / nTransfers;
	}

	uint32_t nTotal = GetBandwidthLimit();
	uint32_t nUsed = 0;

	for ( auto it = m_pActive.begin() ; it != m_pActive.end() ; ++it )
	{
		CUploadTransfer* pActive = *it;
		// If newly queued host is set as "Next", don't count allocated bandwidth
		// Max speed in such case is zero.
		nUsed += pActive->GetMaxSpeed();
	}

	if ( nUsed >= nTotal ) return 0;

	uint32_t nAvailable = nTotal - nUsed;

	if ( nAvailable < Settings.Uploads.FreeBandwidthValue ) return 0;
	if ( nAvailable < ( nTotal * Settings.Uploads.FreeBandwidthFactor / 100 ) ) return 0;

	return nAvailable;
}

uint32_t CUploadQueue::GetPredictedBandwidth() const
{
	// This could be more accurate
	return GetBandwidthLimit( m_nMinTransfers ) /
		std::min( std::max( m_nMinTransfers, uint32_t( 1 ) ), GetTransferCount() + 1 );
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue bandwidth spreading

void CUploadQueue::SpreadBandwidth()
{
	const uint32_t nCount = GetTransferCount();
	if ( nCount == 0 )
		// Nothing to do
		return;

	const uint32_t nLimit = GetBandwidthLimit() / nCount;
	for ( auto it = m_pActive.begin() ; it != m_pActive.end() ; ++it )
	{
		CUploadTransfer* pActive = *it;
		pActive->SetSpeedLimit( nLimit );
	}
}

void CUploadQueue::RescaleBandwidth()
{
	const uint32_t nCount = GetTransferCount();
	if ( nCount == 0 )
		// Nothing to do
		return;

	if ( nCount <= m_nMinTransfers )
	{
		SpreadBandwidth();
		return;
	}

	const uint32_t nTotal = GetBandwidthLimit();
	if ( nTotal == 0 )
		return;

	uint32_t nAllocated = 0;
	for ( auto it = m_pActive.begin() ; it != m_pActive.end() ; ++it )
	{
		CUploadTransfer* pActive = *it;
		// If newly queued host is set as "Next", don't count allocated bandwidth
		// Max speed in such case is zero.
		nAllocated += pActive->GetMaxSpeed();
	}

	if ( nAllocated == 0 )
	{
		SpreadBandwidth();
		return;
	}

	const double nScale = (double)nTotal / nAllocated;
	for ( auto it = m_pActive.begin() ; it != m_pActive.end() ; ++it )
	{
		CUploadTransfer* pActive = *it;
		pActive->SetSpeedLimit( (uint32_t)( nScale * pActive->GetMaxSpeed() ) );
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadQueue XML persistence

void CUploadQueue::ToXML(tinyxml2::XMLElement* pNode) const
{
	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	(pNode)->SetAttribute( "enable", m_bEnable != false );
	(pNode)->SetAttribute( "protocols", (uint32_t)m_nProtocols );
	(pNode)->SetAttribute( "minSize", (uint64_t)(m_nMinSize) );
	(pNode)->SetAttribute( "maxSize", (uint64_t)(m_nMaxSize) );
	(pNode)->SetAttribute( "fileState", (uint32_t)m_nFileStateFlag );
	{ std::string strVal = Conv::Utf8( m_sShareTag ); if ( !strVal.empty() ) (pNode)->SetAttribute( "shareTag", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sNameMatch ); if ( !strVal.empty() ) (pNode)->SetAttribute( "nameMatch", strVal.c_str() ); };

	(pNode)->SetAttribute( "capacity", (uint32_t)m_nCapacity );
	(pNode)->SetAttribute( "minTransfers", (uint32_t)m_nMinTransfers );
	(pNode)->SetAttribute( "maxTransfers", (uint32_t)m_nMaxTransfers );
	(pNode)->SetAttribute( "bandwidthPoints", (uint32_t)m_nBandwidthPoints );
	(pNode)->SetAttribute( "rotate", m_bRotate != false );
	(pNode)->SetAttribute( "rotateTime", (uint32_t)m_nRotateTime );
	(pNode)->SetAttribute( "rotateChunk", (uint32_t)m_nRotateChunk );
	(pNode)->SetAttribute( "rewardUploaders", m_bRewardUploaders != false );

	(pNode)->SetAttribute( "expanded", m_bExpanded != false );
}

void CUploadQueue::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return;

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_bEnable = (pNode)->BoolAttribute( "enable", true ) ? true : false;

	m_nProtocols = (uint32_t)(pNode)->UnsignedAttribute( "protocols" );
	m_nMinSize = (pNode)->Unsigned64Attribute( "minSize" );
	m_nMaxSize = (pNode)->Unsigned64Attribute( "maxSize" );
	m_nFileStateFlag = (uint32_t)(pNode)->UnsignedAttribute( "fileState", ulqBoth );
	m_sShareTag = Conv::Wide( (pNode)->Attribute( "shareTag" ) );
	m_sNameMatch = Conv::Wide( (pNode)->Attribute( "nameMatch" ) );

	m_nCapacity = (uint32_t)(pNode)->UnsignedAttribute( "capacity" );
	m_nMinTransfers = (uint32_t)(pNode)->UnsignedAttribute( "minTransfers" );
	m_nMaxTransfers = (uint32_t)(pNode)->UnsignedAttribute( "maxTransfers" );
	m_nBandwidthPoints = (uint32_t)(pNode)->UnsignedAttribute( "bandwidthPoints" );
	m_bRotate = (pNode)->BoolAttribute( "rotate", false ) ? true : false;
	m_nRotateTime = (uint32_t)(pNode)->UnsignedAttribute( "rotateTime" );
	m_nRotateChunk = (uint32_t)(pNode)->UnsignedAttribute( "rotateChunk" );
	m_bRewardUploaders = (pNode)->BoolAttribute( "rewardUploaders", false ) ? true : false;

	m_bExpanded = (pNode)->BoolAttribute( "expanded", true ) ? true : false;
}
