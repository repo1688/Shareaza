#pragma once

class CLiveList;
class CShareazaFile;
class CQuerySearch;
class CXMLElement;


class CSecureRule
{
public:
	CSecureRule(BOOL bCreate = TRUE);
	CSecureRule(const CSecureRule& pRule);
	CSecureRule& operator=(const CSecureRule& pRule);
	~CSecureRule();

	typedef enum { srAddress, srContentAny, srContentAll, srContentRegExp, srAddressIPv6 } RuleType;
	enum { srNull, srAccept, srDeny };
	enum { srIndefinite = 0, srSession = 1 };

	RuleType	m_nType;
	BYTE		m_nAction;
	CString		m_sComment;
	GUID		m_pGUID;
	DWORD		m_nExpire;
	DWORD		m_nToday;
	DWORD		m_nEver;
	BYTE		m_nIP[4];
	BYTE		m_nMask[4];
	IN6_ADDR	m_nIPv6;
	BYTE		m_nIPv6PrefixLen;
	TCHAR*		m_pContent;
	DWORD		m_nContentLength;

	void			Remove();
	void			Reset();
	void			MaskFix();
	BOOL			IsExpired(DWORD nNow, BOOL bSession = FALSE) const;
	BOOL			Match(const IN6_ADDR* pAddress) const;
	BOOL			Match(const IN_ADDR* pAddress) const;
	BOOL			Match(LPCTSTR pszContent) const;
	BOOL			Match(const CShareazaFile* pFile) const;
	BOOL			Match(const CQuerySearch* pQuery, const CString& strContent) const;
	void			SetIPv6(const CString& strIPv6);
	void			SetContentWords(const CString& strContent);
	CString			GetContentWords() const;
	void			Serialize(CArchive& ar, int32_t nVersion);
	CXMLElement*	ToXML();
	BOOL			FromXML(CXMLElement* pXML);
	CString			ToGnucleusString() const;
	BOOL			FromGnucleusString(CString& str);

	// Adds new item to CLiveList object
	void			ToList(CLiveList* pLiveList, int32_t nCount, DWORD tNow) const;
};
