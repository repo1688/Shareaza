#pragma once

class CBuffer;
class CG2Packet;


class CDatagramOut
{
public:
	CDatagramOut();
	~CDatagramOut();

	CDatagramOut*	m_pNextHash;
	CDatagramOut**	m_pPrevHash;
	CDatagramOut*	m_pNextTime;
	CDatagramOut*	m_pPrevTime;

	sockaddr_in		m_pHost;
	sockaddr_in6	m_pHostIPv6;
	uint16_t			m_nSequence;
	CBuffer*		m_pBuffer;
	LPVOID			m_pToken;
	uint64_t			m_tSent;
	BOOL			m_bAck;

	void	Create(const sockaddr_in* pHost, CG2Packet* pPacket, uint16_t nSequence, CBuffer* pBuffer, BOOL bAck);
	void	Create(const sockaddr_in6* pHost, CG2Packet* pPacket, uint16_t nSequence, CBuffer* pBuffer, BOOL bAck);
	BOOL	GetPacket(uint64_t tNow, uint8_t** ppPacket, uint32_t* pnPacket, BOOL bResend);
	BOOL	Acknowledge(uint8_t nPart);

	inline bool IsIPv6DG() const throw()
	{
		if ( m_pHost.sin_addr.s_addr == INADDR_ANY || m_pHost.sin_addr.s_addr == INADDR_NONE )
		{
			int32_t i = 0;

			for (; i < 16 && m_pHostIPv6.sin6_addr.s6_addr[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

protected:
	void	CreateCommon(CG2Packet* pPacket, uint16_t nSequence, CBuffer* pBuffer, BOOL bAck);

	BOOL			m_bCompressed;
	uint32_t			m_nPacket;
	uint8_t			m_nCount;
	uint8_t			m_nAcked;
	uint32_t*			m_pLocked;
	uint8_t			m_nLocked;
};
