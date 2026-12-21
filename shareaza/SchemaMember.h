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

	std::wstring		m_sName;
	std::wstring		m_sType;
	std::wstring		m_sTitle;
	BOOL		m_bElement;
	BOOL		m_bNumeric;
	BOOL		m_bGUID;
	BOOL		m_bYear;
	BOOL		m_bIndexed;
	BOOL		m_bSearched;
	BOOL		m_bHidden;
	BOOL		m_bBoolean;

	int32_t			m_nMinOccurs;
	int32_t			m_nMaxOccurs;
	int32_t			m_nMaxLength;

	BOOL		m_bPrompt;
	Format		m_nFormat;
	int32_t			m_nColumnWidth;
	int32_t			m_nColumnAlign;

	std::wstring		m_sLinkURI;
	std::wstring		m_sLinkName;

	inline POSITION GetItemIterator() const
	{
		if ( m_pItems.empty() ) return NULL;
		auto pIt = new CListCompat<std::wstring>::const_iterator( m_pItems.begin() );
		return (POSITION)pIt;
	}
	inline std::wstring GetNextItem(POSITION& pos) const
	{
		auto pIt = (CListCompat<std::wstring>::const_iterator*)pos;
		std::wstring val = *(*pIt);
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
	std::wstring		GetValueFrom(const CXMLElement* pElement, const wchar_t* pszDefault = NULL, BOOL bFormat = FALSE, BOOL bNoValidation = FALSE) const;
	void		SetValueTo(CXMLElement* pBase, const std::wstring& strValue = std::wstring(), BOOL bFormat = FALSE) const;

protected:
	CSchema*			m_pSchema;
	CListCompat< std::wstring >	m_pItems;

	void		AddItem(const std::wstring& strItem);
	BOOL		LoadType(const CXMLElement* pType);
	BOOL		LoadDisplay(const CXMLElement* pXML);

private:
	CSchemaMember(const CSchemaMember&);
	CSchemaMember& operator=(const CSchemaMember&);
};

typedef const CSchemaMember* CSchemaMemberPtr;

typedef CListCompat< CSchemaMemberPtr > CSchemaMemberList;
