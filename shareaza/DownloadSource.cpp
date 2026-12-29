#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "DownloadSource.h"
#include "DownloadTransferBT.h"
#include "DownloadTransferDC.h"
#include "DownloadTransferED2K.h"
#include "DownloadTransferFTP.h"
#include "DownloadTransferHTTP.h"
#include "DownloadTransferHTTPS.h"
#include "Downloads.h"
#include "DCClient.h"
#include "DCClients.h"
#include "EDClient.h"
#include "EDClients.h"
#include "EDPacket.h"
#include "FragmentedFile.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHit.h"
#include "ShareazaURL.h"
#include "Transfers.h"
#include "VendorCache.h"
#include <tinyxml2.h>
#include "ValueConv.h"


//////////////////////////////////////////////////////////////////////
// CDownloadSource construction

CDownloadSource::CDownloadSource(const CDownload* pDownload)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from a query hit

CDownloadSource::CDownloadSource(const CDownload* pDownload, const CQueryHit* pHit)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );
	
	m_bPushOnly	= pHit->m_bPush == TRI_TRUE ? TRUE : FALSE;
	
	m_sURL		= pHit->m_sURL;
	m_pAddress	= pHit->m_pAddress;	// Not needed? , m_pAddress is set in ResolveURL() again
	m_nPort		= pHit->m_nPort;	// Not needed?
	m_nSpeed	= pHit->m_bMeasured == TRI_TRUE ? ( pHit->m_nSpeed * 128 ) : 0;
	m_sServer	= pHit->m_pVendor->m_sName;
	m_sName		= pHit->m_sName;
	m_sNick		= pHit->m_sNick;
	m_nIndex	= pHit->m_nIndex;
	m_bSHA1		= bool( pHit->m_oSHA1 );
	m_bTiger	= bool( pHit->m_oTiger );
	m_bED2K		= bool( pHit->m_oED2K );
	m_bBTH		= bool( pHit->m_oBTH );
	m_bMD5		= bool( pHit->m_oMD5 );
	
	if ( pHit->m_nProtocol == PROTOCOL_G1 || pHit->m_nProtocol == PROTOCOL_G2 )
	{
		m_oGUID = pHit->m_oClientID;
		m_bClientExtended = TRUE;
	}
	else if ( pHit->m_nProtocol == PROTOCOL_ED2K )
	{
		if ( ( m_sURL.substr( m_sURL.size() - std::min( size_t(  3  ), m_sURL.size() ) ) == L"/0/" ) && ( pDownload->m_nSize ) )
		{	//Add the size if it was missing.
			std::wstring strTemp =  m_sURL.substr( 0,  m_sURL.length() - 2  );
			m_sURL = std::format( L"{}{}/",  strTemp.c_str(),  pDownload->m_nSize  );
		}
	}

	ResolveURL();

	// If we got hit with BitTorrent hash
	if ( pHit->m_oBTH &&
	// ... and url now looks like btc://
		m_nProtocol == PROTOCOL_BT &&
	// ... but hit was received from G1/G2 search
		( pHit->m_nProtocol == PROTOCOL_G1 || pHit->m_nProtocol == PROTOCOL_G2 ) &&
	// ... and download is a single file torrent or isnt a torrent
		( pDownload->IsSingleFileTorrent() || ! pDownload->IsTorrent() ) )
	// ... then change (back) hit to G1/G2 protocol
	{
		m_nProtocol = pHit->m_nProtocol;
		m_sURL = pHit->GetURL( m_pAddress, m_nPort );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from eDonkey source transfer

CDownloadSource::CDownloadSource(const CDownload* pDownload, uint32_t nClientID,
	uint16_t nClientPort, uint32_t nServerIP, uint16_t nServerPort, const Hashes::Guid& oGUID)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );
	
	if ( ( m_bPushOnly = CEDPacket::IsLowID( nClientID ) ) != FALSE )
	{
		m_sURL = std::format( L"ed2kftp://{}@{}:{}/{}/{}/",
			nClientID,
			WideFromAscii( inet_ntoa( (IN_ADDR&)nServerIP ) ).c_str(),  nServerPort,
            m_pDownload->m_oED2K.toString().c_str(),  m_pDownload->m_nSize  );
	}
	else
	{
		m_sURL = std::format( L"ed2kftp://{}:{}/{}/{}/",
			WideFromAscii( inet_ntoa( (IN_ADDR&)nClientID ) ).c_str(),  nClientPort,
            m_pDownload->m_oED2K.toString().c_str(),  m_pDownload->m_nSize  );
	}

	m_bED2K		= TRUE;
	m_oGUID		= oGUID;
	m_sServer	= protocolNames[ PROTOCOL_ED2K ];

	ResolveURL();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from BitTorrent

CDownloadSource::CDownloadSource(const CDownload* pDownload,
	const Hashes::BtGuid& oGUID, const IN_ADDR* pAddress, uint16_t nPort)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );

	if ( oGUID )
	{
		m_sURL = std::format( L"btc://{}:{}/{}/{}/", 
			WideFromAscii( inet_ntoa( *pAddress  ) ).c_str(),  nPort, 
            oGUID.toString().c_str(), 
			pDownload->m_oBTH.toString().c_str()  );
	}
	else
	{
		m_sURL = std::format( L"btc://{}:{}//{}/", 
			WideFromAscii( inet_ntoa( *pAddress  ) ).c_str(),  nPort, 
			pDownload->m_oBTH.toString().c_str()  );
	}

	m_bBTH		= TRUE;
	m_oGUID		= transformGuid( oGUID );
	m_sServer	= protocolNames[ PROTOCOL_BT ];

	ResolveURL();
}

CDownloadSource::CDownloadSource(const CDownload* pDownload,
	const Hashes::BtGuid& oGUID, const IN6_ADDR* pAddress, uint16_t nPort)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );

	if ( oGUID )
	{
		m_sURL = std::format( L"btc://{}:{}/{}/{}/", 
			IPv6ToString( pAddress ).c_str(),  nPort, 
            oGUID.toString().c_str(), 
			pDownload->m_oBTH.toString().c_str()  );
	}
	else
	{
		m_sURL = std::format( L"btc://{}:{}//{}/", 
			IPv6ToString( pAddress ).c_str(),  nPort, 
			pDownload->m_oBTH.toString().c_str()  );
	}

	m_bBTH		= TRUE;
	m_oGUID		= transformGuid( oGUID );
	m_sServer	= protocolNames[ PROTOCOL_BT ];

	ResolveURL();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from URL

CDownloadSource::CDownloadSource(const CDownload* pDownload, const wchar_t* pszURL,
	BOOL bHashAuth, FILETIME* pLastSeen, int32_t nRedirectionCount, BOOL bPartialSame)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );

	assert( pszURL != NULL );

	m_sURL			= pszURL;
	m_bHashAuth		= bHashAuth;
	m_bPartialSame	= bPartialSame;

	if ( pLastSeen )
	{
		FILETIME tNow = m_tLastSeen;
		(LONGLONG&)tNow += 10000000;
		if ( CompareFileTime( pLastSeen, &tNow ) <= 0 )
			m_tLastSeen = *pLastSeen;
	}

	m_nRedirectionCount = nRedirectionCount;

	ResolveURL();
}

void CDownloadSource::Construct(const CDownload* pDownload)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
	assert( pDownload != NULL );

	m_pTransfer				= NULL;
	m_pDownload				= const_cast< CDownload* >( pDownload );
	m_bSelected				= FALSE;
	m_nProtocol				= PROTOCOL_NULL;
	m_pAddress.s_addr		= 0;
	IN6_SET_ADDR_UNSPECIFIED( &m_pAddressIPv6 );
	m_nPort					= 0;
	m_pServerAddress.s_addr	= 0;
	m_nServerPort			= 0;
	m_nIndex				= 0;
	m_bHashAuth				= FALSE;
	m_bSHA1					= FALSE;
	m_bTiger				= FALSE;
	m_bED2K					= FALSE;
	m_bBTH					= FALSE;
	m_bMD5					= FALSE;
	m_bPartialSame			= FALSE;
	m_nSpeed				= 0;
	m_bPushOnly				= FALSE;
	m_bCloseConn			= FALSE;
	m_bReadContent			= FALSE;
	GetSystemTimeAsFileTime( &m_tLastSeen );
	m_nGnutella				= 0;
	m_bClientExtended		= FALSE;
	m_nSortOrder			= 0xFFFFFFFF;
	m_tAttempt				= 0;
	m_tLastQuery			= 0;
	m_bKeep					= FALSE;
	m_bPreConnect			= FALSE;
	m_nFailures				= 0;
	m_nBusyCount			= 0;
	m_nRedirectionCount		= 0;
	m_bMetaIgnore			= FALSE;
}

CDownloadSource::~CDownloadSource()
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
	assert( m_pTransfer == NULL );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource URL resolver

BOOL CDownloadSource::ResolveURL()
{
	CShareazaURL pURL;
	
	if ( ! pURL.Parse( m_sURL.c_str() ) )
	{
		wprintf( L"Unable to parse URL: %s\n", m_sURL.c_str() );
		return FALSE;
	}
	
	m_bSHA1		|= static_cast< BOOL >( bool( pURL.m_oSHA1 ) );
	m_bTiger	|= static_cast< BOOL >( bool( pURL.m_oTiger ) );
	m_bED2K		|= static_cast< BOOL >( bool( pURL.m_oED2K ) );
	m_bBTH		|= static_cast< BOOL >( bool( pURL.m_oBTH ) );
	m_bMD5		|= static_cast< BOOL >( bool( pURL.m_oMD5 ) );

	m_nProtocol	= pURL.m_nProtocol;
	m_pAddress	= pURL.m_pAddress;
	m_pAddressIPv6 = pURL.m_pAddressIPv6;
	m_nPort		= pURL.m_nPort;
	m_sName		= pURL.m_sName;
	
	switch ( m_nProtocol )
	{
	case PROTOCOL_ED2K:
		m_pServerAddress	= pURL.m_pServerAddress;
		m_nServerPort		= pURL.m_nServerPort;
		if ( m_nServerPort )
			m_bPushOnly		= TRUE;
		break;

	case PROTOCOL_DC:
		m_pServerAddress	= pURL.m_pServerAddress;
		m_nServerPort		= pURL.m_nServerPort;
		m_sNick				= pURL.m_sLogin;
		m_bPushOnly			= TRUE;
		CDCClients::CreateGUID( m_sNick, m_oGUID );
		break;

	case PROTOCOL_BT:
		if ( pURL.m_oBTC )
		{
			m_oGUID = transformGuid( pURL.m_oBTC );
		}
		break;

	default:
		;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource serialize


//////////////////////////////////////////////////////////////////////
// CDownloadSource create transfer

CDownloadTransfer* CDownloadSource::CreateTransfer(LPVOID pParam)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
	assert( m_pTransfer == NULL );
	
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		return ( m_pTransfer = new CDownloadTransferHTTP( this ) );
	case PROTOCOL_G2:
		return ( m_pTransfer = new CDownloadTransferHTTP( this ) );
	case PROTOCOL_ED2K:
		return ( m_pTransfer = new CDownloadTransferED2K( this ) );
	case PROTOCOL_HTTP:
		return ( m_pTransfer = new CDownloadTransferHTTP( this ) );
	case PROTOCOL_SSL:
		return ( m_pTransfer = new CDownloadTransferHTTPS(this));
	case PROTOCOL_FTP:
		return ( m_pTransfer = new CDownloadTransferFTP( this ) );
	case PROTOCOL_FTPS:
		return ( m_pTransfer = new CDownloadTransferFTP( this, TRUE ) );
	case PROTOCOL_BT:
		return ( m_pTransfer = new CDownloadTransferBT( this, (CBTClient*)pParam ) );
	case PROTOCOL_DC:
		return ( m_pTransfer = new CDownloadTransferDC( this, (CDCClient*)pParam ) );
	default:
		return NULL;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource check

BOOL CDownloadSource::CanInitiate(BOOL bNetwork, BOOL bEstablished, bool bFirstAttempt)
{
	if( !Network.IsConnected() ) return FALSE;

	if ( Settings.Connection.RequireForTransfers )
	{
		switch ( m_nProtocol )
		{
		case PROTOCOL_G1:
			if ( ! Settings.Gnutella1.EnableToday ) return FALSE;
			break;
		case PROTOCOL_G2:
			if ( ! Settings.Gnutella2.EnableToday ) return FALSE;
			break;
		case PROTOCOL_ED2K:
			if ( ! Settings.eDonkey.EnableToday || ! bNetwork ) return FALSE;
			break;
		case PROTOCOL_HTTP:
		case PROTOCOL_SSL:
			switch( m_nGnutella )
			{
			case 0:
				// Pure HTTP source
				if ( ! bNetwork ) return FALSE;
				break;
			case 1:
				// Pure G1 source
				if ( ! Settings.Gnutella1.EnableToday ) return FALSE;
				break;
			case 2:
				// Pure G2 source
				if ( ! Settings.Gnutella2.EnableToday ) return FALSE;
				break;
			case 3:
				// Mixed G1/G2 source
				if ( ! Settings.Gnutella1.EnableToday &&
					 ! Settings.Gnutella2.EnableToday ) return FALSE;
				break;
			}
			break;
		case PROTOCOL_FTP:
		case PROTOCOL_FTPS:
			if ( ! bNetwork ) return FALSE;
			break;
		case PROTOCOL_BT:
			if ( ! Settings.BitTorrent.EnableToday || ! bNetwork ) return FALSE;
			break;
		case PROTOCOL_DC:
			if ( ! Settings.DC.EnableToday || ! bNetwork ) return FALSE;
			break;
		default:
			return FALSE;
		}
	}

	if ( ! m_bPreConnect && ! bEstablished && m_pDownload->LookupFailedSource( m_sURL.c_str() ) != NULL )
	{
		// Don't try to connect to sources which we determined were bad
		// We will check them later after 2 hours cleanup
		Close();

		if ( Settings.Downloads.NeverDrop )
		{
			m_bKeep = TRUE;
			m_tAttempt = CalcFailureDelay();

			m_pDownload->SetModified();
		}
		else
			Remove( TRUE, TRUE );

		return FALSE;
	}

	if ( ! m_bPreConnect && ( Settings.Connection.IgnoreOwnIP ) && Network.IsSelfIP( m_pAddress ) ) 
		return FALSE;
	
	return bEstablished || Downloads.AllowMoreTransfers( (IN_ADDR*)&m_pAddress, bFirstAttempt );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource remove

void CDownloadSource::Remove(BOOL bCloseTransfer, BOOL bBan, uint32_t nRetryAfter)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_pTransfer != NULL )
	{
		if ( bCloseTransfer )
		{
			Close( nRetryAfter );
			assert( m_pTransfer == NULL );
		}
		else
		{
			// Transfer already closed
			assert( m_pTransfer->GetSource() == NULL );
			m_pTransfer = NULL;
		}
	}
	
	m_pDownload->RemoveSource( this, m_pDownload->IsSeeding() ? FALSE : bBan );

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource failure handler

void CDownloadSource::OnFailure(BOOL bNondestructive, uint32_t nRetryAfter)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_pTransfer != NULL )
	{
		// Transfer already closed
		assert( m_pTransfer->GetSource() == NULL );
		m_pTransfer = NULL;
	}

	if ( m_bPreConnect )
	{
		// Keep configured endpoints alive and retry with a bounded backoff
		m_nFailures = std::min( m_nFailures + 1, 3u );
		m_tAttempt = std::max( m_tAttempt, uv_hrtime() + 5000ull * 1000000ull );
		m_pDownload->SetModified();
		return;
	}

	if ( bNondestructive || ( ++m_nFailures < Settings.Downloads.MaxAllowedFailures ) )
	{
		m_tAttempt = std::max( m_tAttempt, CalcFailureDelay( nRetryAfter ) );
		m_pDownload->SetModified();
	}
	else
	{
		if ( Settings.Downloads.NeverDrop )
		{
			// Keep source
			m_bKeep = TRUE;
			m_tAttempt = CalcFailureDelay();
			m_pDownload->SetModified();
		}
		else
			Remove( TRUE, TRUE );
	}
}

uint64_t CDownloadSource::CalcFailureDelay(uint32_t nRetryAfter) const
{
	uint32_t nDelay;

	if ( nRetryAfter )
	{
		nDelay = nRetryAfter * 1000;
	}
	else if ( m_pDownload->IsPaused() )
	{
		nDelay = Settings.Downloads.ConnectThrottle;
	}
	else
	{
		uint32_t nDelayFactor = std::max( ( m_nBusyCount ? m_nBusyCount - 1 : 0 ), m_nFailures );
		nDelay = Settings.Downloads.RetryDelay * ( 1u << nDelayFactor );
		if ( nDelayFactor < 20 )
		{
			if ( nDelay > 3600000 )
				nDelay = 3600000;
		}
		else  // I think it is nasty to set 1 Day delay
		{
			if ( nDelay > 86400000 )
				nDelay = 86400000; 
		}
	}

	return (uint64_t)nDelay * 1000000ull + uv_hrtime();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource resume handler

void CDownloadSource::OnResume()
{
	m_tAttempt = 0;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource closed connection resume handler

void CDownloadSource::OnResumeClosed()
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_pTransfer != NULL )
	{
		// Transfer already closed
		assert( m_pTransfer->GetSource() == NULL );
		m_pTransfer = NULL;
	}

	m_tAttempt = 0;	
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource status

void CDownloadSource::SetValid()
{
	m_bReadContent = TRUE;
	m_nFailures = 0;
	m_bKeep = FALSE;
	m_pDownload->SetModified();
}

void CDownloadSource::SetLastSeen()
{
	SYSTEMTIME pTime;
	GetSystemTime( &pTime );
	SystemTimeToFileTime( &pTime, &m_tLastSeen );
	m_bKeep = FALSE;
	m_pDownload->SetModified();
}

void CDownloadSource::SetGnutella(int32_t nGnutella)
{
	m_nGnutella |= nGnutella;
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource hash check and learn

BOOL CDownloadSource::CheckHash(const Hashes::Sha1Hash& oSHA1)
{
	if ( m_pDownload->m_oSHA1 && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oSHA1, oSHA1 ) ) return FALSE;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return TRUE;
		
		m_pDownload->m_oSHA1 = oSHA1;
	}
	
	m_bSHA1 = TRUE;
	m_pDownload->SetModified();
	
	return TRUE;
}

BOOL CDownloadSource::CheckHash(const Hashes::TigerHash& oTiger)
{
    if ( m_pDownload->m_oTiger && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oTiger, oTiger ) ) return FALSE;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return TRUE;
		
		m_pDownload->m_oTiger = oTiger;
	}
	
	m_bTiger = TRUE;
	m_pDownload->SetModified();
	
	return TRUE;
}

BOOL CDownloadSource::CheckHash(const Hashes::Ed2kHash& oED2K)
{
    if ( m_pDownload->m_oED2K && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oED2K, oED2K ) ) return FALSE;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return TRUE;
		
		m_pDownload->m_oED2K = oED2K;
	}
	
	m_bED2K = TRUE;
	m_pDownload->SetModified();
	
	return TRUE;
}

BOOL CDownloadSource::CheckHash(const Hashes::BtHash& oBTH)
{
	if ( m_pDownload->m_oBTH && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oBTH, oBTH ) ) return FALSE;
	}
	else
	{
		if ( m_pDownload->IsTorrent() ) return TRUE;

		m_pDownload->m_oBTH = oBTH;
	}

	m_bBTH = TRUE;
	m_pDownload->SetModified();

	return TRUE;
}

BOOL CDownloadSource::CheckHash(const Hashes::Md5Hash& oMD5)
{
	if ( m_pDownload->m_oMD5 && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oMD5, oMD5 ) ) return FALSE;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return TRUE;

		m_pDownload->m_oMD5 = oMD5;
	}

	m_bMD5 = TRUE;
	m_pDownload->SetModified();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource push request

BOOL CDownloadSource::PushRequest()
{
	BOOL bSuccess;

	switch ( m_nProtocol )
	{
	case PROTOCOL_BT:
		return FALSE;

	case PROTOCOL_DC:
		if ( DCClients.Connect( &m_pServerAddress, m_nServerPort, m_sNick, bSuccess ) )
		{
			if ( bSuccess )
			{
				wprintf( L"Sending push request for download \"%s\"...\n", m_pDownload->m_sName.c_str() );
				m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			}
			else
			{
				m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.RetryDelay * 1000000ull;
			}
			return TRUE;
		}
		break;

	case PROTOCOL_ED2K:
		if ( m_nServerPort == 0 )
			return FALSE;
		if ( EDClients.IsFull() )
			return TRUE;
		if ( CEDClient* pClient = EDClients.Connect( m_pAddress.S_un.S_addr, m_nPort,
			&m_pServerAddress, m_nServerPort, m_oGUID ) )
		{
			if ( pClient->m_bConnected )
			{
				pClient->SeekNewDownload();
				return TRUE;
			}
		}
		if ( Neighbours.PushDonkey( m_pAddress.S_un.S_addr, m_pServerAddress, m_nServerPort ) )
		{
			wprintf( L"Sending push request for download \"%s\"...\n", m_pDownload->m_sName.c_str() );
			m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			return TRUE;
		}
		break;

	default:
		if ( ! m_oGUID )
			return FALSE;
		if ( Network.SendPush( m_oGUID, m_nIndex ) )
		{
			std::wstring strAddr = WideFromAscii( inet_ntoa( m_pAddress ) );
			for ( wchar_t& ch : strAddr ) ch = (wchar_t)towupper( ch );
			std::wstring strGUID = m_oGUID.toString< Hashes::base16Encoding >();
			for ( wchar_t& ch : strGUID ) ch = (wchar_t)towupper( ch );
			wprintf( L"Sending push request to %s %s...\n", strAddr.c_str(), strGUID.c_str() );
			wprintf( L"Sending push request for download \"%s\"...\n", m_pDownload->m_sName.c_str() );
			m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			return TRUE;
		}
	}
	
	return FALSE;
}

BOOL CDownloadSource::CheckPush(const Hashes::Guid& oClientID)
{
	return ( m_nProtocol == PROTOCOL_HTTP || m_nProtocol == PROTOCOL_SSL || m_nProtocol == PROTOCOL_DC ) &&
		validAndEqual( m_oGUID, oClientID );
}

BOOL CDownloadSource::CheckDonkey(const CEDClient* pClient)
{
	if ( m_nProtocol != PROTOCOL_ED2K ) return FALSE;
	
	if ( m_oGUID && pClient->m_oGUID ) return m_oGUID == pClient->m_oGUID;
	
	if ( m_bPushOnly )
	{
		return	m_pServerAddress.S_un.S_addr == pClient->m_pServer.sin_addr.S_un.S_addr &&
				m_pAddress.S_un.S_addr == pClient->m_nClientID;
	}
	else
	{
		return m_pAddress.S_un.S_addr == pClient->m_pHost.sin_addr.S_un.S_addr;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource past fragments

void CDownloadSource::AddFragment(QWORD nOffset, QWORD nLength, BOOL /*bMerge*/)
{
	m_bReadContent = TRUE;
	m_oPastFragments.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource available ranges

void CDownloadSource::SetAvailableRanges(const wchar_t* pszRanges)
{
    m_oAvailable.clear();
	
	if ( ! pszRanges || ! *pszRanges ) return;
	if ( _wcsnicmp( pszRanges, L"bytes", 5 ) ) return;
	
	std::wstring strRanges( pszRanges + 6 );
	
	for ( strRanges += ',' ; strRanges.length() ; )
	{
		std::wstring strRange;
		size_t nDelim = strRanges.find_first_of( L", \t" );
		if ( nDelim == std::wstring::npos )
			strRange = strRanges;
		else
			strRange = strRanges.substr( 0, nDelim );
		strRanges.erase( 0, std::min( size_t( strRange.length() + 1 ), strRanges.size() ) );
		
		strRange.erase( 0, strRange.find_first_not_of( L" \t\r\n" ) );
		strRange.erase( strRange.find_last_not_of( L" \t\r\n" ) + 1 );
		if ( strRange.find(  '-'  ) == std::wstring::npos ) continue;
		
		QWORD nFirst = 0, nLast = 0;
		
		// 0 - 0 has special meaning
		if ( swscanf_s( strRange.c_str(), L"%I64u-%I64u", &nFirst, &nLast ) == 2 && nLast > nFirst )
		{
            if( nFirst < m_oAvailable.limit() ) // Sanity check
            {
				// perhaps the file size we expect is incorrect or the source is erronous
				// in either case we make sure the range fits - so we chop off the end if necessary
				m_oAvailable.insert( Fragments::Fragment( nFirst, std::min( nLast + 1, m_oAvailable.limit() ) ) );
            }
		}
	}
	
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource range intersection test

BOOL CDownloadSource::HasUsefulRanges() const
{
	if ( m_oAvailable.empty() )
    {
        return m_pDownload->IsRangeUseful( 0, m_pDownload->m_nSize );
    }
    return m_pDownload->AreRangesUseful( m_oAvailable );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource range intersection

BOOL CDownloadSource::TouchedRange(QWORD nOffset, QWORD nLength) const
{
	if ( m_pTransfer != NULL && m_pTransfer->m_nState == dtsDownloading )
	{
		if ( m_pTransfer->m_nOffset + m_pTransfer->m_nLength > nOffset &&
			 m_pTransfer->m_nOffset < nOffset + nLength )
		{
			return TRUE;
		}
	}
	
	return m_oPastFragments.overlaps( Fragments::Fragment( nOffset, nOffset + nLength ) );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource colour


void CDownloadSource::Close(uint32_t nRetryAfter)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_pTransfer )
	{
		m_pTransfer->Close( TRI_TRUE, nRetryAfter );
		assert( m_pTransfer == NULL );
	}
}



//////////////////////////////////////////////////////////////////////
// CDownloadSource XML persistence

static std::wstring FormatIPv4Address(const IN_ADDR& addr)
{
	const uint8_t* pBytes = (const uint8_t*)&addr;
	std::wstring strValue;
	strValue = std::format( L"{}.{}.{}.{}",  pBytes[0],  pBytes[1],  pBytes[2],  pBytes[3]  );
	return strValue;
}

static void ParseIPv4Address(const std::wstring& strValue, IN_ADDR& addr)
{
	uint32_t nA = 0, nB = 0, nC = 0, nD = 0;
	if ( swscanf_s( strValue.c_str(), L"%u.%u.%u.%u", &nA, &nB, &nC, &nD ) == 4 &&
		nA < 256 && nB < 256 && nC < 256 && nD < 256 )
	{
		uint8_t* pBytes = (uint8_t*)&addr;
		pBytes[0] = (uint8_t)nA;
		pBytes[1] = (uint8_t)nB;
		pBytes[2] = (uint8_t)nC;
		pBytes[3] = (uint8_t)nD;
	}
	else
	{
		addr.s_addr = 0;
	}
}

void CDownloadSource::ToXML(tinyxml2::XMLElement* pNode) const
{
	{ std::string strVal = Conv::Utf8( m_sURL ); if ( !strVal.empty() ) (pNode)->SetAttribute( "url", strVal.c_str() ); };
	(pNode)->SetAttribute( "protocol", (int32_t)m_nProtocol );
	if ( m_oGUID ) (pNode)->SetAttribute( "guid", Conv::Utf8( (m_oGUID).toString< Hashes::base16Encoding >() ).c_str() );

	(pNode)->SetAttribute( "port", (uint32_t)m_nPort );
	if ( m_nPort )
	{
		{ std::string strVal = Conv::Utf8( FormatIPv4Address( m_pAddress ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address", strVal.c_str() ); };
		{ std::string strVal = Conv::Utf8( IPv6ToString( &m_pAddressIPv6, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "address6", strVal.c_str() ); };
	}

	(pNode)->SetAttribute( "serverPort", (uint32_t)m_nServerPort );
	if ( m_nServerPort )
	{
		{ std::string strVal = Conv::Utf8( FormatIPv4Address( m_pServerAddress ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "serverAddress", strVal.c_str() ); };
		{ std::string strVal = Conv::Utf8( IPv6ToString( &m_pIPv6ServerAddress, false ) ); if ( !strVal.empty() ) (pNode)->SetAttribute( "serverAddress6", strVal.c_str() ); };
	}

	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };
	(pNode)->SetAttribute( "index", (uint32_t)m_nIndex );
	(pNode)->SetAttribute( "hashAuth", m_bHashAuth != FALSE );
	(pNode)->SetAttribute( "sha1", m_bSHA1 != FALSE );
	(pNode)->SetAttribute( "tiger", m_bTiger != FALSE );
	(pNode)->SetAttribute( "ed2k", m_bED2K != FALSE );
	(pNode)->SetAttribute( "bth", m_bBTH != FALSE );
	(pNode)->SetAttribute( "md5", m_bMD5 != FALSE );

	{ std::string strVal = Conv::Utf8( m_sServer ); if ( !strVal.empty() ) (pNode)->SetAttribute( "server", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sNick ); if ( !strVal.empty() ) (pNode)->SetAttribute( "nick", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sCountry ); if ( !strVal.empty() ) (pNode)->SetAttribute( "country", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sCountryName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "countryName", strVal.c_str() ); };
	(pNode)->SetAttribute( "speed", (uint32_t)m_nSpeed );
	(pNode)->SetAttribute( "pushOnly", m_bPushOnly != FALSE );
	(pNode)->SetAttribute( "closeConn", m_bCloseConn != FALSE );
	(pNode)->SetAttribute( "readContent", m_bReadContent != FALSE );
	{ std::string strTime = Conv::FileTimeToIso( m_tLastSeen ); if ( !strTime.empty() ) (pNode)->SetAttribute( "lastSeen", strTime.c_str() ); };

	if ( ! m_oPastFragments.empty() )
	{
		tinyxml2::XMLElement* pPast = (pNode)->InsertNewChildElement( "pastFragments" );

		for ( auto i = m_oPastFragments.begin() ; i != m_oPastFragments.end() ; ++i )
		{
			tinyxml2::XMLElement* pRange = (pPast)->InsertNewChildElement( "range" );
			(pRange)->SetAttribute( "begin", (uint64_t)((uint64_t)(*i).begin()) );
			(pRange)->SetAttribute( "length", (uint64_t)((uint64_t)(*i).size()) );
		}
	}

	(pNode)->SetAttribute( "clientExtended", m_bClientExtended != FALSE );
	(pNode)->SetAttribute( "metaIgnore", m_bMetaIgnore != FALSE );
}

bool CDownloadSource::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL )
		return false;

	m_sURL = Conv::Wide( (pNode)->Attribute( "url" ) );
	m_nProtocol = (PROTOCOLID)(int32_t)(pNode)->IntAttribute( "protocol", 0 );
	{ const char* pszHash = (pNode)->Attribute( "guid" ); if ( pszHash && *pszHash ) (m_oGUID).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_nPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "port" );
	if ( m_nPort )
	{
		ParseIPv4Address( Conv::Wide( (pNode)->Attribute( "address" ) ), m_pAddress );
		m_pAddressIPv6 = IN6_ADDR();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "address6" ) ), &m_pAddressIPv6 );
	}

	m_nServerPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "serverPort" );
	if ( m_nServerPort )
	{
		ParseIPv4Address( Conv::Wide( (pNode)->Attribute( "serverAddress" ) ), m_pServerAddress );
		m_pIPv6ServerAddress = IN6_ADDR();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "serverAddress6" ) ), &m_pIPv6ServerAddress );
	}

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_nIndex = (uint32_t)(pNode)->UnsignedAttribute( "index" );
	m_bHashAuth = (pNode)->BoolAttribute( "hashAuth", false ) ? TRUE : FALSE;
	m_bSHA1 = (pNode)->BoolAttribute( "sha1", false ) ? TRUE : FALSE;
	m_bTiger = (pNode)->BoolAttribute( "tiger", false ) ? TRUE : FALSE;
	m_bED2K = (pNode)->BoolAttribute( "ed2k", false ) ? TRUE : FALSE;
	m_bBTH = (pNode)->BoolAttribute( "bth", false ) ? TRUE : FALSE;
	m_bMD5 = (pNode)->BoolAttribute( "md5", false ) ? TRUE : FALSE;

	m_sServer = Conv::Wide( (pNode)->Attribute( "server" ) );
	m_sNick = Conv::Wide( (pNode)->Attribute( "nick" ) );
	m_sCountry = Conv::Wide( (pNode)->Attribute( "country" ) );
	m_sCountryName = Conv::Wide( (pNode)->Attribute( "countryName" ) );
	m_nSpeed = (uint32_t)(pNode)->UnsignedAttribute( "speed" );
	m_bPushOnly = (pNode)->BoolAttribute( "pushOnly", false ) ? TRUE : FALSE;
	m_bCloseConn = (pNode)->BoolAttribute( "closeConn", false ) ? TRUE : FALSE;
	m_bReadContent = (pNode)->BoolAttribute( "readContent", false ) ? TRUE : FALSE;

	ZeroMemory( &m_tLastSeen, sizeof( m_tLastSeen ) );
	Conv::IsoToFileTime( (pNode)->Attribute( "lastSeen" ), m_tLastSeen );

	if ( const tinyxml2::XMLElement* pPast = (pNode)->FirstChildElement( "pastFragments" ) )
	{
		for ( const tinyxml2::XMLElement* pRange = pPast->FirstChildElement( "range" ) ;
			pRange != NULL ; pRange = pRange->NextSiblingElement( "range" ) )
		{
			uint64_t nBegin = (pRange)->Unsigned64Attribute( "begin" );
			uint64_t nLength = (pRange)->Unsigned64Attribute( "length" );
			if ( nLength == 0 || nBegin + nLength < nBegin )
				continue;

			m_oPastFragments.insert( m_oPastFragments.end(),
				Ranges::Range< uint64_t >( nBegin, nBegin + nLength ) );
		}
	}

	m_bClientExtended = (pNode)->BoolAttribute( "clientExtended", false ) ? TRUE : FALSE;
	m_bMetaIgnore = (pNode)->BoolAttribute( "metaIgnore", false ) ? TRUE : FALSE;

	return true;
}
