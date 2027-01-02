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

// Attributes
public:
	mutable std::recursive_timed_mutex	m_pSection;	// EDClients Guard
private:
	CEDClient*		m_pFirst;
	CEDClient*		m_pLast;
	int32_t				m_nCount;
	uint64_t			m_tLastRun;
	uint64_t			m_tLastMaxClients;

// Operations
public:
	void			Add(CEDClient* pClient);
	void			Remove(CEDClient* pClient);
	void			Clear();
	int32_t				GetCount() const;
	bool			PushTo(uint32_t nClientID, uint16_t nClientPort);
	CEDClient*		GetByIP(const in_addr* pAddress) const;
	// Connect to new or known eD2K-client (nClientPort and nServerPort must be in host byte order)
	CEDClient*		Connect(uint32_t nClientID, uint16_t nClientPort, in_addr* pServerAddress, uint16_t nServerPort, const Hashes::Guid& oGUID);
	bool			Merge(CEDClient* pClient);
	void			OnRun();
	bool			OnAccept(CConnection* pConnection);
	bool			OnPacket(const sockaddr_in* pHost, CEDPacket* pPacket);
	bool			IsFull(const CEDClient* pCheckThis = nullptr);
	bool			IsOverloaded() const;
	bool			IsMyDownload(const CDownloadTransferED2K* pDownload) const;

protected:
	CEDClient*		GetByID(uint32_t nClientID, in_addr* pServer, const Hashes::Guid& oGUID) const;
	CEDClient*		GetByGUID(const Hashes::Guid& oGUID) const;

	// Server status packet received
	bool			OnServerStatus(const sockaddr_in* pHost, CEDPacket* pPacket);
	// Server search result packet received
	bool			OnServerSearchResult(const sockaddr_in* pHost, CEDPacket* pPacket);
};

extern CEDClients EDClients;
