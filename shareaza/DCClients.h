#pragma once

class CConnection;
class CDCClient;
class CDCNeighbour;


class CDCClients
{
public:
	CDCClients();
	~CDCClients();

	// Add client
	void		Add(CDCClient* pClient);
	// Remove client
	void		Remove(CDCClient* pClient);
	// Remove all clients
	void		Clear();
	// Get client count
	int32_t			GetCount() const;
	// Maintain not-connected (queued) clients
	void		OnRun();
	// Find client by GUID
	CDCClient*	GetClient(const std::wstring& sNick) const;
	// Find hub by user nick
	CDCNeighbour* GetHub(const std::wstring& sNick) const;
	// Initiate connection to hub
	BOOL 		Connect(const IN_ADDR* pHubAddress, uint16_t nHubPort, const std::wstring& sRemoteNick, BOOL& bSuccess);
	// Initiate connection to client
	BOOL		ConnectTo(const IN_ADDR* pAddress, uint16_t nPort, CDCNeighbour* pHub, const std::wstring& sRemoteNick);
	// Accept incoming TCP connection
	BOOL		OnAccept(CConnection* pConnection);
	// Merge same connections into one
	BOOL		Merge(CDCClient* pClient);
	// Calculate key
	static std::string MakeKey(const std::string& aLock);
	// Create DC++ compatible nick
	static std::wstring CreateNick(const wchar_t* szNick = NULL);
	// Create GUID from nick
	static void CreateGUID(const std::wstring& sNick, Hashes::Guid& oGUID);

private:
	CListCompat< CDCClient* >	m_pList;
	mutable CMutexEx	m_pSection;	// Object guard

	static std::string KeySubst(const uint8_t* aKey, size_t len, size_t n);
	static BOOL IsExtra(uint8_t b);
};

extern CDCClients DCClients;

// Shareaza Client-Client capabilities
#define DC_CLIENT_SUPPORTS "$Supports MiniSlots XmlBZList ADCGet TTHL TTHF ZLIG|"

// Shareaza Client-Hub capabilities
#define DC_HUB_SUPPORTS "$Supports NoHello NoGetINFO UserIP2 TTHSearch ZPipe0|"
