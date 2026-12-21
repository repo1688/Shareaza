#pragma once

#include "Schema.h"

class CMetaList;
class CMetaItem;
class CXMLElement;

class CMetaList  
{
// Construction
public:
	CMetaList();
	virtual ~CMetaList();

// Attributes
protected:
	CListCompat< CMetaItem* >	m_pItems;
	BOOL				m_bMusicBrainz;

// Operations
public:
	void		Clear();
	CMetaItem*	Add(const wchar_t* pszKey, const wchar_t* pszValue);
	CMetaItem*	Find(const wchar_t* pszKey) const;
	void		Remove(const wchar_t* pszKey);
	void		Shuffle();
	void		Setup(CSchemaPtr pSchema, BOOL bClear = TRUE);
	void		Setup(const CMetaList* pMetaList);				// For copying data from the external list
	void		Combine(const CXMLElement* pXML);
	void		Vote();
	void		CreateLinks();
	void		Clean(int32_t nMaxLength = 128);
	BOOL		IsMusicBrainz() const;

// Inline Operations
public:
	inline POSITION GetIterator() const
	{
		return m_pItems.GetHeadPosition();
	}

	inline CMetaItem* GetNext(POSITION& pos) const
	{
		return pos ? m_pItems.GetNext( pos ) : NULL;
	}

	inline INT_PTR GetCount() const
	{
		return m_pItems.size();
	}

	inline CMetaItem* GetFirst() const
	{
		return m_pItems.empty() ? NULL : m_pItems.GetHead();
	}

};


class CMetaItem
{
// Construction
public:
	CMetaItem(CSchemaMemberPtr pMember = NULL);

// Attributes
public:
	CSchemaMemberPtr m_pMember;
	std::wstring			m_sKey;
	std::wstring			m_sValue;
	BOOL			m_bValueDefined;
	// Phase 3: CMap<CString,...> → std::map<CString, int>（CString 有 operator<）
	std::map< std::wstring, int32_t > m_pVote;
	BOOL			m_bLink;
	std::wstring			m_sLink;
	std::wstring			m_sLinkName;
	
// Operations
public:
	BOOL			Combine(const CXMLElement* pXML);
	void			Vote();
	BOOL			Limit(int32_t nMaxLength);
	BOOL			CreateLink();
	std::wstring			GetMusicBrainzLink() const;

	inline std::wstring GetDisplayValue() const
	{
		if ( m_bLink && m_sLinkName.length() )
			return m_sLinkName;
		return m_sValue;
	}
};
