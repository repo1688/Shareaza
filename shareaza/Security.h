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
	mutable CRazaCriticalSection	m_pSection;
	BOOL						m_bDenyPolicy;
	static const wchar_t*				xmlns;

protected:
	typedef struct
	{
		uint32_t	m_nExpire;
		uint8_t	m_nScore;
	} CComplain;
	// Phase 3: CMap<DWORD,DWORD,CComplain*,CComplain*> → std::unordered_map
	typedef std::unordered_map< uint32_t, CComplain* > CComplainMap;

	CListCompat< CSecureRule* >		m_pRules;
	CComplainMap				m_Complains;

	typedef std::set< uint32_t > CAddressMap;
	CAddressMap		m_Cache; // miss cache

	// single IP blocking rules
	typedef std::map< uint32_t, CSecureRule* > CAddressRuleMap;
	CAddressRuleMap	m_pIPRules;

	struct ipv6_compare {
		inline bool operator()(const IN6_ADDR& _Left, const IN6_ADDR& _Right) const throw()
		{
			return ( memcmp( &_Left, &_Right, sizeof( IN6_ADDR ) ) > 0 );
		}
	};

	typedef std::set< IN6_ADDR, ipv6_compare > CAddressIPv6Map;
	CAddressIPv6Map		m_CacheIPv6; // miss cache

	typedef std::map< IN6_ADDR, CSecureRule*, ipv6_compare > CAddressIPv6RuleMap;
	CAddressIPv6RuleMap	m_pIPv6Rules;

// Operations
public:
	POSITION		GetIterator() const;
	CSecureRule*	GetNext(POSITION& pos) const;
	INT_PTR			GetCount() const;
	BOOL			Check(CSecureRule* pRule) const;
	void			Add(CSecureRule* pRule);
	void			Remove(CSecureRule* pRule);
	void			MoveUp(CSecureRule* pRule);
	void			MoveDown(CSecureRule* pRule);

	void			Ban(const IN_ADDR* pAddress, int32_t nBanLength, BOOL bMessage = TRUE, const wchar_t* szComment = NULL);
	void			Ban(const IN6_ADDR* pAddress, int32_t nBanLength, BOOL bMessage = TRUE, const wchar_t* szComment = NULL);
	void			Ban(const CShareazaFile* pFile, int32_t nBanLength, BOOL bMessage = TRUE, const wchar_t* szComment = NULL);

	bool			Complain(const IN_ADDR* pAddress, int32_t nBanLength = ban5Mins, int32_t nExpire = 10, int32_t nCount = 3);
	void			Clear();
	BOOL			IsDenied(const IN_ADDR* pAddress);
	BOOL			IsDenied(const IN6_ADDR* pAddress);
	BOOL			IsDenied(const wchar_t* pszContent);
	BOOL			IsDenied(const CShareazaFile* pFile);
	BOOL			IsDenied(const CQuerySearch* pQuery, const std::wstring& strContent);

	inline  BOOL    IsDeniedComplexCheck(const IN_ADDR* pAddress, const IN_ADDR* pForAddress, BOOL bIncludeSelf = FALSE)
	{
		return Network.IsFirewalledAddress( pAddress, bIncludeSelf ) ||
			   Network.IsReserved( pAddress ) ||
			   ! Network.IsValidAddressFor( pForAddress , pAddress ) ||
			   IsDenied( pAddress );
	}

	inline  BOOL    IsDeniedComplexCheck(const IN6_ADDR* pAddress, const IN6_ADDR* pForAddress, BOOL bIncludeSelf = FALSE)
	{
		return Network.IsFirewalledAddress( pAddress, bIncludeSelf ) ||
			   Network.IsReserved( pAddress ) ||
			   ! Network.IsValidAddressFor( pForAddress , pAddress ) ||
			   IsDenied( pAddress );
	}

	void			Expire();
	BOOL			Load();
	BOOL			Save();
	BOOL			Import(const wchar_t* pszFile);

	// Creates new CLiveList object filled by all security rules
	CLiveList*		GetList() const;

	// Checks the user agent to see if it's a GPL breaker, or other trouble-maker
	// We don't ban them, but also don't offer leaf slots to them.
	BOOL			IsClientBad(const std::wstring& sUserAgent) const;

	// Checks the user agent to see if it's a leecher client, or other banned client
	// Test new releases, and remove block if/when they are fixed.
	BOOL			IsClientBanned(const std::wstring& sUserAgent);

	// Check the other computer's software title against our list of programs
	// not to talk to
	BOOL			IsAgentBlocked(const std::wstring& sUserAgent) const;
	
	// Check the evil's G1/G2 vendor code
	BOOL			IsVendorBlocked(const std::wstring& sVendor) const;

protected:
	CSecureRule*	GetGUID(const GUID& oGUID) const;
	CXMLElement*	ToXML(BOOL bRules = TRUE);
	BOOL			FromXML(CXMLElement* pXML);
	void			ToXML(tinyxml2::XMLElement* pNode);
	bool			FromXML(const tinyxml2::XMLElement* pNode);
};

// An adult filter class, used in searches, chat, etc
class CAdultFilter
{
// Construction
public:
	CAdultFilter();
	~CAdultFilter();

// Attributes
private:
	wchar_t*		m_pszBlockedWords;			// Definitely adult content
	wchar_t*		m_pszDubiousWords;			// Possibly adult content
	wchar_t*		m_pszChildWords;			// Words related to child pornography

// Operations
public:
	void		Load();
	BOOL		IsHitAdult(const wchar_t* pszText) const;		// Does this search result have adult content?
	BOOL		IsSearchFiltered(const wchar_t* pszText) const;	// Check if search is filtered
	BOOL		Censor(std::wstring& sText) const;	// Censor (remove) bad words from a string
	BOOL		IsChildPornography(const wchar_t* pszText) const;
private:
	BOOL		IsFiltered(const wchar_t* pszText) const;
};

extern CAdultFilter AdultFilter;
extern CSecurity Security;
