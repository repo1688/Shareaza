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
	
	m_bPushOnly	= pHit->m_bPush == TRI_TRUE ? true : false;
	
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
		m_bClientExtended = true;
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
	
	if ( ( m_bPushOnly = CEDPacket::IsLowID( nClientID ) ) != false )
	{
		m_sURL = std::format( L"ed2kftp://{}@{}:{}/{}/{}/",
			nClientID,
			WideFromAscii( inet_ntoa( (in_addr&)nServerIP ) ).c_str(),  nServerPort,
            m_pDownload->m_oED2K.toString().c_str(),  m_pDownload->m_nSize  );
	}
	else
	{
		m_sURL = std::format( L"ed2kftp://{}:{}/{}/{}/",
			WideFromAscii( inet_ntoa( (in_addr&)nClientID ) ).c_str(),  nClientPort,
            m_pDownload->m_oED2K.toString().c_str(),  m_pDownload->m_nSize  );
	}

	m_bED2K		= true;
	m_oGUID		= oGUID;
	m_sServer	= protocolNames[ PROTOCOL_ED2K ];

	ResolveURL();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from BitTorrent

CDownloadSource::CDownloadSource(const CDownload* pDownload,
	const Hashes::BtGuid& oGUID, const in_addr* pAddress, uint16_t nPort)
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

	m_bBTH		= true;
	m_oGUID		= transformGuid( oGUID );
	m_sServer	= protocolNames[ PROTOCOL_BT ];

	ResolveURL();
}

CDownloadSource::CDownloadSource(const CDownload* pDownload,
	const Hashes::BtGuid& oGUID, const in6_addr* pAddress, uint16_t nPort)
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

	m_bBTH		= true;
	m_oGUID		= transformGuid( oGUID );
	m_sServer	= protocolNames[ PROTOCOL_BT ];

	ResolveURL();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource construction from URL

CDownloadSource::CDownloadSource(const CDownload* pDownload, const wchar_t* pszURL,
	bool bHashAuth, const std::chrono::system_clock::time_point* pLastSeen, int32_t nRedirectionCount, bool bPartialSame)
	: m_oAvailable		( pDownload->m_nSize )
	, m_oPastFragments	( pDownload->m_nSize )
{
	Construct( pDownload );

	assert( pszURL != nullptr );

	m_sURL			= pszURL;
	m_bHashAuth		= bHashAuth;
	m_bPartialSame	= bPartialSame;

	if ( pLastSeen )
	{
		const auto tNow = m_tLastSeen + std::chrono::seconds( 1 );
		if ( *pLastSeen <= tNow )
			m_tLastSeen = *pLastSeen;
	}

	m_nRedirectionCount = nRedirectionCount;

	ResolveURL();
}

void CDownloadSource::Construct(const CDownload* pDownload)
{
	assert( pDownload != nullptr );

	m_pTransfer				= nullptr;
	m_pDownload				= const_cast< CDownload* >( pDownload );
	m_bSelected				= false;
	m_nProtocol				= PROTOCOL_NULL;
	m_pAddress.s_addr		= 0;
	RazaSetAddrUnspecified( &m_pAddressIPv6 );
	m_nPort					= 0;
	m_pServerAddress.s_addr	= 0;
	m_nServerPort			= 0;
	m_nIndex				= 0;
	m_bHashAuth				= false;
	m_bSHA1					= false;
	m_bTiger				= false;
	m_bED2K					= false;
	m_bBTH					= false;
	m_bMD5					= false;
	m_bPartialSame			= false;
	m_nSpeed				= 0;
	m_bPushOnly				= false;
	m_bCloseConn			= false;
	m_bReadContent			= false;
	m_tLastSeen = std::chrono::system_clock::now();
	m_nGnutella				= 0;
	m_bClientExtended		= false;
	m_nSortOrder			= 0xFFFFFFFF;
	m_tAttempt				= 0;
	m_tLastQuery			= 0;
	m_bKeep					= false;
	m_bPreConnect			= false;
	m_nFailures				= 0;
	m_nBusyCount			= 0;
	m_nRedirectionCount		= 0;
	m_bMetaIgnore			= false;
}

CDownloadSource::~CDownloadSource()
{
	assert( m_pTransfer == nullptr );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource URL resolver

bool CDownloadSource::ResolveURL()
{
	CShareazaURL pURL;
	
	if ( ! pURL.Parse( m_sURL.c_str() ) )
	{
		return false;
	}
	
	m_bSHA1		|= static_cast< bool >( bool( pURL.m_oSHA1 ) );
	m_bTiger	|= static_cast< bool >( bool( pURL.m_oTiger ) );
	m_bED2K		|= static_cast< bool >( bool( pURL.m_oED2K ) );
	m_bBTH		|= static_cast< bool >( bool( pURL.m_oBTH ) );
	m_bMD5		|= static_cast< bool >( bool( pURL.m_oMD5 ) );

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
			m_bPushOnly		= true;
		break;

	case PROTOCOL_DC:
		m_pServerAddress	= pURL.m_pServerAddress;
		m_nServerPort		= pURL.m_nServerPort;
		m_sNick				= pURL.m_sLogin;
		m_bPushOnly			= true;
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

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource serialize

//////////////////////////////////////////////////////////////////////
// CDownloadSource create transfer

CDownloadTransfer* CDownloadSource::CreateTransfer(void * pParam)
{
	assert( m_pTransfer == nullptr );
	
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
		return ( m_pTransfer = new CDownloadTransferFTP( this, true ) );
	case PROTOCOL_BT:
		return ( m_pTransfer = new CDownloadTransferBT( this, (CBTClient*)pParam ) );
	case PROTOCOL_DC:
		return ( m_pTransfer = new CDownloadTransferDC( this, (CDCClient*)pParam ) );
	default:
		return nullptr;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource check

bool CDownloadSource::CanInitiate(bool bNetwork, bool bEstablished, bool bFirstAttempt)
{
	if ( !Network.IsConnected() ) return false;

	if ( Settings.Connection.RequireForTransfers )
	{
		switch ( m_nProtocol )
		{
		case PROTOCOL_G1:
			if ( ! Settings.Gnutella1.EnableToday ) return false;
			break;
		case PROTOCOL_G2:
			if ( ! Settings.Gnutella2.EnableToday ) return false;
			break;
		case PROTOCOL_ED2K:
			if ( ! Settings.eDonkey.EnableToday || ! bNetwork ) return false;
			break;
		case PROTOCOL_HTTP:
		case PROTOCOL_SSL:
			switch( m_nGnutella )
			{
			case 0:
				// Pure HTTP source
				if ( ! bNetwork ) return false;
				break;
			case 1:
				// Pure G1 source
				if ( ! Settings.Gnutella1.EnableToday ) return false;
				break;
			case 2:
				// Pure G2 source
				if ( ! Settings.Gnutella2.EnableToday ) return false;
				break;
			case 3:
				// Mixed G1/G2 source
				if ( ! Settings.Gnutella1.EnableToday &&
					 ! Settings.Gnutella2.EnableToday ) return false;
				break;
			}
			break;
		case PROTOCOL_FTP:
		case PROTOCOL_FTPS:
			if ( ! bNetwork ) return false;
			break;
		case PROTOCOL_BT:
			if ( ! Settings.BitTorrent.EnableToday || ! bNetwork ) return false;
			break;
		case PROTOCOL_DC:
			if ( ! Settings.DC.EnableToday || ! bNetwork ) return false;
			break;
		default:
			return false;
		}
	}

	if ( ! m_bPreConnect && ! bEstablished && m_pDownload->LookupFailedSource( m_sURL.c_str() ) != nullptr )
	{
		// Don't try to connect to sources which we determined were bad
		// We will check them later after 2 hours cleanup
		Close();

		if ( Settings.Downloads.NeverDrop )
		{
			m_bKeep = true;
			m_tAttempt = CalcFailureDelay();

			m_pDownload->SetModified();
		}
		else
			Remove( true, true );

		return false;
	}

	if ( ! m_bPreConnect && ( Settings.Connection.IgnoreOwnIP ) && Network.IsSelfIP( m_pAddress ) )
		return false;

	return bEstablished || Downloads.AllowMoreTransfers( (in_addr*)&m_pAddress, bFirstAttempt );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource remove

void CDownloadSource::Remove(bool bCloseTransfer, bool bBan, uint32_t nRetryAfter)
{
	if ( m_pTransfer != nullptr )
	{
		if ( bCloseTransfer )
		{
			Close( nRetryAfter );
			assert( m_pTransfer == nullptr );
		}
		else
		{
			// Transfer already closed
			assert( m_pTransfer->GetSource() == nullptr );
			m_pTransfer = nullptr;
		}
	}
	
	m_pDownload->RemoveSource( this, m_pDownload->IsSeeding() ? false : bBan );

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource failure handler

void CDownloadSource::OnFailure(bool bNondestructive, uint32_t nRetryAfter)
{
	if ( m_pTransfer != nullptr )
	{
		// Transfer already closed
		assert( m_pTransfer->GetSource() == nullptr );
		m_pTransfer = nullptr;
	}

	if ( m_bPreConnect )
	{
		// Keep configured endpoints alive and retry with a bounded backoff
		m_nFailures = std::min( m_nFailures + 1, 3u );
		m_tAttempt = std::max< uint64_t >( m_tAttempt, uv_hrtime() + 5000ull * 1000000ull );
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
			m_bKeep = true;
			m_tAttempt = CalcFailureDelay();
			m_pDownload->SetModified();
		}
		else
			Remove( true, true );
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
	if ( m_pTransfer != nullptr )
	{
		// Transfer already closed
		assert( m_pTransfer->GetSource() == nullptr );
		m_pTransfer = nullptr;
	}

	m_tAttempt = 0;	
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource status

void CDownloadSource::SetValid()
{
	m_bReadContent = true;
	m_nFailures = 0;
	m_bKeep = false;
	m_pDownload->SetModified();
}

void CDownloadSource::SetLastSeen()
{
	m_tLastSeen = std::chrono::system_clock::now();
	m_bKeep = false;
	m_pDownload->SetModified();
}

void CDownloadSource::SetGnutella(int32_t nGnutella)
{
	m_nGnutella |= nGnutella;
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource hash check and learn

bool CDownloadSource::CheckHash(const Hashes::Sha1Hash& oSHA1)
{
	if ( m_pDownload->m_oSHA1 && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oSHA1, oSHA1 ) ) return false;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return true;
		
		m_pDownload->m_oSHA1 = oSHA1;
	}
	
	m_bSHA1 = true;
	m_pDownload->SetModified();
	
	return true;
}

bool CDownloadSource::CheckHash(const Hashes::TigerHash& oTiger)
{
    if ( m_pDownload->m_oTiger && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oTiger, oTiger ) ) return false;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return true;
		
		m_pDownload->m_oTiger = oTiger;
	}
	
	m_bTiger = true;
	m_pDownload->SetModified();
	
	return true;
}

bool CDownloadSource::CheckHash(const Hashes::Ed2kHash& oED2K)
{
    if ( m_pDownload->m_oED2K && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oED2K, oED2K ) ) return false;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return true;
		
		m_pDownload->m_oED2K = oED2K;
	}
	
	m_bED2K = true;
	m_pDownload->SetModified();
	
	return true;
}

bool CDownloadSource::CheckHash(const Hashes::BtHash& oBTH)
{
	if ( m_pDownload->m_oBTH && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oBTH, oBTH ) ) return false;
	}
	else
	{
		if ( m_pDownload->IsTorrent() ) return true;

		m_pDownload->m_oBTH = oBTH;
	}

	m_bBTH = true;
	m_pDownload->SetModified();

	return true;
}

bool CDownloadSource::CheckHash(const Hashes::Md5Hash& oMD5)
{
	if ( m_pDownload->m_oMD5 && ! m_bHashAuth )
	{
		if ( validAndUnequal( m_pDownload->m_oMD5, oMD5 ) ) return false;
	}
	else
	{
		if ( m_pDownload->IsTorrent() && ! m_pDownload->IsSingleFileTorrent() ) return true;

		m_pDownload->m_oMD5 = oMD5;
	}

	m_bMD5 = true;
	m_pDownload->SetModified();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource push request

bool CDownloadSource::PushRequest()
{
	bool bSuccess;

	switch ( m_nProtocol )
	{
	case PROTOCOL_BT:
		return false;

	case PROTOCOL_DC:
		if ( DCClients.Connect( &m_pServerAddress, m_nServerPort, m_sNick, bSuccess ) )
		{
			if ( bSuccess )
			{
				m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			}
			else
			{
				m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.RetryDelay * 1000000ull;
			}
			return true;
		}
		break;

	case PROTOCOL_ED2K:
		if ( m_nServerPort == 0 )
			return false;
		if ( EDClients.IsFull() )
			return true;
		if ( CEDClient* pClient = EDClients.Connect( m_pAddress.s_addr, m_nPort,
			&m_pServerAddress, m_nServerPort, m_oGUID ) )
		{
			if ( pClient->m_bConnected )
			{
				pClient->SeekNewDownload();
				return true;
			}
		}
		if ( Neighbours.PushDonkey( m_pAddress.s_addr, m_pServerAddress, m_nServerPort ) )
		{
			m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			return true;
		}
		break;

	default:
		if ( ! m_oGUID )
			return false;
		if ( Network.SendPush( m_oGUID, m_nIndex ) )
		{
			std::wstring strAddr = WideFromAscii( inet_ntoa( m_pAddress ) );
			for ( wchar_t& ch : strAddr ) ch = (wchar_t)RazaToUpper16( ch );
			std::wstring strGUID = m_oGUID.toString< Hashes::base16Encoding >();
			for ( wchar_t& ch : strGUID ) ch = (wchar_t)RazaToUpper16( ch );
			m_tAttempt = uv_hrtime() + (uint64_t)Settings.Downloads.PushTimeout * 1000000ull;
			return true;
		}
	}
	
	return false;
}

bool CDownloadSource::CheckPush(const Hashes::Guid& oClientID)
{
	return ( m_nProtocol == PROTOCOL_HTTP || m_nProtocol == PROTOCOL_SSL || m_nProtocol == PROTOCOL_DC ) &&
		validAndEqual( m_oGUID, oClientID );
}

bool CDownloadSource::CheckDonkey(const CEDClient* pClient)
{
	if ( m_nProtocol != PROTOCOL_ED2K ) return false;
	
	if ( m_oGUID && pClient->m_oGUID ) return m_oGUID == pClient->m_oGUID;
	
	if ( m_bPushOnly )
	{
		return	m_pServerAddress.s_addr == pClient->m_pServer.sin_addr.s_addr &&
				m_pAddress.s_addr == pClient->m_nClientID;
	}
	else
	{
		return m_pAddress.s_addr == pClient->m_pHost.sin_addr.s_addr;
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource past fragments

void CDownloadSource::AddFragment(uint64_t nOffset, uint64_t nLength, bool /*bMerge*/)
{
	m_bReadContent = true;
	m_oPastFragments.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
	m_pDownload->SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource available ranges

void CDownloadSource::SetAvailableRanges(const wchar_t* pszRanges)
{
    m_oAvailable.clear();
	
	if ( ! pszRanges || ! *pszRanges ) return;
	if ( RazaStrNICmp( pszRanges, L"bytes", 5 ) ) return;
	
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
		
		uint64_t nFirst = 0, nLast = 0;
		
		// 0 - 0 has special meaning
		if ( RazaScanU64Pair( strRange.c_str(), L'-', &nFirst, &nLast ) && nLast > nFirst )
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

bool CDownloadSource::HasUsefulRanges() const
{
	if ( m_oAvailable.empty() )
    {
        return m_pDownload->IsRangeUseful( 0, m_pDownload->m_nSize );
    }
    return m_pDownload->AreRangesUseful( m_oAvailable );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource range intersection

bool CDownloadSource::TouchedRange(uint64_t nOffset, uint64_t nLength) const
{
	if ( m_pTransfer != nullptr && m_pTransfer->m_nState == dtsDownloading )
	{
		if ( m_pTransfer->m_nOffset + m_pTransfer->m_nLength > nOffset &&
			 m_pTransfer->m_nOffset < nOffset + nLength )
		{
			return true;
		}
	}
	
	return m_oPastFragments.overlaps( Fragments::Fragment( nOffset, nOffset + nLength ) );
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource colour

void CDownloadSource::Close(uint32_t nRetryAfter)
{
	if ( m_pTransfer )
	{
		m_pTransfer->Close( TRI_TRUE, nRetryAfter );
		assert( m_pTransfer == nullptr );
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadSource XML persistence

static std::wstring FormatIPv4Address(const in_addr& addr)
{
	const uint8_t* pBytes = (const uint8_t*)&addr;
	std::wstring strValue;
	strValue = std::format( L"{}.{}.{}.{}",  pBytes[0],  pBytes[1],  pBytes[2],  pBytes[3]  );
	return strValue;
}

static void ParseIPv4Address(const std::wstring& strValue, in_addr& addr)
{
	uint32_t nA = 0, nB = 0, nC = 0, nD = 0;
	if ( std::swscanf( strValue.c_str(), L"%u.%u.%u.%u", &nA, &nB, &nC, &nD ) == 4 &&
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
	(pNode)->SetAttribute( "hashAuth", m_bHashAuth != false );
	(pNode)->SetAttribute( "sha1", m_bSHA1 != false );
	(pNode)->SetAttribute( "tiger", m_bTiger != false );
	(pNode)->SetAttribute( "ed2k", m_bED2K != false );
	(pNode)->SetAttribute( "bth", m_bBTH != false );
	(pNode)->SetAttribute( "md5", m_bMD5 != false );

	{ std::string strVal = Conv::Utf8( m_sServer ); if ( !strVal.empty() ) (pNode)->SetAttribute( "server", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sNick ); if ( !strVal.empty() ) (pNode)->SetAttribute( "nick", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sCountry ); if ( !strVal.empty() ) (pNode)->SetAttribute( "country", strVal.c_str() ); };
	{ std::string strVal = Conv::Utf8( m_sCountryName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "countryName", strVal.c_str() ); };
	(pNode)->SetAttribute( "speed", (uint32_t)m_nSpeed );
	(pNode)->SetAttribute( "pushOnly", m_bPushOnly != false );
	(pNode)->SetAttribute( "closeConn", m_bCloseConn != false );
	(pNode)->SetAttribute( "readContent", m_bReadContent != false );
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

	(pNode)->SetAttribute( "clientExtended", m_bClientExtended != false );
	(pNode)->SetAttribute( "metaIgnore", m_bMetaIgnore != false );
}

bool CDownloadSource::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == nullptr )
		return false;

	m_sURL = Conv::Wide( (pNode)->Attribute( "url" ) );
	m_nProtocol = (PROTOCOLID)(int32_t)(pNode)->IntAttribute( "protocol", 0 );
	{ const char* pszHash = (pNode)->Attribute( "guid" ); if ( pszHash && *pszHash ) (m_oGUID).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_nPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "port" );
	if ( m_nPort )
	{
		ParseIPv4Address( Conv::Wide( (pNode)->Attribute( "address" ) ), m_pAddress );
		m_pAddressIPv6 = in6_addr();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "address6" ) ), &m_pAddressIPv6 );
	}

	m_nServerPort = (uint16_t)(uint32_t)(pNode)->UnsignedAttribute( "serverPort" );
	if ( m_nServerPort )
	{
		ParseIPv4Address( Conv::Wide( (pNode)->Attribute( "serverAddress" ) ), m_pServerAddress );
		m_pIPv6ServerAddress = in6_addr();
		IPv6FromString( Conv::Wide( (pNode)->Attribute( "serverAddress6" ) ), &m_pIPv6ServerAddress );
	}

	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );
	m_nIndex = (uint32_t)(pNode)->UnsignedAttribute( "index" );
	m_bHashAuth = (pNode)->BoolAttribute( "hashAuth", false ) ? true : false;
	m_bSHA1 = (pNode)->BoolAttribute( "sha1", false ) ? true : false;
	m_bTiger = (pNode)->BoolAttribute( "tiger", false ) ? true : false;
	m_bED2K = (pNode)->BoolAttribute( "ed2k", false ) ? true : false;
	m_bBTH = (pNode)->BoolAttribute( "bth", false ) ? true : false;
	m_bMD5 = (pNode)->BoolAttribute( "md5", false ) ? true : false;

	m_sServer = Conv::Wide( (pNode)->Attribute( "server" ) );
	m_sNick = Conv::Wide( (pNode)->Attribute( "nick" ) );
	m_sCountry = Conv::Wide( (pNode)->Attribute( "country" ) );
	m_sCountryName = Conv::Wide( (pNode)->Attribute( "countryName" ) );
	m_nSpeed = (uint32_t)(pNode)->UnsignedAttribute( "speed" );
	m_bPushOnly = (pNode)->BoolAttribute( "pushOnly", false ) ? true : false;
	m_bCloseConn = (pNode)->BoolAttribute( "closeConn", false ) ? true : false;
	m_bReadContent = (pNode)->BoolAttribute( "readContent", false ) ? true : false;

	std::memset( &m_tLastSeen, 0,  sizeof( m_tLastSeen ) );
	Conv::IsoToFileTime( (pNode)->Attribute( "lastSeen" ), m_tLastSeen );

	if ( const tinyxml2::XMLElement* pPast = (pNode)->FirstChildElement( "pastFragments" ) )
	{
		for ( const tinyxml2::XMLElement* pRange = pPast->FirstChildElement( "range" ) ;
			pRange != nullptr ; pRange = pRange->NextSiblingElement( "range" ) )
		{
			uint64_t nBegin = (pRange)->Unsigned64Attribute( "begin" );
			uint64_t nLength = (pRange)->Unsigned64Attribute( "length" );
			if ( nLength == 0 || nBegin + nLength < nBegin )
				continue;

			m_oPastFragments.insert( m_oPastFragments.end(),
				Ranges::Range< uint64_t >( nBegin, nBegin + nLength ) );
		}
	}

	m_bClientExtended = (pNode)->BoolAttribute( "clientExtended", false ) ? true : false;
	m_bMetaIgnore = (pNode)->BoolAttribute( "metaIgnore", false ) ? true : false;

	return true;
}
