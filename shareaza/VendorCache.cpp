#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "VendorCache.h"
#include "XML.h"

CVendorCache VendorCache;

//////////////////////////////////////////////////////////////////////
// CVendorCache construction

CVendorCache::CVendorCache() :
	m_pNull( new CVendor() )
{
	// experimental values
	m_pCodeMap.reserve( 83 );
	m_pNameMap.reserve( 83 );
}

CVendorCache::~CVendorCache()
{
	delete m_pNull;
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CVendorCache lookup

CVendorPtr CVendorCache::LookupByName(const wchar_t* pszName) const
{
	assert( pszName );

	if ( ! pszName || ! *pszName )
		return nullptr;

	std::wstring sName( pszName );
	int32_t n = sName.find_first_of( L"/ \t\r\n\\" );
	if ( n > 0 )
		sName = sName.substr( 0,  n  );

	auto it = m_pNameMap.find( sName );
	return ( it != m_pNameMap.end() ) ? it->second : nullptr;
}

//////////////////////////////////////////////////////////////////////
// CVendorCache clear

void CVendorCache::Clear()
{
	for ( const auto& entry : m_pCodeMap )
	{
		delete entry.second;
	}
	m_pCodeMap.clear();
	m_pNameMap.clear();
}

//////////////////////////////////////////////////////////////////////
// CVendorCache load

bool CVendorCache::Load()
{
	std::wstring strPath = Settings.General.Path + L"\\Data\\Vendors.xml";
	CXMLElement* pXML = CXMLElement::FromFile( strPath.c_str(), true );
	bool bSuccess = false;
	
	if ( pXML != nullptr )
	{
		bSuccess = LoadFrom( pXML );
		delete pXML;
	}

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CVendorCache load internal

bool CVendorCache::LoadFrom(const CXMLElement* pXML)
{
	if ( ! pXML->IsNamed( L"vendorCache" ) ) return false;

	for ( auto pos = pXML->GetElements().begin() ; pos != pXML->GetElements().end() ; )
	{
		const CXMLElement* pKey = *pos++;

		if ( pKey->IsNamed( L"vendor" ) )
		{
			CVendor* pVendor = new CVendor();
			
			if ( pVendor->LoadFrom( pKey ) )
			{
				if ( m_pCodeMap.find( pVendor->m_sCode ) != m_pCodeMap.end() )
				{
					delete pVendor;
				}
				else
				{
					m_pCodeMap[  pVendor->m_sCode ] =  pVendor ;
					m_pNameMap[  pVendor->m_sName ] =  pVendor ;
				}
			}
			else
			{
				delete pVendor;
			}
		}
	}
	
	return ! m_pCodeMap.empty();
}

bool CVendorCache::IsExtended(const wchar_t* pszCode) const
{
	assert( pszCode );

	// Find by product name (Server or User-Agent HTTP-headers)
	CVendorPtr pVendor = LookupByName( pszCode );
	if ( ! pVendor )
	{
		// Find by vendor code
		pVendor = Lookup( pszCode );
	}
	if ( pVendor )
		return pVendor->m_bExtended;

	// Unknown vendor code
	return false;
}

//////////////////////////////////////////////////////////////////////
// CVendor construciton

CVendor::CVendor() :
	m_bBrowseFlag	( false ),
	m_bExtended		( false )
{
}

CVendor::CVendor(const wchar_t* pszCode) :
	m_sCode			( pszCode ),
	m_sName			( pszCode ),
	m_bBrowseFlag	( false ),
	m_bExtended		( false )
{
	if ( m_sCode.length() > 4 )
		m_sCode = m_sCode.substr( 0,  4  );
	else
		while ( m_sCode.length() < 4 )
			m_sCode += ' ';
}

//////////////////////////////////////////////////////////////////////
// CVendor load

bool CVendor::LoadFrom(const CXMLElement* pXML)
{
	m_sCode = pXML->GetAttributeValue( L"code" );
	if ( m_sCode.length() != 4 ) return false;

	for ( auto pos = pXML->GetElements().begin() ; pos != pXML->GetElements().end() ; )
	{
		const CXMLElement* pKey = *pos++;

		if ( pKey->IsNamed( L"title" ) )
		{
			if ( m_sName.length() ) return false;
			m_sName = pKey->GetValue();
		}
		else if ( pKey->IsNamed( L"link" ) )
		{
			if ( m_sLink.length() ) return false;
			m_sLink = pKey->GetValue();
		}
		else if ( pKey->IsNamed( L"capability" ) )
		{
			const std::wstring strCap = pKey->GetAttributeValue( L"name" );

			if ( RazaStrICmp( strCap.c_str(), L"htmlhostbrowse" ) == 0 )
			{
				m_bBrowseFlag = true;
			}
			else if ( RazaStrICmp( strCap.c_str(), L"extended" ) == 0 )
			{
				m_bExtended = true;
			}			
		}
	}

	return m_sName.length() > 0;
}
