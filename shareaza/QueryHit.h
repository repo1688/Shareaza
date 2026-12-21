#pragma once

class CMatchFile;
class CXMLElement;
class CQuerySearch;
class CG1Packet;
class CG2Packet;
class CEDPacket;
class CDCPacket;

#include "Schema.h"
#include "ShareazaFile.h"
#include "VendorCache.h"
#include "Network.h"


class CQueryHit : public CShareazaFile
{
// Construction
public:
	CQueryHit(PROTOCOLID nProtocol, const Hashes::Guid& oSearchID = Hashes::Guid());
	CQueryHit(const CQueryHit& pHit);
	virtual ~CQueryHit();

// Attributes
public:
	CQueryHit*		m_pNext;
	Hashes::Guid	m_oSearchID;
public:
	PROTOCOLID		m_nProtocol;
	Hashes::Guid	m_oClientID;
	IN_ADDR			m_pAddress;
	IN6_ADDR		m_pAddressIPv6;
	std::wstring			m_sCountry;
	uint16_t			m_nPort;
	uint32_t			m_nSpeed;
	std::wstring			m_sSpeed;
	CVendorPtr		m_pVendor;
	TRISTATE		m_bPush;
	TRISTATE		m_bBusy;
	TRISTATE		m_bStable;
	TRISTATE		m_bMeasured;
	BOOL			m_bBrowseHost;
	std::wstring			m_sNick;
public:
	int32_t				m_nGroup;
	uint32_t			m_nIndex;
	BOOL			m_bSize;
	uint32_t			m_nPartial;
	int32_t				m_nUpSlots;
	int32_t				m_nUpQueue;
	BOOL			m_bCollection;
public:
	CSchemaPtr		m_pSchema;
	CXMLElement*	m_pXML;
	int32_t				m_nRating;
	std::wstring			m_sComments;
public:
	BOOL			m_bBogus;
	BOOL			m_bMatched;
	BOOL			m_bExactMatch;
	BOOL			m_bFiltered;
	BOOL			m_bDownload;
	BOOL			m_bNew;
	BOOL			m_bSelected;
protected:
	BOOL			m_bResolveURL;
	uint32_t			m_nHitSources;

// Static Decode Operations
public:
	static CQueryHit*	FromG1Packet(CG1Packet* pPacket, int32_t* pnHops = NULL);
	static CQueryHit*	FromG2Packet(CG2Packet* pPacket, int32_t* pnHops = NULL);
	static CQueryHit*	FromEDPacket(CEDPacket* pPacket, const SOCKADDR_IN* pServer, BOOL bUnicode, const Hashes::Guid& pSearchID = Hashes::Guid());
	static CQueryHit*	FromDCPacket(CDCPacket* pPacket);
protected:
	static CXMLElement*	ReadXML(CG1Packet* pPacket, int32_t nSize);

// Operations
public:
	CQueryHit&	operator=(const CQueryHit& pOther);
	void		Delete();
	int32_t			GetRating();
	void		Ban(int32_t nBanLength);	// Ban by host IP only
	void		Resolve();
	void		ReadEDPacket(CEDPacket* pPacket, const SOCKADDR_IN* pServer, BOOL bUnicode);
protected:
	void		ParseAttributes(const Hashes::Guid& pClientID, CVendorPtr pVendor, uint8_t* nFlags, BOOL bBrowseHost);
	void		ReadG1Packet(CG1Packet* pPacket);
	void		ReadGGEP(CG1Packet* pPacket);
	BOOL		CheckValid() const;
	void		ReadG2Packet(CG2Packet* pPacket, uint32_t nLength);
	void		ReadEDAddress(CEDPacket* pPacket, const SOCKADDR_IN* pServer);
	BOOL		ParseXML(CXMLElement* pXML, uint32_t nRealIndex);

// Inlines

	inline std::wstring GetIPForURL() const
	{
		if ( IsIPv6Hit() )
			return IPv6ToString( &m_pAddressIPv6, true );
		else
			return WideFromAscii( inet_ntoa( m_pAddress  ) );
	}
public:
	inline uint32_t GetSources() const
	{
		return m_nHitSources;
	}
	inline BOOL IsRated() const
	{
		return ( m_nRating || m_sComments.length() );
	}
	inline bool IsIPv6Hit() const
	{
		if ( m_pAddress.s_addr == 0 )
		{
			int32_t i = 0;

			for (; i < 8 && m_pAddressIPv6.u.Word[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}
};

#define HITEQUALS_NOT		0
#define HITEQUALS_SIMILAR	1
#define HITEQUALS_IDENTICAL	2
