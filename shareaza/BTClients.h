#pragma once

class CConnection;
class CBTClient;


class CBTClients
{
public:
	CBTClients();
	~CBTClients();

	void		Clear();
	BOOL		OnAccept(CConnection* pConnection);
	void		Add(CBTClient* pClient);
	void		Remove(CBTClient* pClient);

protected:
	std::list< CBTClient* >	m_pList;
	std::recursive_timed_mutex				m_pListSection;	// m_pList guard

private:
	CBTClients(const CBTClients&);
};

extern CBTClients BTClients;
