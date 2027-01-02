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
	bool		m_bElement;
	bool		m_bNumeric;
	bool		m_bGUID;
	bool		m_bYear;
	bool		m_bIndexed;
	bool		m_bSearched;
	bool		m_bHidden;
	bool		m_bBoolean;

	int32_t			m_nMinOccurs;
	int32_t			m_nMaxOccurs;
	int32_t			m_nMaxLength;

	bool		m_bPrompt;
	Format		m_nFormat;
	enum ColumnAlign : int32_t { AlignLeft = 0, AlignCenter = 1, AlignRight = 2 };
	ColumnAlign		m_nColumnAlign;


	const std::list< std::wstring >& GetItems() const { return m_pItems; }
	inline intptr_t GetItemCount() const { return m_pItems.size(); }
	inline bool IsEqual(CSchemaPtr pSchema) const { return ( pSchema == m_pSchema ); }

	bool		LoadSchema(const CXMLElement* pRoot, const CXMLElement* pElement);
	bool		LoadDescriptor(const CXMLElement* pXML);
	std::wstring		GetValueFrom(const CXMLElement* pElement, const wchar_t* pszDefault = nullptr, bool bFormat = false, bool bNoValidation = false) const;
	void		SetValueTo(CXMLElement* pBase, const std::wstring& strValue = std::wstring(), bool bFormat = false) const;

protected:
	CSchema*			m_pSchema;
	std::list< std::wstring >	m_pItems;

	void		AddItem(const std::wstring& strItem);
	bool		LoadType(const CXMLElement* pType);
	bool		LoadDisplay(const CXMLElement* pXML);

private:
	CSchemaMember(const CSchemaMember&);
};

typedef const CSchemaMember* CSchemaMemberPtr;

typedef std::list< CSchemaMemberPtr > CSchemaMemberList;
