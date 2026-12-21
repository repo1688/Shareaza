#pragma once

#include "Transfer.h"

class CBTPacket;
class CDownload;
class CDownloadSource;
class CDownloadTransferBT;
class CUploadTransferBT;


class CBTClient : public CTransfer
{
// Construction
public:
	CBTClient();
	virtual ~CBTClient();

// Attributes
public:
    Hashes::BtGuid          m_oGUID;
	BOOL					m_bExtended;		// Extension Protocol support
	BOOL					m_bDHTPort;			// DHT Port support
	CUploadTransferBT*		m_pUploadTransfer;
	BOOL					m_bSeeder;
	BOOL					m_bPrefersEncryption;
	CDownload*				m_pDownload;
	CDownloadTransferBT*	m_pDownloadTransfer;
	QWORD					m_nRequestPipe;
	QWORD					m_nRequested;

protected:
	BOOL					m_bShake;
	BOOL					m_bOnline;
	BOOL					m_bClosing;
	uint32_t					m_tLastKeepAlive;
	uint32_t					m_tLastUtPex;
	uint8_t					m_nUtMetadataID;
	QWORD					m_nUtMetadataSize;
	uint8_t					m_nUtPexID;
	uint8_t					m_nLtTexID;
	std::wstring					m_sLtTexTrackers;
	uint8_t					m_nSrcExchangeID;

// Operations
public:
	virtual BOOL	Connect(CDownloadTransferBT* pDownloadTransfer);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(UINT nError = 0);

	inline BOOL IsOnline() const
	{
		return m_bOnline;
	}

	static std::wstring	GetAzureusStyleUserAgent(const uint8_t* pVendor, size_t nVendor);

	BOOL			OnPacket(CBTPacket* pPacket);
	void			SendExtendedHandshake();
	BOOL			OnExtendedHandshake(CBTPacket* pPacket);
	void			SendMetadataRequest(QWORD nPiece);
	void			SendInfoRequest(QWORD nPiece);
	BOOL			OnMetadataRequest(CBTPacket* pPacket);
	void			SendUtPex(uint32_t tConnectedAfter = 0);
	BOOL			OnUtPex(CBTPacket* pPacket);
	void			SendLtTex();
	BOOL			OnLtTex(CBTPacket* pPacket);
	void			SendHandshake(BOOL bPart1, BOOL bPart2);
	BOOL			OnHandshake1();								// First part of handshake
	BOOL			OnHandshake2();								// Second part - Peer ID
	void			SendBeHandshake();							// Send Shareaza client handshake
	BOOL			OnBeHandshake(CBTPacket* pPacket);			// Process Shareaza client handshake
	void			SendSourceRequest();						// Send Shareaza client source request
	BOOL			OnSourceRequest(CBTPacket* pPacket);		// Process Shareaza client source request
	void			SendDHTPort();
	BOOL			OnDHTPort(CBTPacket* pPacket);
	void			Choke();
	void			UnChoke();
	void			Interested();
	void			NotInterested();
	void			Request(uint32_t nBlock, uint32_t nOffset, uint32_t nLength);
	void			Cancel(uint32_t nBlock, uint32_t nOffset, uint32_t nLength);
	void			Have(uint32_t nBlock);
	void			Piece(uint32_t nBlock, uint32_t nOffset, uint32_t nLength, LPCVOID pBuffer);
	void			DetermineUserAgent( const Hashes::BtGuid& oGUID );	// Figure out the other client name/version from the peer ID
	void			SetUserAgent( const std::wstring& sUserAgent, BOOL bClientExtended = FALSE, const std::wstring& sNick = std::wstring() );

	CDownloadSource* GetSource() const;							// Get download transfer source

protected:
	void			Send(CBTPacket* pPacket, BOOL bRelease = TRUE);

	virtual BOOL	OnRun();
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnWrite();
	virtual BOOL	OnRead();
};
