#pragma once

#include "SecureRule.h"
#include "Network.h"

namespace tinyxml2 { class XMLElement; }


// History:
// 5 - extended security rule type (ryo-oh-ki)
// 6 - m_nIPv6, m_nIPv6PrefixLen in CSecureRule (ivan386)

enum
{
	banSession, ban5Mins, ban30Mins, ban2Hours, banWeek, banForever 
};

class CSecurity
{
// Construction
public:
	CSecurity();
	~CSecurity();

// Attributes
public:
	mutable std::recursive_mutex	m_pSection;
	bool						m_bDenyPolicy;
	static const wchar_t*				xmlns;

protected:
	typedef struct
	{
		uint32_t	m_nExpire;
		uint8_t	m_nScore;
	} CComplain;
	// Phase 3: CMap<DWORD,DWORD,CComplain*,CComplain*> → std::unordered_map
	typedef std::unordered_map< uint32_t, CComplain* > CComplainMap;

	std::list< CSecureRule* >		m_pRules;
	CComplainMap				m_Complains;

	typedef std::set< uint32_t > CAddressMap;
	CAddressMap		m_Cache; // miss cache

	// single IP blocking rules
	typedef std::map< uint32_t, CSecureRule* > CAddressRuleMap;
	CAddressRuleMap	m_pIPRules;

	struct ipv6_compare {
		inline bool operator()(const in6_addr& _Left, const in6_addr& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( in6_addr ) ) > 0 );
		}
	};

	typedef std::set< in6_addr, ipv6_compare > CAddressIPv6Map;
	CAddressIPv6Map		m_CacheIPv6; // miss cache

	typedef std::map< in6_addr, CSecureRule*, ipv6_compare > CAddressIPv6RuleMap;
	CAddressIPv6RuleMap	m_pIPv6Rules;

// Operations
public:
	const std::list< CSecureRule* >& GetRules() const { return m_pRules; }
	intptr_t			GetCount() const;
	bool			Check(CSecureRule* pRule) const;
	void			Add(CSecureRule* pRule);
	void			Remove(CSecureRule* pRule);

	void			Ban(const in_addr* pAddress, int32_t nBanLength, bool bMessage = true, const wchar_t* szComment = nullptr);
	void			Ban(const in6_addr* pAddress, int32_t nBanLength, bool bMessage = true, const wchar_t* szComment = nullptr);
	void			Ban(const CShareazaFile* pFile, int32_t nBanLength, bool bMessage = true, const wchar_t* szComment = nullptr);

	bool			Complain(const in_addr* pAddress, int32_t nBanLength = ban5Mins, int32_t nExpire = 10, int32_t nCount = 3);
	void			Clear();
	bool			IsDenied(const in_addr* pAddress);
	bool			IsDenied(const in6_addr* pAddress);
	bool			IsDenied(const wchar_t* pszContent);
	bool			IsDenied(const CShareazaFile* pFile);
	bool			IsDenied(const CQuerySearch* pQuery, const std::wstring& strContent);

	inline  bool    IsDeniedComplexCheck(const in_addr* pAddress, const in_addr* pForAddress, bool bIncludeSelf = false)
	{
		return Network.IsFirewalledAddress( pAddress, bIncludeSelf ) ||
			   Network.IsReserved( pAddress ) ||
			   ! Network.IsValidAddressFor( pForAddress , pAddress ) ||
			   IsDenied( pAddress );
	}

	inline  bool    IsDeniedComplexCheck(const in6_addr* pAddress, const in6_addr* pForAddress, bool bIncludeSelf = false)
	{
		return Network.IsFirewalledAddress( pAddress, bIncludeSelf ) ||
			   Network.IsReserved( pAddress ) ||
			   ! Network.IsValidAddressFor( pForAddress , pAddress ) ||
			   IsDenied( pAddress );
	}

	bool			Load();
	bool			Save();
	bool			Import(const wchar_t* pszFile);

	// Checks the user agent to see if it's a GPL breaker, or other trouble-maker
	// We don't ban them, but also don't offer leaf slots to them.
	bool			IsClientBad(const std::wstring& sUserAgent) const;

	// Checks the user agent to see if it's a leecher client, or other banned client
	// Test new releases, and remove block if/when they are fixed.
	bool			IsClientBanned(const std::wstring& sUserAgent);

	// Check the other computer's software title against our list of programs
	// not to talk to
	bool			IsAgentBlocked(const std::wstring& sUserAgent) const;
	
	// Check the evil's G1/G2 vendor code
	bool			IsVendorBlocked(const std::wstring& sVendor) const;

protected:
	CSecureRule*	GetGUID(const Hashes::Guid& oGUID) const;
	CXMLElement*	ToXML(bool bRules = true);
	bool			FromXML(CXMLElement* pXML);
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
};

extern CSecurity Security;
