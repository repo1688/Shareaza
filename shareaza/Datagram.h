#pragma once

class CBuffer;
class CG2Packet;


class CDatagramIn
{
// Construction
public:
	CDatagramIn();
	virtual ~CDatagramIn();

// Attributes
public:
	CDatagramIn*	m_pNextHash;
	CDatagramIn**	m_pPrevHash;
	CDatagramIn*	m_pNextTime;
	CDatagramIn*	m_pPrevTime;
public:
	sockaddr_in		m_pHost;
	sockaddr_in6	m_pHostIPv6;
	bool			m_bCompressed;
	uint16_t			m_nSequence;
	uint8_t			m_nCount;
	uint8_t			m_nLeft;
	uint64_t			m_tStarted;
public:
	CBuffer**		m_pBuffer;
	bool*			m_pLocked;
	uint8_t			m_nBuffer;

// Operations
public:
	void		Create(const sockaddr_in* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount);
	void		Create(const sockaddr_in6* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount);
	bool		Add(uint8_t nPart, const void * pData, uint32_t nLength);
	CG2Packet*	ToG2Packet();

};
