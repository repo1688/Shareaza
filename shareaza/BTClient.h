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
	bool					m_bExtended;		// Extension Protocol support
	bool					m_bDHTPort;			// DHT Port support
	CUploadTransferBT*		m_pUploadTransfer;
	bool					m_bSeeder;
	bool					m_bPrefersEncryption;
	CDownload*				m_pDownload;
	CDownloadTransferBT*	m_pDownloadTransfer;
	uint64_t					m_nRequestPipe;
	uint64_t					m_nRequested;

protected:
	bool					m_bShake;
	bool					m_bOnline;
	bool					m_bClosing;
	uint64_t					m_tLastKeepAlive;
	uint64_t					m_tLastUtPex;
	uint8_t					m_nUtMetadataID;
	uint64_t					m_nUtMetadataSize;
	uint8_t					m_nUtPexID;
	uint8_t					m_nLtTexID;
	uint8_t					m_nSrcExchangeID;

// Operations
public:
	virtual bool	Connect(CDownloadTransferBT* pDownloadTransfer);
	virtual void	AttachTo(CConnection* pConnection);
	virtual void	Close(const wchar_t* pszReason = nullptr);

	inline bool IsOnline() const
	{
		return m_bOnline;
	}

	static std::wstring	GetAzureusStyleUserAgent(const uint8_t* pVendor, size_t nVendor);

	bool			OnPacket(CBTPacket* pPacket);
	void			SendExtendedHandshake();
	bool			OnExtendedHandshake(CBTPacket* pPacket);
	void			SendMetadataRequest(uint64_t nPiece);
	void			SendInfoRequest(uint64_t nPiece);
	bool			OnMetadataRequest(CBTPacket* pPacket);
	void			SendUtPex(uint64_t tConnectedAfter = 0);
	bool			OnUtPex(CBTPacket* pPacket);
	void			SendLtTex();
	bool			OnLtTex(CBTPacket* pPacket);
	void			SendHandshake(bool bPart1, bool bPart2);
	bool			OnHandshake1();								// First part of handshake
	bool			OnHandshake2();								// Second part - Peer ID
	void			SendBeHandshake();							// Send Shareaza client handshake
	bool			OnBeHandshake(CBTPacket* pPacket);			// Process Shareaza client handshake
	void			SendSourceRequest();						// Send Shareaza client source request
	bool			OnSourceRequest(CBTPacket* pPacket);		// Process Shareaza client source request
	void			SendDHTPort();
	bool			OnDHTPort(CBTPacket* pPacket);
	void			Choke();
	void			UnChoke();
	void			Interested();
	void			NotInterested();
	void			Request(uint32_t nBlock, uint32_t nOffset, uint32_t nLength);
	void			Cancel(uint32_t nBlock, uint32_t nOffset, uint32_t nLength);
	void			Have(uint32_t nBlock);
	void			Piece(uint32_t nBlock, uint32_t nOffset, uint32_t nLength, const void * pBuffer);
	void			DetermineUserAgent( const Hashes::BtGuid& oGUID );	// Figure out the other client name/version from the peer ID
	void			SetUserAgent( const std::wstring& sUserAgent, bool bClientExtended = false, const std::wstring& sNick = std::wstring() );

	CDownloadSource* GetSource() const;							// Get download transfer source

protected:
	void			Send(CBTPacket* pPacket, bool bRelease = true);

	virtual bool	OnRun();
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnWrite();
	virtual bool	OnRead();
};
