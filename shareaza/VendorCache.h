#pragma once

class CVendor;
class CXMLElement;

typedef const CVendor* CVendorPtr;


class CVendorCache
{
public:
	CVendorCache();
	~CVendorCache();

	CVendorPtr		m_pNull;

	// Lookup 4-bytes vendor code (ASCII without terminating null)
	inline CVendorPtr Lookup(const char* pszCode) const
	{
		assert( pszCode );
		if ( pszCode && pszCode[ 0 ] && pszCode[ 1 ] && pszCode[ 2 ] && pszCode[ 3 ] )
		{
			const wchar_t szCode[5] = { (wchar_t)pszCode[0], (wchar_t)pszCode[1], (wchar_t)pszCode[2], (wchar_t)pszCode[3], 0 };
			auto it = m_pCodeMap.find( szCode );
			return ( it != m_pCodeMap.end() ) ? it->second : nullptr;
		}
		return nullptr;
	}

	// Lookup 4-chars vendor code (with terminating null)
	inline CVendorPtr Lookup(const wchar_t* pszCode) const
	{
		assert( pszCode );
		if ( pszCode && pszCode[0] && pszCode[1] && pszCode[2] && pszCode[3] && ! pszCode[4] )
		{
			auto it = m_pCodeMap.find( pszCode );
			return ( it != m_pCodeMap.end() ) ? it->second : nullptr;
		}
		return nullptr;
	}

	// Lookup by code or by name
	CVendorPtr		LookupByName(const wchar_t* pszName) const;

	// Load data from Vendors.xml
	bool			Load();

	// Is specified vendor a Shareaza-powered vendor?
	bool			IsExtended(const wchar_t* pszCode) const;

protected:
	typedef std::unordered_map<std::wstring, CVendorPtr, StringHashI, StringEqualI> CVendorMap;

	// Vendor code map
	CVendorMap m_pCodeMap;
	// Name map
	CVendorMap m_pNameMap;

	void			Clear();
	bool			LoadFrom(const CXMLElement* pXML);
};


class CVendor
{
public:
	CVendor();
	CVendor(const wchar_t* pszCode);

	std::wstring		m_sCode;
	std::wstring		m_sName;
	std::wstring		m_sLink;
	bool		m_bBrowseFlag;		// Supports browsing
	bool		m_bExtended;		// Shareaza-powered

protected:
	bool		LoadFrom(const CXMLElement* pXML);

	friend class CVendorCache;
};

extern CVendorCache VendorCache;
