#pragma once

class CPongItem;
class CNeighbour;
class CG1Packet;


class CPongCache
{
public:
	CPongCache();
	~CPongCache();

//	POSITION	GetIterator() const;
//	CPongItem*	GetNext(POSITION& pos) const;

	void		Clear();
	void		ClearNeighbour(CNeighbour* pNeighbour);
	BOOL		ClearIfOld();
	CPongItem*	Add(CNeighbour* pNeighbour, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume);
	CPongItem*	Lookup(CNeighbour* pNotFrom, uint8_t nHops, CListCompat< CPongItem* >* pIgnore) const;
	CPongItem*	Lookup(CNeighbour* pFrom) const;

protected:
	CListCompat< CPongItem* >	m_pCache;
	uint32_t				m_nTime;
};


class CPongItem
{
public:
	CPongItem(CNeighbour* pNeighbour, IN_ADDR* pAddress, uint16_t nPort, uint8_t nHops, uint32_t nFiles, uint32_t nVolume);

	CNeighbour*		m_pNeighbour;
	IN_ADDR			m_pAddress;
	uint16_t			m_nPort;
	uint8_t			m_nHops;
	uint32_t			m_nFiles;
	uint32_t			m_nVolume;

	CG1Packet*		ToPacket(int32_t nTTL, const Hashes::Guid& oGUID) const;
};
