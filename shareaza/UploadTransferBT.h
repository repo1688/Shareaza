#pragma once

#include "UploadTransfer.h"
#include "FileFragments.hpp"

class CBTClient;
class CBTPacket;


class CUploadTransferBT : public CUploadTransfer
{
// Construction
public:
	CUploadTransferBT(CBTClient* pClient, CDownload* pDownload);
	virtual ~CUploadTransferBT();

// Attributes
public:
	CBTClient*		m_pClient;
	CDownload*		m_pDownload;
public:
	bool			m_bInterested;
	bool			m_bChoked;
	int32_t				m_nRandomUnchoke;
	uint64_t			m_tRandomUnchoke;
private:
	Fragments::Queue m_oRequested;
	Fragments::Queue m_oServed;
	
// Operations
public:
	void			SetChoke(bool bChoke);
	virtual void	Close(const wchar_t* pszReason = nullptr);
	virtual uint32_t	GetMeasuredSpeed();
	virtual bool	OnConnected();
	virtual bool	OnRun();
public:
	bool	OnInterested(CBTPacket* pPacket);
	bool	OnUninterested(CBTPacket* pPacket);
	bool	OnRequest(CBTPacket* pPacket);
	bool	OnCancel(CBTPacket* pPacket);
protected:
	virtual bool	OpenFile();
	bool	ServeRequests();
};
