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
	CListCompat< CBTClient* >	m_pList;
	CRazaMutex				m_pListSection;	// m_pList guard

private:
	CBTClients(const CBTClients&);
	CBTClients& operator=(const CBTClients&);
};

extern CBTClients BTClients;
