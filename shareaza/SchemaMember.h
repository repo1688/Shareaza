#pragma once

class CSchema;
class CXMLElement;


class CSchemaMember
{
public:
	CSchemaMember(CSchema* pSchema);

	enum Format
	{
		smfNone, smfTimeMMSS, smfBitrate, smfFrequency, smfTimeHHMMSSdec
	};

	CString		m_sName;
	CString		m_sType;
	CString		m_sTitle;
	BOOL		m_bElement;
	BOOL		m_bNumeric;
	BOOL		m_bGUID;
	BOOL		m_bYear;
	BOOL		m_bIndexed;
	BOOL		m_bSearched;
	BOOL		m_bHidden;
	BOOL		m_bBoolean;

	int			m_nMinOccurs;
	int			m_nMaxOccurs;
	int			m_nMaxLength;

	BOOL		m_bPrompt;
	Format		m_nFormat;
	int			m_nColumnWidth;
	int			m_nColumnAlign;

	CString		m_sLinkURI;
	CString		m_sLinkName;

	inline POSITION GetItemIterator() const
	{
		if ( m_pItems.empty() ) return NULL;
		auto pIt = new CListCompat<CString>::const_iterator( m_pItems.begin() );
		return (POSITION)pIt;
	}
	inline CString GetNextItem(POSITION& pos) const
	{
		auto pIt = (CListCompat<CString>::const_iterator*)pos;
		CString val = *(*pIt);
		++(*pIt);
		if ( *pIt == m_pItems.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}
	inline INT_PTR GetItemCount() const { return m_pItems.size(); }
	inline bool IsEqual(CSchemaPtr pSchema) const { return ( pSchema == m_pSchema ); }

	BOOL		LoadSchema(const CXMLElement* pRoot, const CXMLElement* pElement);
	BOOL		LoadDescriptor(const CXMLElement* pXML);
	CString		GetValueFrom(const CXMLElement* pElement, LPCTSTR pszDefault = NULL, BOOL bFormat = FALSE, BOOL bNoValidation = FALSE) const;
	void		SetValueTo(CXMLElement* pBase, const CString& strValue = CString(), BOOL bFormat = FALSE) const;

protected:
	CSchema*			m_pSchema;
	CListCompat< CString >	m_pItems;

	void		AddItem(const CString& strItem);
	BOOL		LoadType(const CXMLElement* pType);
	BOOL		LoadDisplay(const CXMLElement* pXML);

private:
	CSchemaMember(const CSchemaMember&);
	CSchemaMember& operator=(const CSchemaMember&);
};

typedef const CSchemaMember* CSchemaMemberPtr;

typedef CListCompat< CSchemaMemberPtr > CSchemaMemberList;

#ifdef _WIN64

template<>
AFX_INLINE UINT AFXAPI HashKey( CSchemaMemberPtr key )
{
	return HashKey< __int64 >( (__int64)key );
}

#endif // _WIN64
