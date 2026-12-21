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
		return NULL;

	std::wstring sName( pszName );
	int32_t n = sName.find_first_of( L"/ \t\r\n\\" );
	if ( n > 0 )
		sName = sName.substr( 0,  n  );

	CVendorPtr pVendor;
	if ( m_pNameMap.Lookup( sName, pVendor ) )
		return pVendor;
	else
		return NULL;
}

//////////////////////////////////////////////////////////////////////
// CVendorCache clear

void CVendorCache::Clear()
{
	for ( POSITION pos = m_pCodeMap.GetStartPosition() ; pos ; )
	{
		std::wstring strCode;
		CVendorPtr pItem;
		m_pCodeMap.GetNextAssoc( pos, strCode, pItem );
		delete pItem;
	}
	m_pCodeMap.RemoveAll();
	m_pNameMap.RemoveAll();
}

//////////////////////////////////////////////////////////////////////
// CVendorCache load

BOOL CVendorCache::Load()
{
	std::wstring strPath = Settings.General.Path + L"\\Data\\Vendors.xml";
	CXMLElement* pXML = CXMLElement::FromFile( strPath.c_str(), TRUE );
	BOOL bSuccess = FALSE;
	
	if ( pXML != NULL )
	{
		bSuccess = LoadFrom( pXML );
		delete pXML;
		if ( ! bSuccess )
			wprintf( L"Invalid Vendors.xml file\n" );
	}
	else
		wprintf( L"Missed Vendors.xml file\n" );

	return bSuccess;
}

//////////////////////////////////////////////////////////////////////
// CVendorCache load internal

BOOL CVendorCache::LoadFrom(const CXMLElement* pXML)
{
	if ( ! pXML->IsNamed( L"vendorCache" ) ) return FALSE;

	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pKey = pXML->GetNextElement( pos );

		if ( pKey->IsNamed( L"vendor" ) )
		{
			CVendor* pVendor = new CVendor();
			
			if ( pVendor->LoadFrom( pKey ) )
			{
				CVendorPtr pFoo;
				if ( m_pCodeMap.Lookup( pVendor->m_sCode, pFoo ) )
				{
					wprintf( L"Duplicate Vendors.xml code for \"%s\"\n", pVendor->m_sCode.c_str() );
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
				wprintf( L"Invalid Vendors.xml entry\n" );
				delete pVendor;
			}
		}
	}
	
	return m_pCodeMap.GetCount() > 0;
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

BOOL CVendor::LoadFrom(const CXMLElement* pXML)
{
	m_sCode = pXML->GetAttributeValue( L"code" );
	if ( m_sCode.length() != 4 ) return FALSE;

	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pKey = pXML->GetNextElement( pos );

		if ( pKey->IsNamed( L"title" ) )
		{
			if ( m_sName.length() ) return FALSE;
			m_sName = pKey->GetValue();
		}
		else if ( pKey->IsNamed( L"link" ) )
		{
			if ( m_sLink.length() ) return FALSE;
			m_sLink = pKey->GetValue();
		}
		else if ( pKey->IsNamed( L"capability" ) )
		{
			const std::wstring strCap = pKey->GetAttributeValue( L"name" );

			if ( _wcsicmp( strCap.c_str(), L"htmlhostbrowse" ) == 0 )
			{
				m_bBrowseFlag = true;
			}
			else if ( _wcsicmp( strCap.c_str(), L"extended" ) == 0 )
			{
				m_bExtended = true;
			}			
		}
	}

	return m_sName.length() > 0;
}
