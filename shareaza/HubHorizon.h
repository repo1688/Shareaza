#pragma once

#pragma once

class CG2Packet;


class CHubHorizonHub
{
public:
	in_addr			m_pAddress;
	uint16_t			m_nPort;
	uint32_t			m_nReference;
	CHubHorizonHub*	m_pNext;
};


class CHubHorizonGroup
{
// Construction
public:
	CHubHorizonGroup();
	virtual ~CHubHorizonGroup();

// Attributes
protected:
	CHubHorizonHub**	m_pList;
	uint32_t				m_nCount;
	uint32_t				m_nBuffer;

// Operations
public:
	void		Add(in_addr* pAddress, uint16_t nPort);
	void		Clear();

};


class CHubHorizonPool
{
// Construction
public:
	CHubHorizonPool();
	virtual ~CHubHorizonPool();

// Attributes
protected:
	CHubHorizonHub*		m_pBuffer;
	uint32_t				m_nBuffer;
	CHubHorizonHub*		m_pFree;
	CHubHorizonHub*		m_pActive;
	uint32_t				m_nActive;

// Operations
public:
	void				Setup();
	void				Clear();
	CHubHorizonHub*		Add(in_addr* pAddress, uint16_t nPort);
	void				Remove(CHubHorizonHub* pHub);
	CHubHorizonHub*		Find(in_addr* pAddress);
	int32_t					AddHorizonHubs(CG2Packet* pPacket);

};

extern CHubHorizonPool	HubHorizonPool;

