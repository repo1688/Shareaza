#pragma once

#include "ShareazaFile.h"
#include "Schema.h"

class CPacket;
class CXMLElement;
class CG1Packet;
class CG2Packet;
class CEDPacket;
class CDCPacket;
class CQuerySearch;


class CQuerySearchPtr : public CComObjectPtr
{
public:
	CQuerySearchPtr() throw() {}
	CQuerySearchPtr(CQuerySearch* p2) throw();
	CQuerySearch* operator->() const throw();
	operator CQuerySearch*() const throw();
};


class CQuerySearch : public CShareazaFile
{

public:
	CQuerySearch(bool bGUID = true);

	typedef std::vector<uint32_t>					Hash32List;

// Attributes
public:
	bool				m_bAutostart;	// Autostart search (default - true)
	Hashes::Guid		m_oGUID;		// G1,G2: Search ID
	std::wstring				m_sSearch;		// search string, transformed by lowercase table
	std::wstring				m_sKeywords;	// search keywords (stems, minus words, split asian phrase etc.)
	std::wstring				m_sPosKeywords;	// Positive keywords ( no minus, no quotes basically for Gnutella1 Query)
	std::wstring				m_sG2Keywords;	// Query string for G2, containing Positive keywords and Minus Prefixed negative keywords.
	CSchemaPtr			m_pSchema;		// G1,G2,ED2K: Metadata schema
	CXMLElement*		m_pXML;			// G1,G2,ED2K: Metadata
	uint64_t				m_nMinSize;		// G2,ED2K: Minimal file size
	uint64_t				m_nMaxSize;		// G2,ED2K: Maximal file size
	Hashes::Ed2kHash	m_oSimilarED2K;	// ED2K: Search for Similar Files
	bool				m_bWantURL;		// G2: Sources, preview URL request
	bool				m_bWantDN;		// G2: Descriptive name request
	bool				m_bWantXML;		// G1,G2: Metadata request
	bool				m_bWantCOM;		// G2: Comments request
	bool				m_bWantPFS;		// G2: Partial Files Search request
	bool				m_bAndG1;
	uint8_t				m_nHops;		// G1: Received packet hops
	bool				m_bUDP;			// G2: Packet received over UDP
	sockaddr_in			m_pEndpoint;	// G1,G2: Packet received from this host
	sockaddr_in6		m_pEndpointIPv6;// G1,G2: Packet received from this ipv6 host
	uint32_t				m_nKey;			// G2: Hub query key
	bool				m_bFirewall;	// G1: Firewalled host
	bool				m_bDynamic;		// G1: Leaf Guided Dynamic Query
	bool				m_bBinHash;		// G1: GGEP "H" allowed
	bool				m_bOOB;			// G1: Out of Band Query
	bool				m_bOOBv3;		// G1: OOB v3 Security Token support
	bool				m_bPartial;		// G1: Partial results support
	bool				m_bNoProxy;		// G1: Disable OOB proxying
	bool				m_bExtQuery;	// G1: Extended query (long query)
	bool				m_bWhatsNew;	// G1: "Whats New?" request
	bool				m_bDropMe;		// Silently drop this packet (to avoid overflow) 

	std::wstring				m_sUserNick;	// DC: Nick of passive user
	sockaddr_in			m_pMyHub;		// DC: Hub address
	std::wstring				m_sMyHub;		// DC: Hub name
	std::wstring				m_sMyNick;		// DC: Nick
	in_addr				m_nMyAddress;	// DC: IP

	Hash32List			m_oURNs;			// Hashed URNs
	Hash32List			m_oKeywordHashList;	// list of hashed keywords to BOOST QUery Routing.

public:
	typedef WordTable::iterator iterator;
	typedef WordTable::const_iterator const_iterator;
	typedef Hash32List::iterator hash_iterator;
	typedef Hash32List::const_iterator const_hash_iterator;
	//positive keywords
	const_iterator			begin() const { return m_oWords.begin(); }
	const_iterator			end()   const { return m_oWords.end(); }
	size_t					tableSize() const { return m_oWords.size(); }
	//Negative keywords
	const_iterator			beginNeg() const { return m_oNegWords.begin(); }
	const_iterator			endNeg()   const { return m_oNegWords.end(); }
	size_t					tableSizeNeg() const { return m_oNegWords.size(); }
	// hashed URNs
	const_hash_iterator		urnBegin() const { return m_oURNs.begin(); }
	const_hash_iterator		urnEnd()   const { return m_oURNs.end(); }
	// hashed keywords (Positive words only)
	const_hash_iterator		keywordBegin() const { return m_oKeywordHashList.begin(); }
	const_hash_iterator		keywordEnd()   const { return m_oKeywordHashList.end(); }
private:
	WordTable			m_oWords;
	WordTable			m_oNegWords;

	// Phase 3: CMap<CString, DWORD> → std::map<CString, DWORD>（CString 有 operator<）
	typedef std::map< std::wstring, uint32_t > CSDMap;
	static CSDMap		m_oSearchHistory;

// Packet Operations
public:
	CG1Packet*				ToG1Packet(uint32_t nTTL = 0) const;
	CG2Packet*				ToG2Packet(sockaddr* pUDP, uint32_t nKey) const;
	CEDPacket*				ToEDPacket(bool bUDP, uint32_t nServerFlags = 0) const;
	CDCPacket*				ToDCPacket() const;
private:
	bool					ReadG1Packet(CG1Packet* pPacket, const sockaddr_in* pEndpoint = nullptr);
	void					ReadGGEP(CG1Packet* pPacket);
	bool					ReadG2Packet(CG2Packet* pPacket, const sockaddr* pEndpoint = nullptr);
	bool					ReadDCPacket(CDCPacket* pPacket, const sockaddr_in* pEndpoint = nullptr);

// Operations
public:
	std::wstring					GetSearch() const;
	bool					Match(const wchar_t* pszFilename, const wchar_t* pszSchemaURI, const CXMLElement* pXML, const CShareazaFile* pFile ) const;
	TRISTATE				MatchMetadata(const wchar_t* pszSchemaURI, const CXMLElement* pXML) const;
	bool					MatchMetadataShallow(const wchar_t* pszSchemaURI, const CXMLElement* pXML, bool* bReject = nullptr) const;
	void					BuildWordList(bool bExpression = true, bool bLocal=false);
	bool					CheckValid(bool bExpression = true);

	// Build a regular expression filter from the search query words.
	// Returns an empty string if not applied or if the filter was invalid.
	//
	// Substitutes:
	// <_> - inserts all query keywords;
	// <1>..<9> - inserts query keyword number 1..9;
	// <> - inserts next query keyword.
	//
	// For example regular expression:
	//	.*(<2><1>)|(<_>).*
	// for "music mp3" query will be converted to:
	//	.*(mp3\s*music\s*)|(music\s*mp3\s*).*
	//
	// Note: \s* - matches any number of white-space symbols (including zero).
	std::wstring					BuildRegExp(const std::wstring& strPattern) const;

	inline bool IsIPv6Endpoint() const throw()
	{
		if ( m_pEndpoint.sin_addr.s_addr == 0 )
		{
			int32_t i = 0;

			for (; i < 16 && m_pEndpointIPv6.sin6_addr.s6_addr[i] == 0 ; i++ );

			if ( i < 8 )
				return true;
		}
		return false;
	}

private:
	bool					WriteHashesToEDPacket(CEDPacket* pPacket, bool bUDP, bool bLargeFiles) const;

// Utilities
public:
	static CQuerySearchPtr	FromPacket(CPacket* pPacket, const sockaddr* pEndpoint = nullptr, bool bGUID = false);
	static bool				WordMatch(const wchar_t* pszString, const wchar_t* pszFind, bool* bReject = nullptr);
	static bool				NumberMatch(const std::wstring& strValue, const std::wstring& strRange);
	static bool				CheckOverflow(const std::wstring& sSearch);

protected:
	virtual ~CQuerySearch();

private:
	CQuerySearch(const CQuerySearch&);
};


inline CQuerySearchPtr::CQuerySearchPtr(CQuerySearch* p2) throw() : CComObjectPtr( p2 ) {}
inline CQuerySearch* CQuerySearchPtr::operator->() const throw() { assert( p != nullptr ); return (CQuerySearch*)p; }
inline CQuerySearchPtr::operator CQuerySearch*() const throw() { return (CQuerySearch*)p; }
