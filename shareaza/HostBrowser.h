#pragma once

class CBuffer;
class CEDPacket;
class CG1Packet;
class CG2Packet;
class CGProfile;
class CLibraryFile;
class CQueryHit;
class CXMLElement;

#include "Transfer.h"
#include "VendorCache.h"


class CHostBrowser : public CTransfer
{
public:
	CHostBrowser(PROTOCOLID nProtocol = PROTOCOL_ANY, IN_ADDR* pAddress = NULL, uint16_t nPort = 0, BOOL bMustPush = FALSE, const Hashes::Guid& pClientID = Hashes::Guid(), const std::wstring& sNick = std::wstring());
	virtual ~CHostBrowser();

	CGProfile*		m_pProfile;
	IN_ADDR			m_pAddress;
	IN6_ADDR		m_pAddressIPv6;
	uint16_t			m_nPort;
	Hashes::Guid	m_oClientID;
	BOOL			m_bMustPush;
	uint32_t			m_tPushed;
	BOOL			m_bConnect;
	int32_t				m_nHits;
	std::wstring			m_sServer;

	enum { hbsNull, hbsConnecting, hbsRequesting, hbsHeaders, hbsContent };

// Operations
public:
	BOOL		Browse();
	void		Stop(BOOL bCompleted = FALSE);
	BOOL		IsBrowsing() const;
	float		GetProgress() const;
	void		OnQueryHits(CQueryHit* pHits);
	BOOL		OnPush(const Hashes::Guid& oClientID, CConnection* pConnection);
	BOOL		OnNewFile(const CLibraryFile* pFile);

	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnHeadersComplete();

protected:
	BOOL			m_bNewBrowse;
	Hashes::Guid	m_oPushID;
	BOOL			m_bCanPush;
	CVendorPtr		m_pVendor;
	BOOL			m_bDeflate;
	uint32_t			m_nReceived;
	CBuffer*		m_pBuffer;
	z_streamp		m_pInflate;
	std::wstring			m_sNick;

	BOOL		SendPush(BOOL bMessage);
	void		SendRequest();
	BOOL		ReadResponseLine();
	BOOL		ReadContent();
	BOOL		StreamContent();
	BOOL		StreamPacketsG1();
	BOOL		StreamPacketsG2();
	BOOL		StreamHTML();
	BOOL		OnPacket(CG1Packet* pPacket);
	BOOL		OnPacket(CG2Packet* pPacket);
	void		OnProfilePacket(CG2Packet* pPacket);
	BOOL		LoadDC(const wchar_t* pszFile, CQueryHit*& pHits);
	BOOL		LoadDCDirectory(CXMLElement* pRoot, CQueryHit*& pHits);

	virtual BOOL	OnRead();
	virtual BOOL	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);
	virtual BOOL	OnRun();
};
