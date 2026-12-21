#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "SchemaMember.h"
#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CSchemaMember construction

CSchemaMember::CSchemaMember(CSchema* pSchema)
	: m_bElement	( FALSE )
	, m_bNumeric	( FALSE )
	, m_bGUID		( FALSE )
	, m_bYear		( FALSE )
	, m_bIndexed	( FALSE )
	, m_bSearched	( FALSE )
	, m_bHidden		( FALSE )
	, m_bBoolean	( FALSE )
	, m_nMinOccurs	( 0 )
	, m_nMaxOccurs	( 0 )
	, m_nMaxLength	( 128 )
	, m_bPrompt		( FALSE )
	, m_nFormat		( smfNone )
	, m_nColumnWidth( 60 )
	, m_nColumnAlign( LVCFMT_LEFT )
	, m_pSchema		( pSchema )
{
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember item access

void CSchemaMember::AddItem(const std::wstring& strItem)
{
	if ( strItem.length() )
	{
		for ( POSITION pos = m_pItems.GetHeadPosition(); pos; )
		{
			POSITION posCmp = pos;
			const std::wstring strExisting = m_pItems.GetNext( pos );

			int32_t nCmp = wcscmp( strExisting.c_str(), strItem.c_str() );
			if ( nCmp == 0 )
				// Duplicate
				return;
			else if ( nCmp > 0 )
			{
				m_pItems.InsertBefore( posCmp, strItem );
				return;
			}
		}
		m_pItems.push_back( strItem );
	}
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember value lookup

std::wstring CSchemaMember::GetValueFrom(const CXMLElement* pBase, const wchar_t* pszDefault, BOOL bFormat, BOOL bNoValidation) const
{
	// OPTIMIZE: This could all be done with LPCTSTR pointers instead of CString
	std::wstring strValue;
	
	if ( pBase != NULL )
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
	else if ( pszDefault != NULL )
	{
		strValue = pszDefault;
	}

	if ( ! bNoValidation )
	{
		// validate numeric value, empty if invalid
		if ( m_bNumeric )
		{
			float nNumber = 0.0;
			_stscanf( strValue.c_str(), L"%f", &nNumber );
			if ( nNumber < (float)m_nMinOccurs || nNumber > (float)m_nMaxOccurs )
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bYear )
		{
			int32_t nYear = 0;
			if ( _stscanf( strValue.c_str(), L"%i", &nYear ) != 1 || nYear < 1000 || nYear > 9999 ) 
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bGUID && strValue.length() )
		{
			Hashes::Guid tmp;
			if ( !( Hashes::fromGuid( strValue.c_str(), &tmp[ 0 ] ) && tmp.validate() ) )
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_bBoolean )
		{
			if ( strValue == L"1" ||
				_wcsicmp( strValue.c_str(), L"true" ) == 0 ||
				_wcsicmp( strValue.c_str(), L"yes" ) == 0 )
				strValue = L"true";
			else if ( strValue == L"0" ||
				_wcsicmp( strValue.c_str(), L"false" ) == 0 ||
				_wcsicmp( strValue.c_str(), L"no" ) == 0 )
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
			if ( _stscanf( strValue.c_str(), L"%lu", &nSeconds ) == 1 )
				strValue = std::format( L"{:02}:{:02}",  nSeconds / 60,  nSeconds % 60  );
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfTimeHHMMSSdec )
		{
			float nMinutes = 0;
			if ( _stscanf( strValue.c_str(), L"%f", &nMinutes ) == 1 )
			{
				uint32_t nSeconds = (uint32_t)floor( nMinutes * 60 + 0.5 );
				strValue = std::format( L"{:02}:{:02}:{:02}",  nSeconds / 3600,  ( nSeconds / 60 ) % 60,  nSeconds % 60  );
			}
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfFrequency )
		{
			uint32_t nRate = 0;
			if ( _stscanf( strValue.c_str(), L"%lu", &nRate ) == 1 )
				strValue = std::format( L"{:.1f} kHz",  nRate / 1000.0  );
			else
				strValue = ( pszDefault ? pszDefault : L"" );
		}
		else if ( m_nFormat == smfBitrate )
		{
			BOOL bVariable = wcschr( strValue.c_str(), L'~' ) != NULL;
			uint32_t nBitrate = 0;
			if ( _stscanf( strValue.c_str(), L"%lu", &nBitrate ) == 1 )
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

void CSchemaMember::SetValueTo(CXMLElement* pBase, const std::wstring& strValue, BOOL bFormat) const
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
			switch ( _stscanf( strNewValue.c_str(), L"%lu:%lu:%lu", &a, &b, &c ) )
			{
			case 3:
				strNewValue = std::format( L"{}",  ( a * 3600 + b * 60 + c )  ); // HH:MM:SS -> seconds
				SetValueTo( pBase, strNewValue );
				return;

			case 2:
				strNewValue = std::format( L"{}",  ( a * 60 + b )  ); // MM:SS -> seconds
				SetValueTo( pBase, strNewValue );
				return;

			default:
				; // SS -> seconds
			}
			break;

		case smfTimeHHMMSSdec:

			switch ( _stscanf( strNewValue.c_str(), L"%lu:%lu:%lu", &a, &b, &c ) )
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
			if ( _stscanf( strNewValue.c_str(), L"%f", &f ) == 1 )
			{
				strNewValue = std::format( L"{}",  (uint32_t)( f * 1000 )  ); // kHZ -> Hz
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

BOOL CSchemaMember::LoadSchema(const CXMLElement* pRoot, const CXMLElement* pElement)
{
	m_bElement = _wcsicmp( pElement->GetName().c_str(), L"element" ) == 0;

	m_sName = pElement->GetAttributeValue( L"name", L"" );
	if ( m_sName.empty() ) return FALSE;

	m_sTitle = m_sName;
	m_sTitle[  0 ] =  wchar_t( toupper( m_sTitle[  0  ] ) ) ;

	m_sType = pElement->GetAttributeValue( L"type", L"" );
	ToLower( m_sType );

	m_bNumeric = ( m_sType == L"short" || m_sType == L"int" || m_sType == L"decimal" );
	m_bBoolean = m_sType == L"boolean";
	m_bYear = m_sType == L"year";
	m_bGUID = m_sType == L"guidtype";

	const std::wstring strMinOccurs = pElement->GetAttributeValue( L"minOccurs", L"0" );
	_stscanf( strMinOccurs.c_str(), L"%i", &m_nMinOccurs );
	const std::wstring strMaxOccurs = pElement->GetAttributeValue( L"maxOccurs", L"65536" );
	_stscanf( strMaxOccurs.c_str(), L"%i", &m_nMaxOccurs );
	
	if ( pElement->GetElementCount() )
	{
		return LoadType( pElement->GetFirstElement() );
	}
	else if ( m_sType.length() )
	{
		const CXMLElement* pType = m_pSchema->GetType( pRoot, m_sType.c_str() );
		return pType ? LoadType( pType ) : TRUE;
	}
	else
	{
		return FALSE;
	}
}

BOOL CSchemaMember::LoadType(const CXMLElement* pType)
{
	const std::wstring strName = pType->GetName();

	if ( _wcsicmp( strName.c_str(), L"simpleType" ) &&
		 _wcsicmp( strName.c_str(), L"complexType" ) ) return FALSE;

	m_sType = pType->GetAttributeValue( L"base", L"" );
	ToLower( m_sType );

	m_bNumeric = ( m_sType == L"short" || m_sType == L"int" || m_sType == L"decimal" );
	m_bBoolean = m_sType == L"boolean";
	m_bYear = m_sType == L"year";
	m_bGUID = m_sType == L"guidtype";
	
	for ( POSITION pos = pType->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = pType->GetNextElement( pos );
		const std::wstring strElement = pElement->GetName();

		if ( _wcsicmp( strElement.c_str(), L"enumeration" ) == 0 )
		{
			AddItem( pElement->GetAttributeValue( L"value", L"" ) );
		}
		else if ( _wcsicmp( strElement.c_str(), L"maxInclusive" ) == 0 )
		{
			std::wstring strValue = pElement->GetAttributeValue( L"value", L"0" );
			_stscanf( strValue.c_str(), L"%i", &m_nMaxLength );
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSchemaMember load descriptor

BOOL CSchemaMember::LoadDescriptor(const CXMLElement* pXML)
{
	std::wstring strSearch = pXML->GetAttributeValue( L"search" );
	
	if ( _wcsicmp( strSearch.c_str(), L"generic" ) == 0 )
	{
		m_bIndexed	= TRUE;
		m_bSearched	= TRUE;
	}
	else if ( _wcsicmp( strSearch.c_str(), L"indexed" ) == 0 )
	{
		m_bIndexed = TRUE;
	}
	
	const std::wstring strTitle = m_sTitle;
	m_sTitle.clear();
	
	for ( POSITION pos = pXML->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = pXML->GetNextElement( pos );
		
		if ( pElement->IsNamed( L"display" ) )
		{
			LoadDisplay( pElement );
		}
		else if ( pElement->IsNamed( L"title" ) )
		{
			if ( _wcsicmp( pElement->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0 )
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
			m_sLinkURI	= pElement->GetAttributeValue( L"location" );
			m_sLinkName	= pElement->GetAttributeValue( L"remote" );
		}
	}
	
	if ( m_sTitle.empty() ) m_sTitle = strTitle;
	
	return TRUE;
}

BOOL CSchemaMember::LoadDisplay(const CXMLElement* pDisplay)
{
	std::wstring strFormat	= pDisplay->GetAttributeValue( L"format" );
	std::wstring strWidth	= pDisplay->GetAttributeValue( L"columnWidth" );
	std::wstring strAlign	= pDisplay->GetAttributeValue( L"columnAlign" );
	std::wstring strColumn	= pDisplay->GetAttributeValue( L"defaultColumn" );
	std::wstring strSearch	= pDisplay->GetAttributeValue( L"prompt" );
	std::wstring strHidden	= pDisplay->GetAttributeValue( L"hidden" );	

	if ( _wcsicmp( strHidden.c_str(), L"true" ) == 0 )
	{
		m_bHidden = TRUE;
		strSearch = strColumn = L"false";
	}

	if ( _wcsicmp( strFormat.c_str(), L"timeMMSS" ) == 0 )
		m_nFormat = smfTimeMMSS;
	else if ( _wcsicmp( strFormat.c_str(), L"timeHHMMSSdec" ) == 0 )
		m_nFormat = smfTimeHHMMSSdec;
	else if ( _wcsicmp( strFormat.c_str(), L"bitrate" ) == 0 )
		m_nFormat = smfBitrate;
	else if ( _wcsicmp( strFormat.c_str(), L"frequency" ) == 0 )
		m_nFormat = smfFrequency;
	
	_stscanf( strWidth.c_str(), L"%d", &m_nColumnWidth );
	
	if ( _wcsicmp( strAlign.c_str(), L"left" ) == 0 )
		m_nColumnAlign = LVCFMT_LEFT;
	else if ( _wcsicmp( strAlign.c_str(), L"center" ) == 0 )
		m_nColumnAlign = LVCFMT_CENTER;
	else if ( _wcsicmp( strAlign.c_str(), L"right" ) == 0 )
		m_nColumnAlign = LVCFMT_RIGHT;
	
	if ( _wcsicmp( strColumn.c_str(), L"true" ) == 0 )
	{
		m_pSchema->m_sDefaultColumns += '|';
		m_pSchema->m_sDefaultColumns += m_sName;
		m_pSchema->m_sDefaultColumns += '|';
	}
	
	if ( _wcsicmp( strSearch.c_str(), L"true" ) == 0 )
	{
		m_bPrompt = TRUE;
	}
	
	return TRUE;
}
