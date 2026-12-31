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
	std::list< CCrawlNode* > m_pNodes;

// Operations
public:
	void		Clear();
	void		Bootstrap();
	void		SendCrawl(sockaddr_in* pHost);
public:
	void		OnRun();
	void		OnCrawl(const sockaddr_in* pHost, CG2Packet* pPacket);
protected:
	CCrawlNode*	Find(const in_addr* pAddress, BOOL bCreate);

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
	sockaddr_in		m_pHost;
	int32_t				m_nType;
	int32_t				m_nLeaves;
	std::wstring			m_sNick;
public:
	std::list< CCrawlNode* > m_pNeighbours;
public:
	uint64_t			m_tCrawled;
	uint64_t			m_tResponse;

	enum { ntUnknown, ntHub, ntLeaf };

// Operations
public:
	void	OnCrawl(CCrawlSession* pSession, CG2Packet* pPacket);
protected:
	void	OnNode(CCrawlSession* pSession, CG2Packet* pPacket, uint32_t nPacket, int32_t nType);

	enum { parseSelf, parseHub, parseLeaf };
};

extern CCrawlSession CrawlSession;
