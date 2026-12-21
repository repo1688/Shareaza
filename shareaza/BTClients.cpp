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
	CRazaSingleLock oLock( &m_pListSection, TRUE );
	while ( ! m_pList.empty() )
	{
		oLock.Unlock();
		m_pList.front()->Close();
		oLock.Lock();
	}
}

//////////////////////////////////////////////////////////////////////
// CBTClients accept new connections

BOOL CBTClients::OnAccept(CConnection* pConnection)
{
	if ( ! Network.IsConnected() || ( Settings.Connection.RequireForTransfers && ! Settings.BitTorrent.EnableToday ) )
	{
		wprintf( L"BitTorrent coupling with %s was dropped.\n", pConnection->m_sAddress.c_str() );
		return FALSE;
	}

	CRazaSingleLock pLock( &Transfers.m_pSection );
	if ( pLock.Lock( 250 ) )
	{
		if ( CBTClient* pClient = new CBTClient() )
		{
			pClient->AttachTo( pConnection );
		}
	}
	else
		wprintf( L"Rejecting %s connection from %s, network core overloaded.\n", protocolNames[ PROTOCOL_BT ], pConnection->m_sAddress.c_str() );

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CBTClients add and remove

void CBTClients::Add(CBTClient* pClient)
{
	CQuickLock oLock( m_pListSection );

	assert( std::find( m_pList.begin(), m_pList.end(), pClient ) == m_pList.end() );
	m_pList.push_front( pClient );
}

void CBTClients::Remove(CBTClient* pClient)
{
	CQuickLock oLock( m_pListSection );

	auto it = std::find( m_pList.begin(), m_pList.end(), pClient );
	assert( it != m_pList.end() );
	m_pList.erase( it );
}
