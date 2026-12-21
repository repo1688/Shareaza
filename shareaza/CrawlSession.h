#pragma once

class CG2Packet;
class CCrawlNode;


class CCrawlSession
{
// Construction
public:
	CCrawlSession();
	virtual ~CCrawlSession();

// Attributes
public:
	BOOL		m_bActive;
	CListCompat<CCrawlNode*> m_pNodes;

// Operations
public:
	void		Clear();
	void		Bootstrap();
	void		SendCrawl(SOCKADDR_IN* pHost);
	int32_t			GetHubCount();
	int32_t			GetLeafCount();
public:
	void		OnRun();
	void		OnCrawl(const SOCKADDR_IN* pHost, CG2Packet* pPacket);
protected:
	CCrawlNode*	Find(const IN_ADDR* pAddress, BOOL bCreate);

	friend class CCrawlNode;
};


class CCrawlNode
{
// Construction
public:
	CCrawlNode();
	virtual ~CCrawlNode();

// Attributes
public:
	SOCKADDR_IN		m_pHost;
	int32_t				m_nType;
	int32_t				m_nLeaves;
	std::wstring			m_sNick;
	float			m_nLatitude;
	float			m_nLongitude;
public:
	CListCompat< CCrawlNode* > m_pNeighbours;
public:
	POSITION		m_nUnique;
	uint32_t			m_tDiscovered;
	uint32_t			m_tCrawled;
	uint32_t			m_tResponse;

	enum { ntUnknown, ntHub, ntLeaf };

// Operations
public:
	void	OnCrawl(CCrawlSession* pSession, CG2Packet* pPacket);
protected:
	void	OnNode(CCrawlSession* pSession, CG2Packet* pPacket, uint32_t nPacket, int32_t nType);

	enum { parseSelf, parseHub, parseLeaf };
};

extern CCrawlSession CrawlSession;
