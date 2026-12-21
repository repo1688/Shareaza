#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Datagrams.h"
#include "Handshakes.h"
#include "Network.h"
#include "Transfers.h"
#include "Transfer.h"
#include "TransferFile.h"
#include "Downloads.h"
#include "Uploads.h"
#include "EDClients.h"
#include "DCClients.h"

CTransfers Transfers;


//////////////////////////////////////////////////////////////////////
// CTransfers construction

CTransfers::CTransfers() :
	m_nRunCookie( 0 )
{
}

CTransfers::~CTransfers()
{
}

//////////////////////////////////////////////////////////////////////
// CTransfers list tests

INT_PTR CTransfers::GetActiveCount() const
{
	return Downloads.GetCount( TRUE ) + Uploads.GetTransferCount();
}

BOOL CTransfers::IsConnectedTo(const IN_ADDR* pAddress) const
{
	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		if ( m_pList.GetNext( pos )->m_pHost.sin_addr.S_un.S_addr == pAddress->S_un.S_addr )
			return TRUE;
	}

	return FALSE;
}

BOOL CTransfers::IsConnectedTo(const IN6_ADDR* pAddress) const
{
	CRazaSingleLock pLock( &m_pSection );
	if ( ! pLock.Lock( 250 ) )
		return FALSE;

	for ( POSITION pos = m_pList.GetHeadPosition() ; pos ; )
	{
		if ( IN6_ADDR_EQUAL( &m_pList.GetNext( pos )->m_pHostIPv6.sin6_addr, pAddress ) )
			return TRUE;
	}

	return FALSE;
}
//////////////////////////////////////////////////////////////////////
// CTransfers thread start and stop

BOOL CTransfers::StartThread()
{
	if ( theApp.m_bClosing )
		return FALSE;

	return BeginThread( "Transfers" );
}

void CTransfers::StopThread()
{
	CloseThread();

	Downloads.m_nComplete	= 0;
	Downloads.m_nTotal		= 0;
	Downloads.m_nTransfers	= 0;
	Downloads.m_nBandwidth	= 0;
	Uploads.m_nCount		= 0;
	Uploads.m_nBandwidth	= 0;
}

//////////////////////////////////////////////////////////////////////
// CTransfers registration

void CTransfers::Add(CTransfer* pTransfer)
{
	CQuickLock oLock( m_pSection );

	assert( pTransfer->IsValid() );
	WSAEventSelect( pTransfer->m_hSocket, GetWakeupEvent(), FD_CONNECT|FD_READ|FD_WRITE|FD_CLOSE );

	assert( std::find( m_pList.begin(), m_pList.end(), pTransfer ) == m_pList.end() );
	m_pList.push_front( pTransfer );

	StartThread();
}

void CTransfers::Remove(CTransfer* pTransfer)
{
	CQuickLock oLock( m_pSection );

	if ( pTransfer->IsValid() )
		WSAEventSelect( pTransfer->m_hSocket, GetWakeupEvent(), 0 );

	if ( auto it = std::find( m_pList.begin(), m_pList.end(), pTransfer ); it != m_pList.end() )
		m_pList.erase( it );
}

//////////////////////////////////////////////////////////////////////
// CTransfers thread run

void CTransfers::OnRun()
{
	while ( IsThreadEnabled() )
	{
		Doze( Settings.General.MinTransfersRest );

		if ( ! theApp.m_bLive || ! Handshakes.IsValid() || ! Datagrams.IsValid() )
		{
			Sleep( 0 );
			continue;
		}

		EDClients.OnRun();

		if ( ! IsThreadEnabled() )
			break;

		DCClients.OnRun();

		if ( ! IsThreadEnabled() )
			break;

		OnRunTransfers();

		if ( ! IsThreadEnabled() )
			break;

		Downloads.OnRun();

		if ( ! IsThreadEnabled() )
			break;

		Uploads.OnRun();
		
		OnCheckExit();

		TransferFiles.CommitDeferred();
	}

	Downloads.m_nComplete	= 0;
	Downloads.m_nTotal		= 0;
	Downloads.m_nTransfers	= 0;
	Downloads.m_nBandwidth	= 0;
	Uploads.m_nCount		= 0;
	Uploads.m_nBandwidth	= 0;
}

void CTransfers::OnRunTransfers()
{
	// Quick check to avoid locking
	if ( m_pList.empty() )
		return;

	// Spend here no more than 250 ms at once
	uint32_t nBegin = GetTickCount();
	CRazaSingleLock oLock( &m_pSection, FALSE );
	if ( ! oLock.Lock( 250 ) )
		return;

	++m_nRunCookie;

	while ( ! m_pList.empty() && GetTickCount() - nBegin < 250 && m_pList.GetHead()->m_nRunCookie != m_nRunCookie )
	{
		CTransfer* pTransfer = m_pList.front();
		m_pList.pop_front();
		m_pList.push_back( pTransfer );
		pTransfer->m_nRunCookie = m_nRunCookie;
		pTransfer->DoRun();
	}
}

void CTransfers::OnCheckExit()
{
	// Quick check to avoid locking
	if ( m_pList.empty() )
	{
		CRazaSingleLock oLock( &m_pSection, FALSE );
		if ( oLock.Lock( 250 ) )
		{
			if ( m_pList.size() == 0 &&
				Downloads.GetCount() == 0 &&
				EDClients.GetCount() == 0 &&
				DCClients.GetCount() == 0 )
			{
				Exit();
			}
		}
	}

	if ( Settings.Live.AutoClose && GetActiveCount() == 0 )
	{
		Settings.Live.AutoClose = false;
		PostMainWndMessage( WM_CLOSE );
	}
}
