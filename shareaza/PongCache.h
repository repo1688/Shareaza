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
	CPongItem*	Add(CNeighbour* pNeighbour, IN_ADDR* pAddress, WORD nPort, BYTE nHops, DWORD nFiles, DWORD nVolume);
	CPongItem*	Lookup(CNeighbour* pNotFrom, BYTE nHops, CListCompat< CPongItem* >* pIgnore) const;
	CPongItem*	Lookup(CNeighbour* pFrom) const;

protected:
	CListCompat< CPongItem* >	m_pCache;
	DWORD				m_nTime;
};


class CPongItem
{
public:
	CPongItem(CNeighbour* pNeighbour, IN_ADDR* pAddress, WORD nPort, BYTE nHops, DWORD nFiles, DWORD nVolume);

	CNeighbour*		m_pNeighbour;
	IN_ADDR			m_pAddress;
	WORD			m_nPort;
	BYTE			m_nHops;
	DWORD			m_nFiles;
	DWORD			m_nVolume;

	CG1Packet*		ToPacket(int32_t nTTL, const Hashes::Guid& oGUID) const;
};
