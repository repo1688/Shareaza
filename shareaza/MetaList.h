#pragma once

#include "Schema.h"

class CMetaList;
class CMetaItem;
class CXMLElement;
class CAlbumFolder;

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
	CMetaItem*	Add(LPCTSTR pszKey, LPCTSTR pszValue);
	CMetaItem*	Find(LPCTSTR pszKey) const;
	void		Remove(LPCTSTR pszKey);
	void		Shuffle();
	void		Setup(CSchemaPtr pSchema, BOOL bClear = TRUE);
	void		Setup(const CMetaList* pMetaList);				// For copying data from the external list
	void		Combine(const CXMLElement* pXML);
	void		Vote();
	void		CreateLinks();
	void		Clean(int nMaxLength = 128);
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
	CString			m_sKey;
	CString			m_sValue;
	BOOL			m_bValueDefined;
	// Phase 3: CMap<CString,...> → std::map<CString, int>（CString 有 operator<）
	std::map< CString, int > m_pVote;
	BOOL			m_bLink;
	CString			m_sLink;
	CString			m_sLinkName;
	
// Operations
public:
	BOOL			Combine(const CXMLElement* pXML);
	void			Vote();
	BOOL			Limit(int nMaxLength);
	BOOL			CreateLink();
	CAlbumFolder*	GetLinkTarget(BOOL bHTTP = TRUE) const;
	CString			GetMusicBrainzLink() const;

	inline CString GetDisplayValue() const
	{
		if ( m_bLink && m_sLinkName.GetLength() )
			return m_sLinkName;
		return m_sValue;
	}
};
