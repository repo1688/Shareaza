#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "SchemaMember.h"
#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CSchemaMember construction

CSchemaMember::CSchemaMember(CSchema* pSchema)
	: m_bElement	( false )
	, m_bNumeric	( false )
	, m_bGUID		( false )
	, m_bYear		( false )
	, m_bIndexed	( false )
	, m_bSearched	( false )
	, m_bHidden		( false )
	, m_bBoolean	( false )
	, m_nMinOccurs	( 0 )
	, m_nMaxOccurs	( 0 )
	, m_nMaxLength	( 128 )
	, m_bPrompt		( false )
	, m_nFormat		( smfNone )
	, m_nColumnAlign( AlignLeft )
	, m_pSchema		( pSchema )
{
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember item access

void CSchemaMember::AddItem(const std::wstring& strItem)
{
	if ( strItem.length() )
	{
		for ( auto it = m_pItems.begin(); it != m_pItems.end(); ++it )
		{
			int32_t nCmp = wcscmp( it->c_str(), strItem.c_str() );
			if ( nCmp == 0 )
				// Duplicate
				return;
			else if ( nCmp > 0 )
			{
				m_pItems.insert( it, strItem );
				return;
			}
		}
		m_pItems.push_back( strItem );
	}
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember value lookup

std::wstring CSchemaMember::GetValueFrom(const CXMLElement* pBase, const wchar_t* pszDefault, bool bFormat, bool bNoValidation) const
{
	// OPTIMIZE: This could all be done with LPCTSTR pointers instead of CString
	std::wstring strValue;
	
	if ( pBase != nullptr )
	{
		if ( const CXMLElement* pElement = pBase->GetElementByName( m_sName.c_str() ) )
		{
			strValue = pElement->GetValue();
		}
		else
		{
			strValue = pBase->GetAttributeValue( m_sName.c_str(), pszDefault );
		}
	}
	else if ( pszDefault != nullptr )
	{
		strValue = pszDefault;
	}

	if ( ! bNoValidation )
	{
		// validate numeric value, empty if invalid
		if ( m_bNumeric )
		{
			float nNumber = 0.0;
			std::swscanf( strValue.c_str(), L"%f", &nNumber );
			if ( nNumber < (float)m_nMinOccurs || nNumber > (float)m_nMaxOccurs )
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bYear )
		{
			int32_t nYear = 0;
			if ( std::swscanf( strValue.c_str(), L"%i", &nYear ) != 1 || nYear < 1000 || nYear > 9999 ) 
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bGUID && strValue.length() )
		{
			Hashes::Guid tmp;
			if ( !( Hashes::fromGuid( &tmp[ 0 ], strValue.c_str() ) && tmp.validate() ) )
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bBoolean )
		{
			if ( strValue == L"1" ||
				RazaStrICmp( strValue.c_str(), L"true" ) == 0 ||
				RazaStrICmp( strValue.c_str(), L"yes" ) == 0 )
				strValue = L"true";
			else if ( strValue == L"0" ||
				RazaStrICmp( strValue.c_str(), L"false" ) == 0 ||
				RazaStrICmp( strValue.c_str(), L"no" ) == 0 )
				strValue = L"false";
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
	}

	if ( strValue.empty() ) return std::wstring();

	if ( bFormat && m_bNumeric && strValue != NO_VALUE && strValue != MULTI_VALUE ) 
	{
		if ( m_nFormat == smfTimeMMSS )
		{
			uint32_t nSeconds = 0;
			if ( std::swscanf( strValue.c_str(), L"%lu", &nSeconds ) == 1 )
				strValue = std::format( L"{:02}:{:02}",  nSeconds / 60,  nSeconds % 60  );
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfTimeHHMMSSdec )
		{
			float nMinutes = 0;
			if ( std::swscanf( strValue.c_str(), L"%f", &nMinutes ) == 1 )
			{
				uint32_t nSeconds = static_cast< uint32_t >( std::floor( nMinutes * 60 + 0.5 ) );
				strValue = std::format( L"{:02}:{:02}:{:02}",  nSeconds / 3600,  ( nSeconds / 60 ) % 60,  nSeconds % 60  );
			}
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfFrequency )
		{
			uint32_t nRate = 0;
			if ( std::swscanf( strValue.c_str(), L"%lu", &nRate ) == 1 )
				strValue = std::format( L"{:.1f} kHz",  nRate / 1000.0  );
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfBitrate )
		{
			bool bVariable = wcschr( strValue.c_str(), L'~' ) != nullptr;
			uint32_t nBitrate = 0;
			if ( std::swscanf( strValue.c_str(), L"%lu", &nBitrate ) == 1 )
			{
				if ( bVariable )
					strValue = std::format( L"{}k~", nBitrate );
				else
					strValue = std::format( L"{}k", nBitrate );
			}
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
	}
	
	return strValue;
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember value set

void CSchemaMember::SetValueTo(CXMLElement* pBase, const std::wstring& strValue, bool bFormat) const
{
	if ( CXMLElement* pElement = pBase->GetElementByName( m_sName.c_str() ) )
	{
		if ( m_bElement && ! strValue.empty() )
			pElement->SetValue( strValue );
		else
			pElement->Delete();
	}
	else if ( m_bElement && ! strValue.empty() )
	{
		pBase->AddElement( m_sName.c_str() )->SetValue( strValue.c_str() );
	}

	if ( bFormat && m_bNumeric )
	{
		std::wstring strNewValue = strValue;
		strNewValue.erase( 0, strNewValue.find_first_not_of( L" \t\r\n" ) ), strNewValue.erase( strNewValue.find_last_not_of( L" \t\r\n" ) + 1 );
		uint32_t a, b, c;
		float f;
		switch ( m_nFormat )
		{
		case smfTimeMMSS:
			switch ( std::swscanf( strNewValue.c_str(), L"%lu:%lu:%lu", &a, &b, &c ) )
			{
			case 3:
				strNewValue = std::to_wstring( ( a * 3600 + b * 60 + c ) ); // HH:MM:SS -> seconds
				SetValueTo( pBase, strNewValue );
				return;

			case 2:
				strNewValue = std::to_wstring( ( a * 60 + b ) ); // MM:SS -> seconds
				SetValueTo( pBase, strNewValue );
				return;

			default:
				; // SS -> seconds
			}
			break;

		case smfTimeHHMMSSdec:

			switch ( std::swscanf( strNewValue.c_str(), L"%lu:%lu:%lu", &a, &b, &c ) )
			{
			case 3:
				strNewValue = std::format( L"{:f}",  (float)( a * 3600 + b * 60 + c ) / 60  ); // HH:MM:SS -> minutes
				SetValueTo( pBase, strNewValue );
				return;

			case 2:
				strNewValue = std::format( L"{:f}",  (float)( a * 60 + b ) / 60  ); // MM:SS -> minutes
				SetValueTo( pBase, strNewValue );
				return;

			case 1:
				strNewValue = std::format( L"{:f}",  (float)( a ) / 60  ); // SS -> minutes
				SetValueTo( pBase, strNewValue );
				return;
			}
			break;
		
		case smfFrequency:
			strNewValue.erase( strNewValue.find_last_not_of( L"kHz" ) + 1 );
			if ( std::swscanf( strNewValue.c_str(), L"%f", &f ) == 1 )
			{
				strNewValue = std::to_wstring( (uint32_t)( f * 1000 ) ); // kHZ -> Hz
				SetValueTo( pBase, strNewValue );
				return;
			}
			break;

		default:
			;
		}
	}

	if ( CXMLAttribute* pAttribute = pBase->GetAttribute( m_sName.c_str() ) )
	{
		if ( ! m_bElement && ! strValue.empty() )
			pAttribute->SetValue( strValue );
		else
			pAttribute->Delete();
	}
	else if ( ! m_bElement && ! strValue.empty() )
	{
		pBase->AddAttribute( m_sName.c_str(), strValue.c_str() );
	}
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember load schema

bool CSchemaMember::LoadSchema(const CXMLElement* pRoot, const CXMLElement* pElement)
{
	m_bElement = RazaStrICmp( pElement->GetName().c_str(), L"element" ) == 0;

	m_sName = pElement->GetAttributeValue( L"name", L"" );
	if ( m_sName.empty() ) return false;

	m_sTitle = m_sName;
	m_sTitle[  0 ] =  wchar_t( toupper( m_sTitle[  0  ] ) ) ;

	m_sType = pElement->GetAttributeValue( L"type", L"" );
	ToLower( m_sType );

	m_bNumeric = ( m_sType == L"short" || m_sType == L"int" || m_sType == L"decimal" );
	m_bBoolean = m_sType == L"boolean";
	m_bYear = m_sType == L"year";
	m_bGUID = m_sType == L"guidtype";

	const std::wstring strMinOccurs = pElement->GetAttributeValue( L"minOccurs", L"0" );
	std::swscanf( strMinOccurs.c_str(), L"%i", &m_nMinOccurs );
	const std::wstring strMaxOccurs = pElement->GetAttributeValue( L"maxOccurs", L"65536" );
	std::swscanf( strMaxOccurs.c_str(), L"%i", &m_nMaxOccurs );
	
	if ( pElement->GetElementCount() )
	{
		return LoadType( pElement->GetFirstElement() );
	}
	else if ( m_sType.length() )
	{
		const CXMLElement* pType = m_pSchema->GetType( pRoot, m_sType.c_str() );
		return pType ? LoadType( pType ) : true;
	}
	else
	{
		return false;
	}
}

bool CSchemaMember::LoadType(const CXMLElement* pType)
{
	const std::wstring strName = pType->GetName();

	if ( RazaStrICmp( strName.c_str(), L"simpleType" ) &&
		 RazaStrICmp( strName.c_str(), L"complexType" ) ) return false;

	m_sType = pType->GetAttributeValue( L"base", L"" );
	ToLower( m_sType );

	m_bNumeric = ( m_sType == L"short" || m_sType == L"int" || m_sType == L"decimal" );
	m_bBoolean = m_sType == L"boolean";
	m_bYear = m_sType == L"year";
	m_bGUID = m_sType == L"guidtype";
	
	for ( auto pos = pType->GetElements().begin() ; pos != pType->GetElements().end() ; )
	{
		const CXMLElement* pElement = *pos++;
		const std::wstring strElement = pElement->GetName();

		if ( RazaStrICmp( strElement.c_str(), L"enumeration" ) == 0 )
		{
			AddItem( pElement->GetAttributeValue( L"value", L"" ) );
		}
		else if ( RazaStrICmp( strElement.c_str(), L"maxInclusive" ) == 0 )
		{
			std::wstring strValue = pElement->GetAttributeValue( L"value", L"0" );
			std::swscanf( strValue.c_str(), L"%i", &m_nMaxLength );
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember load descriptor

bool CSchemaMember::LoadDescriptor(const CXMLElement* pXML)
{
	std::wstring strSearch = pXML->GetAttributeValue( L"search" );
	
	if ( RazaStrICmp( strSearch.c_str(), L"generic" ) == 0 )
	{
		m_bIndexed	= true;
		m_bSearched	= true;
	}
	else if ( RazaStrICmp( strSearch.c_str(), L"indexed" ) == 0 )
	{
		m_bIndexed = true;
	}
	
	const std::wstring strTitle = m_sTitle;
	m_sTitle.clear();
	
	for ( auto pos = pXML->GetElements().begin() ; pos != pXML->GetElements().end() ; )
	{
		const CXMLElement* pElement = *pos++;
		
		if ( pElement->IsNamed( L"display" ) )
		{
			LoadDisplay( pElement );
		}
		else if ( pElement->IsNamed( L"title" ) )
		{
			if ( RazaStrICmp( pElement->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0 )
			{
				m_sTitle = pElement->GetValue();
			}
			else if ( m_sTitle.empty() )
			{
				m_sTitle = pElement->GetValue();
			}
		}
		else if ( pElement->IsNamed( L"link" ) )
		{
		}
	}
	
	if ( m_sTitle.empty() ) m_sTitle = strTitle;
	
	return true;
}

bool CSchemaMember::LoadDisplay(const CXMLElement* pDisplay)
{
	std::wstring strFormat	= pDisplay->GetAttributeValue( L"format" );
	std::wstring strWidth	= pDisplay->GetAttributeValue( L"columnWidth" );
	std::wstring strAlign	= pDisplay->GetAttributeValue( L"columnAlign" );
	std::wstring strColumn	= pDisplay->GetAttributeValue( L"defaultColumn" );
	std::wstring strSearch	= pDisplay->GetAttributeValue( L"prompt" );
	std::wstring strHidden	= pDisplay->GetAttributeValue( L"hidden" );	

	if ( RazaStrICmp( strHidden.c_str(), L"true" ) == 0 )
	{
		m_bHidden = true;
		strSearch = strColumn = L"false";
	}

	if ( RazaStrICmp( strFormat.c_str(), L"timeMMSS" ) == 0 )
		m_nFormat = smfTimeMMSS;
	else if ( RazaStrICmp( strFormat.c_str(), L"timeHHMMSSdec" ) == 0 )
		m_nFormat = smfTimeHHMMSSdec;
	else if ( RazaStrICmp( strFormat.c_str(), L"bitrate" ) == 0 )
		m_nFormat = smfBitrate;
	else if ( RazaStrICmp( strFormat.c_str(), L"frequency" ) == 0 )
		m_nFormat = smfFrequency;
	
	if ( RazaStrICmp( strAlign.c_str(), L"left" ) == 0 )
		m_nColumnAlign = AlignLeft;
	else if ( RazaStrICmp( strAlign.c_str(), L"center" ) == 0 )
		m_nColumnAlign = AlignCenter;
	else if ( RazaStrICmp( strAlign.c_str(), L"right" ) == 0 )
		m_nColumnAlign = AlignRight;
	
	if ( RazaStrICmp( strColumn.c_str(), L"true" ) == 0 )
	{
	}
	
	if ( RazaStrICmp( strSearch.c_str(), L"true" ) == 0 )
	{
		m_bPrompt = true;
	}
	
	return true;
}
