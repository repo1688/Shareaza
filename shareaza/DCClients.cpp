#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Connection.h"
#include "DCClient.h"
#include "DCClients.h"
#include "DCNeighbour.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "DownloadTransferDC.h"
#include "GProfile.h"
#include "Neighbours.h"
#include "Network.h"
#include "TRansfers.h"
#include "ShareazaURL.h"

CDCClients DCClients;

CDCClients::CDCClients()
{
}

CDCClients::~CDCClients()
{
	Clear();
}

void CDCClients::Clear()
{
	CRazaSingleLock oLock( &m_pSection, TRUE );

	while ( ! m_pList.empty() )
	{
		CDCClient* pClient = m_pList.front();

		oLock.Unlock();

		pClient->Remove();
		
		oLock.Lock();
	}
}

void CDCClients::Add(CDCClient* pClient)
{
	CQuickLock oLock( m_pSection );

	if ( std::find( m_pList.begin(), m_pList.end(), pClient ) == m_pList.end() )
		m_pList.push_back( pClient );
}

void CDCClients::Remove(CDCClient* pClient)
{
	CQuickLock oLock( m_pSection );

	auto it = std::find( m_pList.begin(), m_pList.end(), pClient );
	if ( it != m_pList.end() )
		m_pList.erase( it );
}

int32_t CDCClients::GetCount() const
{
	CQuickLock oLock( m_pSection );

	return (int32_t)m_pList.size();
}

void CDCClients::OnRun()
{
	CRazaSingleLock oLock( &m_pSection, TRUE );

	for ( auto it = m_pList.begin() ; it != m_pList.end() ; ++it )
	{
		CDCClient* pClient = *it;

		if ( ! pClient->IsValid() )
		{
			oLock.Unlock();

			{
				CRazaSingleLock oTransfersLock( &Transfers.m_pSection, FALSE );
				if ( ! oTransfersLock.Lock( 250 ) )
					return;

				pClient->OnRun();
			}

			oLock.Lock();
		}
	}
}

std::wstring CDCClients::CreateNick(const wchar_t* szNick)
{
	std::wstring sNick = ( szNick && *szNick )? szNick : MyProfile.GetNick().c_str();

	// Replace bad symbols
	/* Replace */ for ( size_t rpos = 0; ( rpos = sNick.find(  L' ', rpos ) ) != std::wstring::npos; ) { sNick.replace( rpos, 1, 1, L'_' ); rpos += 1; };
	/* Replace */ for ( size_t rpos = 0; ( rpos = sNick.find(  L'|', rpos ) ) != std::wstring::npos; ) { sNick.replace( rpos, 1, 1, L'_' ); rpos += 1; };
	/* Replace */ for ( size_t rpos = 0; ( rpos = sNick.find(  L'&', rpos ) ) != std::wstring::npos; ) { sNick.replace( rpos, 1, 1, L'_' ); rpos += 1; };
	/* Replace */ for ( size_t rpos = 0; ( rpos = sNick.find(  L'$', rpos ) ) != std::wstring::npos; ) { sNick.replace( rpos, 1, 1, L'_' ); rpos += 1; };

	// Generate nick if not set yet
	if ( sNick.empty() )
		sNick = std::wstring( CLIENT_NAME_T ) + std::format( L"{:04}", GetRandomNum( 0u, 9999u ) );

	// Minimum length is 2
	while ( sNick.length() < 2 ) sNick += L"_";

	// Maximum length is 32
	return sNick.substr( 0,  32  );
}

CDCClient* CDCClients::GetClient(const std::wstring& sNick) const
{
	ASSUME_LOCK( m_pSection );

	if ( sNick.empty() )
		return NULL;

	Hashes::Guid oGUID;
	CDCClients::CreateGUID( sNick, oGUID );

	for ( auto it = m_pList.begin() ; it != m_pList.end() ; ++it )
	{
		CDCClient* pClient = *it;

		if ( validAndEqual( pClient->m_oGUID, oGUID ) )
		{
			return pClient;
		}
	}
	return NULL;
}

CDCNeighbour* CDCClients::GetHub(const std::wstring& /*sNick*/) const
{
	ASSUME_LOCK( Network.m_pSection );

	// 聊天/用户列表功能已移除：无法按昵称匹配 Hub，返回第一个 DC Hub。
	for ( POSITION pos = Neighbours.GetIterator(); pos; )
	{
		CNeighbour* pNeighbour = Neighbours.GetNext( pos );

		if ( pNeighbour->m_nProtocol == PROTOCOL_DC )
		{
			return static_cast< CDCNeighbour*>( pNeighbour );
		}
	}
	return NULL;
}

void CDCClients::CreateGUID(const std::wstring& sNick, Hashes::Guid& oGUID)
{
	CMD5 pMD5;
	pMD5.Add( sNick.c_str(), sNick.length() * sizeof( wchar_t ) );
	pMD5.Finish();
	pMD5.GetHash( &oGUID[ 0 ] );
	oGUID.validate();
}

BOOL CDCClients::ConnectTo(const IN_ADDR* pAddress, uint16_t nPort, CDCNeighbour* pHub, const std::wstring& sRemoteNick)
{
	CRazaSingleLock oDCLock( &m_pSection, FALSE );
	if ( ! oDCLock.Lock( 250 ) )
		// DC++ core overload
		return FALSE;

	// Try existing client first
	if ( CDCClient* pClient = GetClient( sRemoteNick ) )
	{
		if ( pClient->IsValid() )
			// Already connected
			return TRUE;

		return pClient->ConnectTo( pAddress, nPort );
	}

	// Create new one
	if ( CDCClient* pClient = new CDCClient( &pHub->m_pHost.sin_addr, ntohs( pHub->m_pHost.sin_port ), pHub->m_sNick.c_str(), sRemoteNick.c_str() ) )
	{
		return pClient->ConnectTo( pAddress, nPort );
	}

	return FALSE;
}

BOOL CDCClients::Connect(const IN_ADDR* pHubAddress, uint16_t nHubPort, const std::wstring& sRemoteNick, BOOL& bSuccess)
{
	bSuccess = FALSE;

	if ( pHubAddress->s_addr == INADDR_ANY || nHubPort == 0 || sRemoteNick.empty() )
		return FALSE;

	CRazaSingleLock oNetLock( &Network.m_pSection, FALSE );
	if ( ! oNetLock.Lock( 250 ) )
		// Network core overload
		return FALSE;

	CRazaSingleLock oDCLock( &m_pSection, FALSE );
	if ( ! oDCLock.Lock( 250 ) )
		// DC++ core overload
		return FALSE;

	// Check existing clients
	CDCClient* pClient = GetClient( sRemoteNick );
	if ( pClient && pClient->IsValid() )
	{
		// Check if client can process new transfer requests
		if ( pClient->IsIdle() )
		{
			// Lets start new download using this already connected client
			pClient->OnPush();
		}
		return TRUE;
	}

	if ( ! pClient )
		pClient = new CDCClient( pHubAddress, nHubPort, NULL, sRemoteNick.c_str() );
	if ( ! pClient )
		// Out of memory
		return FALSE;

	bSuccess = pClient->Connect();

	return TRUE;
}

BOOL CDCClients::OnAccept(CConnection* pConnection)
{
	if ( ! Network.IsConnected() || ( Settings.Connection.RequireForTransfers && ! Settings.DC.EnableToday ) )
	{
		wprintf( L"Refusing %s client link from %s because network is disabled.\n", protocolNames[ PROTOCOL_DC ], pConnection->m_sAddress.c_str() );
		return FALSE;
	}

	CRazaSingleLock oTransfersLock( &Transfers.m_pSection );
	if ( oTransfersLock.Lock( 250 ) )
	{
		CRazaSingleLock oDCLock( &m_pSection );
		if ( oDCLock.Lock( 250 ) )
		{
			if ( CDCClient* pClient = new CDCClient() )
			{
				pClient->AttachTo( pConnection );
			}
		}
		else
			wprintf( L"Rejecting %s connection from %s, network core overloaded.\n", protocolNames[ PROTOCOL_DC ], pConnection->m_sAddress.c_str() );
	}
	else
		wprintf( L"Rejecting %s connection from %s, network core overloaded.\n", protocolNames[ PROTOCOL_DC ], pConnection->m_sAddress.c_str() );

	return FALSE;
}

BOOL CDCClients::Merge(CDCClient* pClient)
{
	CQuickLock oLock( m_pSection );

	for ( auto it = m_pList.begin() ; it != m_pList.end() ; ++it )
	{
		CDCClient* pOther = *it;

		if ( pOther != pClient && validAndEqual( pOther->m_oGUID, pClient->m_oGUID ) )
		{
			pClient->Merge( pOther );
			return TRUE;
		}
	}

	return FALSE;
}

std::string CDCClients::MakeKey(const std::string& aLock)
{
	if ( aLock.size() < 3 )
		return std::string();

	std::unique_ptr< uint8_t[] > temp( new uint8_t[ aLock.size() ] );
	size_t extra = 0;
	uint8_t v1 = (uint8_t)( (uint8_t)aLock[ 0 ] ^ 5 );
	v1 = (uint8_t)( ( ( v1 >> 4 ) | ( v1 << 4 ) ) & 0xff );
	temp[ 0 ] = v1;
	for ( size_t i = 1; i < aLock.size(); i++ )
	{
		v1 = (uint8_t)( (uint8_t)aLock[ i ] ^ (uint8_t)aLock[ i - 1 ] );
		v1 = (uint8_t)( ( ( v1 >> 4 ) | ( v1 << 4 ) ) & 0xff );
		temp[ i ] = v1;
		if ( IsExtra( temp[ i ] ) )
			extra++;
	}
	temp[ 0 ] = (uint8_t)( temp[ 0 ] ^ temp[ aLock.size() - 1 ] );
	if ( IsExtra( temp[ 0 ] ) )
		extra++;

	return KeySubst( &temp[ 0 ], aLock.size(), extra );
}

std::string CDCClients::KeySubst(const uint8_t* aKey, size_t len, size_t n)
{
	std::unique_ptr< uint8_t[] > temp( new uint8_t[ len + n * 9 ] );
	size_t j = 0;	
	for ( size_t i = 0; i < len; i++ )
	{
		if ( IsExtra( aKey[ i ] ) )
		{
			temp[ j++ ] = '/'; temp[ j++ ] = '%'; temp[ j++ ] = 'D';
			temp[ j++ ] = 'C'; temp[ j++ ] = 'N';
			switch ( aKey[ i ] )
			{
			case 0:   temp[ j++ ] = '0'; temp[ j++ ] = '0'; temp[ j++ ] = '0'; break;
			case 5:   temp[ j++ ] = '0'; temp[ j++ ] = '0'; temp[ j++ ] = '5'; break;
			case 36:  temp[ j++ ] = '0'; temp[ j++ ] = '3'; temp[ j++ ] = '6'; break;
			case 96:  temp[ j++ ] = '0'; temp[ j++ ] = '9'; temp[ j++ ] = '6'; break;
			case 124: temp[ j++ ] = '1'; temp[ j++ ] = '2'; temp[ j++ ] = '4'; break;
			case 126: temp[ j++ ] = '1'; temp[ j++ ] = '2'; temp[ j++ ] = '6'; break;
			}
			temp[ j++ ] = '%'; temp[ j++ ] = '/';
		}
		else
			temp[ j++ ] = aKey[ i ];
	}
	return std::string( (const char*)&temp[ 0 ], j );
}

BOOL CDCClients::IsExtra(uint8_t b)
{
	return ( b == 0 || b == 5 || b == 124 || b == 96 || b == 126 || b == 36 );
}
