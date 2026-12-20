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
	SOCKADDR_IN		m_pHost;
	SOCKADDR_IN6	m_pHostIPv6;
	BOOL			m_bCompressed;
	uint16_t			m_nSequence;
	uint8_t			m_nCount;
	uint8_t			m_nLeft;
	uint32_t			m_tStarted;
public:
	CBuffer**		m_pBuffer;
	BOOL*			m_pLocked;
	uint8_t			m_nBuffer;

// Operations
public:
	void		Create(const SOCKADDR_IN* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount);
	void		Create(const SOCKADDR_IN6* pHost, uint8_t nFlags, uint16_t nSequence, uint8_t nCount);
	BOOL		Add(uint8_t nPart, LPCVOID pData, uint32_t nLength);
	CG2Packet*	ToG2Packet();

};
