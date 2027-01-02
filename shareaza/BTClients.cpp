#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Network.h"
#include "Transfers.h"
#include "BTClients.h"
#include "BTClient.h"
#include "GProfile.h"

CBTClients BTClients;

//////////////////////////////////////////////////////////////////////
// CBTClients construction

CBTClients::CBTClients()
{
}

CBTClients::~CBTClients()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CBTClients clear

void CBTClients::Clear()
{
	std::unique_lock< decltype(m_pListSection) > oLock( m_pListSection );
	while ( ! m_pList.empty() )
	{
		oLock.unlock();
		m_pList.front()->Close();
		oLock.lock();
	}
}

//////////////////////////////////////////////////////////////////////
// CBTClients accept new connections

bool CBTClients::OnAccept(CConnection* pConnection)
{
	if ( ! Network.IsConnected() || ( Settings.Connection.RequireForTransfers && ! Settings.BitTorrent.EnableToday ) )
	{
		return false;
	}

	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( pLock.try_lock_for( std::chrono::milliseconds(250) ) )
	{
		if ( CBTClient* pClient = new CBTClient() )
		{
			pClient->AttachTo( pConnection );
		}
	}

	return false;
}

//////////////////////////////////////////////////////////////////////
// CBTClients add and remove

void CBTClients::Add(CBTClient* pClient)
{
	std::lock_guard< decltype(m_pListSection) > oLock( m_pListSection );

	assert( std::find( m_pList.begin(), m_pList.end(), pClient ) == m_pList.end() );
	m_pList.push_front( pClient );
}

void CBTClients::Remove(CBTClient* pClient)
{
	std::lock_guard< decltype(m_pListSection) > oLock( m_pListSection );

	auto it = std::find( m_pList.begin(), m_pList.end(), pClient );
	assert( it != m_pList.end() );
	m_pList.erase( it );
}
