#pragma once

#include "EDClient.h"

class CConnection;
class CEDPacket;


class CEDClients
{
// Construction
public:
	CEDClients();
	virtual ~CEDClients();
private:
	CEDClients(const CEDClients&);				// Declaration only
	CEDClients& operator=(const CEDClients&);	// Declaration only

// Attributes
public:
	mutable CRazaMutex	m_pSection;	// EDClients Guard
private:
	CEDClient*		m_pFirst;
	CEDClient*		m_pLast;
	int32_t				m_nCount;
	DWORD			m_tLastRun;
	DWORD			m_tLastMaxClients;

// Operations
public:
	void			Add(CEDClient* pClient);
	void			Remove(CEDClient* pClient);
	void			Clear();
	int32_t				GetCount() const;
	bool			PushTo(DWORD nClientID, WORD nClientPort);
	CEDClient*		GetByIP(const IN_ADDR* pAddress) const;
	// Connect to new or known eD2K-client (nClientPort and nServerPort must be in host byte order)
	CEDClient*		Connect(DWORD nClientID, WORD nClientPort, IN_ADDR* pServerAddress, WORD nServerPort, const Hashes::Guid& oGUID);
	BOOL			Merge(CEDClient* pClient);
	void			OnRun();
	BOOL			OnAccept(CConnection* pConnection);
	BOOL			OnPacket(const SOCKADDR_IN* pHost, CEDPacket* pPacket);
	bool			IsFull(const CEDClient* pCheckThis = NULL);
	BOOL			IsOverloaded() const;
	BOOL			IsMyDownload(const CDownloadTransferED2K* pDownload) const;

protected:
	CEDClient*		GetByID(DWORD nClientID, IN_ADDR* pServer, const Hashes::Guid& oGUID) const;
	CEDClient*		GetByGUID(const Hashes::Guid& oGUID) const;

	// Server status packet received
	BOOL			OnServerStatus(const SOCKADDR_IN* pHost, CEDPacket* pPacket);
	// Server search result packet received
	BOOL			OnServerSearchResult(const SOCKADDR_IN* pHost, CEDPacket* pPacket);
};

extern CEDClients EDClients;
