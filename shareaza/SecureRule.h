#pragma once

class CShareazaFile;
class CQuerySearch;
class CXMLElement;


class CSecureRule
{
public:
	CSecureRule(bool bCreate = true);
	CSecureRule(const CSecureRule& pRule);
	CSecureRule& Assign(const CSecureRule& pRule);
	~CSecureRule();

	typedef enum { srAddress, srContentAny, srContentAll, srContentRegExp, srAddressIPv6 } RuleType;
	enum { srNull, srAccept, srDeny };
	enum { srIndefinite = 0, srSession = 1 };

	RuleType	m_nType;
	uint8_t		m_nAction;
	std::wstring		m_sComment;
	Hashes::Guid	m_pGUID;
	uint32_t		m_nExpire;
	uint32_t		m_nToday;
	uint32_t		m_nEver;
	uint8_t		m_nIP[4];
	uint8_t		m_nMask[4];
	in6_addr	m_nIPv6;
	uint8_t		m_nIPv6PrefixLen;
	wchar_t*		m_pContent;
	uint32_t		m_nContentLength;

	void			Remove();
	void			Reset();
	void			MaskFix();
	bool			IsExpired(uint32_t nNow, bool bSession = false) const;
	bool			Match(const in6_addr* pAddress) const;
	bool			Match(const in_addr* pAddress) const;
	bool			Match(const wchar_t* pszContent) const;
	bool			Match(const CShareazaFile* pFile) const;
	bool			Match(const CQuerySearch* pQuery, const std::wstring& strContent) const;
	void			SetIPv6(const std::wstring& strIPv6);
	void			SetContentWords(const std::wstring& strContent);
	std::wstring			GetContentWords() const;
	CXMLElement*	ToXML();
	bool			FromXML(CXMLElement* pXML);
	bool			FromGnucleusString(std::wstring& str);

};
