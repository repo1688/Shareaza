#pragma once

#include "FileFragments.hpp"
#include "DownloadTransfer.h"
#include "Download.h"
#include "Transfers.h"

class CQueryHit;
class CEDClient;

class CDownloadSource
{
public:
	CDownloadSource(const CDownload* pDownload);
	CDownloadSource(const CDownload* pDownload, const CQueryHit* pHit);
	CDownloadSource(const CDownload* pDownload, uint32_t nClientID, uint16_t nClientPort, uint32_t nServerIP, uint16_t nServerPort, const Hashes::Guid& oGUID);
    CDownloadSource(const CDownload* pDownload, const Hashes::BtGuid& oGUID, const IN_ADDR* pAddress, uint16_t nPort);
	CDownloadSource(const CDownload* pDownload, const Hashes::BtGuid& oGUID, const IN6_ADDR* pAddress, uint16_t nPort);
	CDownloadSource(const CDownload* pDownload, const wchar_t* pszURL, BOOL bHashAuth = FALSE, FILETIME* pLastSeen = NULL, int32_t nRedirectionCount = 0, BOOL bPartialSame = FALSE);
	~CDownloadSource();

private:
	CDownloadTransfer*	m_pTransfer;

	inline void Construct(const CDownload* pDownload);

public:
	CDownload*			m_pDownload;
	BOOL				m_bSelected;
	std::wstring				m_sURL;
	PROTOCOLID			m_nProtocol;
	Hashes::Guid		m_oGUID;
	IN_ADDR				m_pAddress;
	IN6_ADDR			m_pAddressIPv6;
	uint16_t				m_nPort;
	IN_ADDR				m_pServerAddress;
	IN6_ADDR			m_pIPv6ServerAddress;
	uint16_t				m_nServerPort;
	std::wstring				m_sCountry;
	std::wstring				m_sCountryName;
	std::wstring				m_sName;
	uint32_t				m_nIndex;
	BOOL				m_bHashAuth;
	BOOL				m_bSHA1;
	BOOL				m_bTiger;
	BOOL				m_bED2K;
	BOOL				m_bBTH;
	BOOL				m_bMD5;
	BOOL				m_bPartialSame;
	std::wstring				m_sServer;
	std::wstring				m_sNick;
	uint32_t				m_nSpeed;
	BOOL				m_bPushOnly;
	BOOL				m_bCloseConn;
	BOOL				m_bReadContent;
	FILETIME			m_tLastSeen;
	uint64_t				m_tLastQuery;
	int32_t					m_nGnutella;			// Gnutella functionality:
												// 0 - Pure HTTP
												// 1 - Pure G1
												// 2 - Pure G2
												// 3 - Mixed G1/G2
	BOOL				m_bClientExtended;		// Does the user support extended (G2) functions? (In practice, this means can we use G2 chat, browse, etc...)
	uint32_t				m_nSortOrder;			// How should this source be sorted in the list?
	uint64_t				m_tAttempt;
	uint64_t				m_tDropped;
	BOOL				m_bKeep;				// Source keeped by NeverDrop == TRUE flag
	BOOL				m_bPreConnect;			// Source from reg.xml <PreConnect> (bypass local IP filter)
	uint32_t				m_nFailures;			// failure count.
	uint32_t				m_nBusyCount;			// busy count. (used for incrementing RetryDelay)
	uint32_t				m_nRedirectionCount;
	Fragments::List		m_oAvailable;
	Fragments::List		m_oPastFragments;
	BOOL				m_bMetaIgnore;			// Ignore metadata from this source (for example already got)

public:
	BOOL		ResolveURL();
	void		ToXML(tinyxml2::XMLElement* pNode) const;
	bool		FromXML(const tinyxml2::XMLElement* pNode);
	BOOL		CanInitiate(BOOL bNetwork, BOOL bEstablished, bool bFirstAttempt = false);
	// Remove source from download, add it to failed sources if bBan == TRUE, and destroy source itself
	void		Remove(BOOL bCloseTransfer = TRUE, BOOL bBan = FALSE, uint32_t nRetryAfter = 0);
	void		OnFailure(BOOL bNondestructive, uint32_t nRetryAfter = 0);
	uint64_t		CalcFailureDelay(uint32_t nRetryAfter = 0) const;
	void		OnResume();
	void		OnResumeClosed();
	void		SetValid();
	void		SetLastSeen();
	void		SetGnutella(int32_t nGnutella);
    BOOL		CheckHash(const Hashes::Sha1Hash& oSHA1);
    BOOL		CheckHash(const Hashes::TigerHash& oTiger);
    BOOL		CheckHash(const Hashes::Ed2kHash& oED2K);
	BOOL		CheckHash(const Hashes::BtHash& oBTH);
	BOOL		CheckHash(const Hashes::Md5Hash& oMD5);
	BOOL		PushRequest();
	BOOL		CheckPush(const Hashes::Guid& oClientID);
	BOOL		CheckDonkey(const CEDClient* pClient);
	void		AddFragment(QWORD nOffset, QWORD nLength, BOOL bMerge = FALSE);
	void		SetAvailableRanges(const wchar_t* pszRanges);
	BOOL		HasUsefulRanges() const;
	BOOL		TouchedRange(QWORD nOffset, QWORD nLength) const;

	// Close source transfer
	void		Close(uint32_t nRetryAfter = 0);

	// Draw complete source or draw transfer bar only

	CDownloadTransfer*	CreateTransfer(LPVOID pParam = NULL);

	inline bool Equals(const CDownloadSource* pSource) const
	{
		if ( m_oGUID.isValid() && pSource->m_oGUID.isValid() )
			return m_oGUID == pSource->m_oGUID;
		
		if ( m_nServerPort != pSource->m_nServerPort )
		{
			return FALSE;
		}
		else if ( m_nServerPort > 0 )
		{
			// Push
			if ( m_pServerAddress.S_un.S_addr != pSource->m_pServerAddress.S_un.S_addr ) return FALSE;
			if ( !IN6_ADDR_EQUAL( &m_pIPv6ServerAddress, &pSource->m_pIPv6ServerAddress ) ) return FALSE;
			if ( m_pAddress.S_un.S_addr != pSource->m_pAddress.S_un.S_addr ) return FALSE;
			if ( !IN6_ADDR_EQUAL( &m_pAddressIPv6, &pSource->m_pAddressIPv6 ) ) return FALSE;
		}
		else
		{
			// Direct
			if ( m_pAddress.S_un.S_addr != pSource->m_pAddress.S_un.S_addr ) return FALSE;
			if ( !IN6_ADDR_EQUAL( &m_pAddressIPv6, &pSource->m_pAddressIPv6 ) ) return FALSE;
			if ( m_nPort != pSource->m_nPort ) return FALSE;
		}

		return TRUE;
	}

	inline bool IsOnline() const
	{
		return m_nBusyCount || IsConnected();
	}

	inline bool IsHTTPSource() const
	{
		return ( m_nProtocol == PROTOCOL_HTTP || m_nProtocol == PROTOCOL_G2 );
	}

	inline bool IsSSLSource() const
	{
		return (m_nProtocol == PROTOCOL_SSL );
	}

	inline bool IsIPv6Source() const
	{
		if ( m_pAddress.s_addr == 0 )
		{
			int32_t i = 0;

			for (; i < 8 && m_pAddressIPv6.u.Word[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
			else
			{
				AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
				return m_pTransfer ? m_pTransfer->IsIPv6Host() : false;
			}
		}
		return false;
	}

	// Source have live connection
	inline bool IsConnected() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer && m_pTransfer->m_nState > dtsConnecting );
	}

	// Source have no transfer
	inline bool IsIdle() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer == NULL );
	}

	// Source transfer state
	inline int32_t GetState() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->m_nState : dtsNull );
	}

	// Source transfer protocol
	inline PROTOCOLID GetTransferProtocol() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->m_nProtocol : PROTOCOL_NULL );
	};

	// Source transfer speed
	inline uint32_t GetMeasuredSpeed() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->GetMeasuredSpeed() : 0 );
	}

	// Source transfer host address
	inline std::wstring GetAddress() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->m_sAddress : std::wstring() );
	}

	// Source transfer host port (in network byte order)
	inline uint16_t GetPort() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		if ( m_pTransfer ? m_pTransfer->IsIPv6Host() : 0 )
			return ( m_pTransfer ? m_pTransfer->m_pHostIPv6.sin6_port : 0 );
		else
			return ( m_pTransfer ? m_pTransfer->m_pHost.sin_port : 0 );
	}

	// Source transfer downloaded bytes
	inline QWORD GetDownloaded() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->m_nDownloaded : 0 );
	}

	// Source transfer state
	inline std::wstring GetState(BOOL bLong) const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( m_pTransfer ? m_pTransfer->GetStateText( bLong ) :
			L"Unknown" );
	}

	// Source transfer current limit (zero - no limit)
	inline uint32_t GetLimit() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return ( ( m_pTransfer && m_pTransfer->m_mInput.pLimit ) ?
			*m_pTransfer->m_mInput.pLimit : 0 );
	}

	// Direct access to transfer
	inline const CDownloadTransfer* GetTransfer() const
	{
		AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );
		return m_pTransfer;
	}
};

struct CDownloadSourceTimeLess
{
	inline bool operator()( const CDownloadSource* _Left, const CDownloadSource* _Right ) const throw( )
	{
		return ( CompareFileTime( &_Left->m_tLastSeen, &_Right->m_tLastSeen ) < 0 );
	}
};

typedef std::set< CDownloadSource*, CDownloadSourceTimeLess > CSortedSources;
