#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Network.h"
#include "PongCache.h"
#include "G1Packet.h"


//////////////////////////////////////////////////////////////////////
// CPongCache construction

CPongCache::CPongCache()
	: m_nTime ( 0 )
{
}

CPongCache::~CPongCache()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CPongCache clear

void CPongCache::Clear()
{
	for ( POSITION pos = m_pCache.GetHeadPosition() ; pos ; )
	{
		CPongItem* pItem = m_pCache.GetNext( pos );
		delete pItem;
	}

	m_pCache.clear();

	m_nTime = GetTickCount();
}

BOOL CPongCache::ClearIfOld()
{
	ASSUME_LOCK( Network.m_pSection );

	if ( GetTickCount() - m_nTime >= Settings.Gnutella1.PongCache )
	{
		Clear();
		return TRUE;
	}

	return FALSE;
}

void CPongCache::ClearNeighbour(CNeighbour* pNeighbour)
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pCache.GetHeadPosition() ; pos ; )
	{
		CPongItem* pItem = m_pCache.GetNext( pos );
		if ( pItem->m_pNeighbour == pNeighbour )
		{
			delete pItem;
			m_pCache.RemoveAt( pos );
		}
	}

	m_nTime = GetTickCount();
}

//////////////////////////////////////////////////////////////////////
// CPongCache add

CPongItem* CPongCache::Add(CNeighbour* pNeighbour, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume)
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pCache.GetHeadPosition() ; pos ; )
	{
		CPongItem* pItem = m_pCache.GetNext( pos );

		if ( pItem->m_nPort != nPort ) continue;
		if ( pItem->m_nHops != nHops ) continue;

		if ( memcmp( &pItem->m_pAddress, pAddress, sizeof(IN_ADDR) ) == 0 )
		{
			pItem->m_nFiles		= nFiles;
			pItem->m_nVolume	= nVolume;
			return pItem;
		}
	}

	CPongItem* pItem = new CPongItem( pNeighbour, pAddress, nPort, nHops, nFiles, nVolume );

	m_pCache.push_back( pItem );

	return pItem;
}

//////////////////////////////////////////////////////////////////////
// CPongCache lookup

CPongItem* CPongCache::Lookup(CNeighbour* pNotFrom, uint8_t nHops, CListCompat< CPongItem* >* pIgnore) const
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pCache.GetHeadPosition() ; pos ; )
	{
		CPongItem* pItem = m_pCache.GetNext( pos );

		if ( pItem->m_nHops != nHops ) continue;
		if ( pItem->m_pNeighbour == pNotFrom ) continue;

		if ( pIgnore && pIgnore->Find( pItem ) ) continue;

		return pItem;
	}

	return NULL;
}

CPongItem* CPongCache::Lookup(CNeighbour* pFrom) const
{
	ASSUME_LOCK( Network.m_pSection );

	for ( POSITION pos = m_pCache.GetHeadPosition() ; pos ; )
	{
		CPongItem* pItem = m_pCache.GetNext( pos );

		if ( pItem->m_pNeighbour == pFrom )
			return pItem;
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CPongCache list access

/*POSITION CPongCache::GetIterator() const
{
	ASSUME_LOCK( Network.m_pSection );

	return m_pCache.GetHeadPosition();
}

CPongItem* CPongCache::GetNext(POSITION& pos) const
{
	ASSUME_LOCK( Network.m_pSection );

	return m_pCache.GetNext( pos );
}*/


//////////////////////////////////////////////////////////////////////
// CPongItem construction

CPongItem::CPongItem(CNeighbour* pNeighbour, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume)
	: m_pNeighbour	( pNeighbour )
	, m_pAddress	( *pAddress )
	, m_nPort		( nPort )
	, m_nHops		( nHops )
	, m_nFiles		( nFiles )
	, m_nVolume		( nVolume )
{
}

//////////////////////////////////////////////////////////////////////
// CPongItem packet conversion

CG1Packet* CPongItem::ToPacket(int32_t nTTL, const Hashes::Guid& oGUID) const
{
	CG1Packet* pPong = CG1Packet::New( G1_PACKET_PONG, nTTL, oGUID );

	if ( pPong != NULL )
	{
		pPong->m_nHops = m_nHops;

		pPong->WriteShortLE( m_nPort );
		pPong->WriteLongLE( *(uint32_t*)&m_pAddress );
		pPong->WriteLongLE( m_nFiles );
		pPong->WriteLongLE( m_nVolume );
	}

	return pPong;
}
