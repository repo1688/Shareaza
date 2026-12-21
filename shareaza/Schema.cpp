#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "SchemaMember.h"
#include "SchemaChild.h"

#define ID_SCHEMA_MENU_MIN	35000
#include "XML.h"


//////////////////////////////////////////////////////////////////////
// CSchema construction

CSchema::CSchema()
	: m_nType			( stFile )
	, m_nAvailability	( saDefault )
	, m_bPrivate		( FALSE )
{
	m_pTypeFilters.reserve( 127 );
}

CSchema::~CSchema()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CSchema member access

POSITION CSchema::GetFilterIterator() const
{
	return m_pTypeFilters.GetStartPosition();
}

void CSchema::GetNextFilter(POSITION& pos, std::wstring& sType, BOOL& bResult) const
{
	m_pTypeFilters.GetNextAssoc( pos, sType, bResult );
}

BOOL CSchema::FilterType(const wchar_t* pszFile) const
{
	if ( m_pTypeFilters.empty() )
		return FALSE;

	const wchar_t* pszExt = PathFindExtension( pszFile );
	if ( ! *pszExt )
		return FALSE;

	BOOL bValue;
	return m_pTypeFilters.Lookup( pszExt + 1, bValue ) ? bValue : FALSE;
}

std::wstring CSchema::GetFilterSet() const
{
	std::wstring sFilters = L"|";
	for ( POSITION pos = m_pTypeFilters.GetStartPosition(); pos; )
	{
		std::wstring sType;
		BOOL bResult;
		m_pTypeFilters.GetNextAssoc( pos, sType, bResult );
		if ( bResult )
		{
			sFilters += sType;
			sFilters += L'|';
		}
	}
	for ( auto& ch : sFilters ) ch = towlower( ch );
	return sFilters;
}

POSITION CSchema::GetMemberIterator() const
{
	return m_pMembers.GetHeadPosition();
}

CSchemaMemberPtr CSchema::GetNextMember(POSITION& pos) const
{
	return m_pMembers.GetNext( pos );
}

CSchemaMemberPtr CSchema::GetMember(const wchar_t* pszName) const
{
	if ( ! pszName || ! *pszName ) return NULL;

	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		CSchemaMemberPtr pMember = m_pMembers.GetNext( pos );
		if ( _wcsicmp( pMember->m_sName.c_str(), pszName ) == 0 ) return pMember;
	}
	return NULL;
}

CSchemaMember* CSchema::GetWritableMember(const wchar_t* pszName) const
{
	if ( !pszName || !*pszName ) return NULL;

	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos; )
	{
		CSchemaMember* pMember = m_pMembers.GetNext( pos );
		if ( _wcsicmp( pMember->m_sName.c_str(), pszName ) == 0 ) return pMember;
	}
	return NULL;
}

INT_PTR CSchema::GetMemberCount() const
{
	return m_pMembers.size();
}

std::wstring CSchema::GetFirstMemberName() const
{
	if ( m_pMembers.size() )
	{
		CSchemaMemberPtr pMember = m_pMembers.GetHead();
		return pMember->m_sName;
	}

	return std::wstring( L"title" );
}

//////////////////////////////////////////////////////////////////////
// CSchema clear

void CSchema::Clear()
{
	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		delete m_pMembers.GetNext( pos );
	}

	for ( POSITION pos = m_pContains.GetHeadPosition() ; pos ; )
	{
		delete m_pContains.GetNext( pos );
	}

	m_pMembers.clear();
	m_pContains.clear();
}

//////////////////////////////////////////////////////////////////////
// CSchema load

BOOL CSchema::Load(const wchar_t* pszFile)
{
	std::wstring strFile( pszFile );
	PathRemoveExtension( &strFile[0] );
	strFile.resize( wcslen( strFile.c_str() ) );

	if ( ! LoadSchema( ( strFile + L".xsd" ).c_str() ) ) return FALSE;
	
	LoadDescriptor( ( strFile + L".xml" ).c_str() );

	if ( m_sTitle.empty() )
	{
		m_sTitle = m_sSingular;
		m_sTitle[  0 ] =  wchar_t( toupper( m_sTitle[  0  ] ) ) ;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSchema load schema

BOOL CSchema::LoadSchema(const wchar_t* pszFile)
{
	const CXMLElement* pRoot = CXMLElement::FromFile( pszFile );
	if ( NULL == pRoot ) return FALSE;

	BOOL bResult = FALSE;

	m_sURI = pRoot->GetAttributeValue( L"targetNamespace", L"" );

	const CXMLElement* pPlural = pRoot->GetElementByName( L"element" );

	if ( pPlural && m_sURI.length() )
	{
		m_sPlural = pPlural->GetAttributeValue( L"name" );

		const CXMLElement* pComplexType = pPlural->GetFirstElement();
		
		if ( pComplexType && pComplexType->IsNamed( L"complexType" ) && m_sPlural.length() )
		{
			const CXMLElement* pElement = pComplexType->GetFirstElement();

			if ( pElement && pElement->IsNamed( L"element" ) )
			{
				m_sSingular = pElement->GetAttributeValue( L"name" );

				if ( pElement->GetElementCount() )
				{
					bResult = LoadPrimary( pRoot, pElement->GetFirstElement() );
				}
				else
				{
					const std::wstring strType = pElement->GetAttributeValue( L"type" );
					bResult = LoadPrimary( pRoot, GetType( pRoot, strType.c_str() ) );
				}

				if ( m_sSingular.empty() ) bResult = FALSE;
			}
		}
	}
	
	if ( const CXMLElement* pMapping = pRoot->GetElementByName( L"mapping" ) )
	{
		for ( POSITION pos = pMapping->GetElementIterator() ; pos ; )
		{
			if ( const CXMLElement* pNetwork = pMapping->GetNextElement( pos ) )
			{
				BOOL bFound = pNetwork->IsNamed( L"network" );

				const std::wstring strName = pNetwork->GetAttributeValue( L"name" );
				if ( ! bFound || strName != L"ed2k" )
					continue;
				else
				{
					m_sDonkeyType = pNetwork->GetAttributeValue( L"value" );
					break;
				}
			}
		}
	}

	delete pRoot;
	
	return bResult;
}

BOOL CSchema::LoadPrimary(const CXMLElement* pRoot, const CXMLElement* pType)
{
	if ( ! pRoot || ! pType ) return FALSE;
	
	if ( ! pType->IsNamed( L"complexType" ) &&
		 ! pType->IsNamed( L"all" ) ) return FALSE;

	for ( POSITION pos = pType->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement	= pType->GetNextElement( pos );
		const std::wstring strElement = pElement->GetName();

		if ( _wcsicmp( strElement.c_str(), L"attribute" ) == 0 ||
			 _wcsicmp( strElement.c_str(), L"element" ) == 0 )
		{
			CSchemaMember* pMember = new CSchemaMember( this );

			if ( pMember->LoadSchema( pRoot, pElement ) )
			{
				m_pMembers.push_back( pMember );
			}
			else
			{
				delete pMember;
				return FALSE;
			}
		}
		else if ( _wcsicmp( strElement.c_str(), L"all" ) == 0 )
		{
			if ( ! LoadPrimary( pRoot, pElement ) ) return FALSE;
		}
	}

	return TRUE;
}

const CXMLElement* CSchema::GetType(const CXMLElement* pRoot, const wchar_t* pszName) const
{
	if ( ! pszName || ! *pszName ) return NULL;

	for ( POSITION pos = pRoot->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = pRoot->GetNextElement( pos );

		const std::wstring strElement = pElement->GetName();

		if ( _wcsicmp( strElement.c_str(), L"simpleType" ) == 0 ||
			 _wcsicmp( strElement.c_str(), L"complexType" ) == 0 )
		{
			if ( _wcsicmp( pElement->GetAttributeValue( L"name", L"?" ).c_str(), pszName ) == 0 )
			{
				return pElement;
			}
		}
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CSchema load descriptor

BOOL CSchema::LoadDescriptor(const wchar_t* pszFile)
{
	CXMLElement* pRoot = CXMLElement::FromFile( pszFile );
	if ( NULL == pRoot ) return FALSE;
	
	if ( ! CheckURI( pRoot->GetAttributeValue( L"location" ).c_str() ) ||
		 ! pRoot->IsNamed( L"schemaDescriptor" ) )
	{
		delete pRoot;
		return FALSE;
	}
	
	for ( POSITION pos = pRoot->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pElement = pRoot->GetNextElement( pos );
		
		if ( pElement->IsNamed( L"object" ) )
		{
			const std::wstring strType = pElement->GetAttributeValue( L"type" );
			if ( _wcsicmp( strType.c_str(), L"file" ) == 0 )
				m_nType = stFile;
			else if ( _wcsicmp( strType.c_str(), L"folder" ) == 0 || _wcsicmp( strType.c_str(), L"album" ) == 0 )
				m_nType = stFolder;
			
			const std::wstring strAvailability = pElement->GetAttributeValue( L"availability" );
			if ( _wcsicmp( strAvailability.c_str(), L"system" ) == 0 )
				m_nAvailability = saSystem;
			else if ( _wcsicmp( strAvailability.c_str(), L"advanced" ) == 0 )
				m_nAvailability = saAdvanced;
			else
				m_nAvailability = saDefault;
			
			if ( pElement->GetAttribute( L"private" ) ) m_bPrivate = TRUE;
		}
		else if ( pElement->IsNamed( L"titles" ) )
		{
			LoadDescriptorTitles( pElement );
		}
		else if ( pElement->IsNamed( L"members" ) )
		{
			LoadDescriptorMembers( pElement );
		}
		else if ( pElement->IsNamed( L"extends" ) )
		{
			LoadDescriptorExtends( pElement );
		}
		else if ( pElement->IsNamed( L"contains" ) )
		{
			LoadDescriptorContains( pElement );
		}
		else if ( pElement->IsNamed( L"typeFilter" ) )
		{
			LoadDescriptorTypeFilter( pElement );
		}
		else if ( pElement->IsNamed( L"headerContent" ) )
		{
			LoadDescriptorHeaderContent( pElement );
		}
		else if ( pElement->IsNamed( L"viewContent" ) )
		{
			LoadDescriptorViewContent( pElement );
		}/* // ToDo: Add this to schemas
		else if ( pElement->IsNamed( _T("donkeyType") ) )
		{
			LoadDescriptorDonkeyType( pElement );
		}*/
	}

	delete pRoot;

	return TRUE;
}

void CSchema::LoadDescriptorTitles(const CXMLElement* pElement)
{
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pTitle = pElement->GetNextElement( pos );

		if ( pTitle->IsNamed( L"title" ) )
		{
			if ( _wcsicmp( pTitle->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0 )
			{
				m_sTitle = pTitle->GetValue();
				break;
			}
			else if ( m_sTitle.empty() )
			{
				m_sTitle = pTitle->GetValue();
			}
		}
	}
}

void CSchema::LoadDescriptorMembers(const CXMLElement* pElement)
{
	BOOL bPrompt = FALSE;
	
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pDisplay = pElement->GetNextElement( pos );
		
		if ( pDisplay->IsNamed( L"member" ) )
		{
			const std::wstring strMember = pDisplay->GetAttributeValue( L"name" );
			
			if ( CSchemaMember* pMember = GetWritableMember( strMember.c_str() ) )
			{
				pMember->LoadDescriptor( pDisplay );
				bPrompt |= pMember->m_bPrompt;
			}
		}
	}
	
	if ( bPrompt ) return;
	
	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		m_pMembers.GetNext( pos )->m_bPrompt = TRUE;
	}
}

void CSchema::LoadDescriptorExtends(const CXMLElement* pElement)
{
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pExtend = pElement->GetNextElement( pos );

		if ( pExtend->IsNamed( L"schema" ) )
		{
			std::wstring strURI = pExtend->GetAttributeValue( L"location" );
			if ( strURI.length() ) m_pExtends.push_back( strURI );
		}
	}
}

void CSchema::LoadDescriptorContains(const CXMLElement* pElement)
{
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pExtend = pElement->GetNextElement( pos );

		if ( pExtend->IsNamed( L"object" ) )
		{
			CSchemaChild* pChild = new CSchemaChild( this );

			if ( pChild && pChild->Load( pExtend ) )
			{
				m_pContains.push_back( pChild );
			}
			else
			{
				delete pChild;
			}
		}
	}
}

void CSchema::LoadDescriptorTypeFilter(const CXMLElement* pElement)
{
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pType = pElement->GetNextElement( pos );

		if ( _wcsicmp( pType->GetName().c_str(), L"type" ) == 0 )
		{
			m_pTypeFilters[  pType->GetAttributeValue( L"extension" ) ] =  TRUE ;
		}
	}
}

void CSchema::LoadDescriptorHeaderContent(const CXMLElement* pElement)
{
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pXML = pElement->GetNextElement( pos );
		
		BOOL bLanguage = _wcsicmp( pXML->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0;

		if ( pXML->IsNamed( L"title" ) )
		{
			if ( bLanguage || m_sHeaderTitle.empty() )
				m_sHeaderTitle = pXML->GetValue();
				m_sHeaderTitle.erase( 0, m_sHeaderTitle.find_first_not_of( L" \t\r\n" ) );
				m_sHeaderTitle.erase( m_sHeaderTitle.find_last_not_of( L" \t\r\n" ) + 1 );
		}
		else if ( pXML->IsNamed( L"subtitle" ) )
		{
			if ( bLanguage || m_sHeaderSubtitle.empty() )
				m_sHeaderSubtitle = pXML->GetValue();
				m_sHeaderSubtitle.erase( 0, m_sHeaderSubtitle.find_first_not_of( L" \t\r\n" ) );
				m_sHeaderSubtitle.erase( m_sHeaderSubtitle.find_last_not_of( L" \t\r\n" ) + 1 );
		}
	}
}

void CSchema::LoadDescriptorViewContent(const CXMLElement* pElement)
{
	m_sLibraryView = pElement->GetAttributeValue( L"preferredView" );
	
	for ( POSITION pos = pElement->GetElementIterator() ; pos ; )
	{
		const CXMLElement* pXML = pElement->GetNextElement( pos );

		BOOL bLanguage = _wcsicmp( pXML->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0;
		
		if ( pXML->IsNamed( L"tileLine1" ) )
		{
			if ( bLanguage || m_sTileLine1.empty() )
				m_sTileLine1 = pXML->GetValue();
				m_sTileLine1.erase( 0, m_sTileLine1.find_first_not_of( L" \t\r\n" ) );
				m_sTileLine1.erase( m_sTileLine1.find_last_not_of( L" \t\r\n" ) + 1 );
		}
		else if ( pXML->IsNamed( L"tileLine2" ) )
		{
			if ( bLanguage || m_sTileLine2.empty() )
				m_sTileLine2 = pXML->GetValue();
				m_sTileLine2.erase( 0, m_sTileLine2.find_first_not_of( L" \t\r\n" ) );
				m_sTileLine2.erase( m_sTileLine2.find_last_not_of( L" \t\r\n" ) + 1 );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CSchema contained object helpers

CSchemaChildPtr CSchema::GetContained(const wchar_t* pszURI) const
{
	for ( POSITION pos = m_pContains.GetHeadPosition() ; pos ; )
	{
		CSchemaChildPtr pChild = m_pContains.GetNext( pos );
		if ( _wcsicmp( pChild->m_sURI.c_str(), pszURI ) == 0 ) return pChild;
	}
	return NULL;
}

std::wstring CSchema::GetContainedURI(Type nType) const
{
	for ( POSITION pos = m_pContains.GetHeadPosition() ; pos ; )
	{
		CSchemaChildPtr pChild = m_pContains.GetNext( pos );
		if ( pChild->m_nType == nType ) return pChild->m_sURI;
	}
	return std::wstring();
}

//////////////////////////////////////////////////////////////////////
// CSchema instantiate

CXMLElement* CSchema::Instantiate(BOOL bNamespace) const
{
	CXMLElement* pElement = new CXMLElement( NULL, m_sPlural.c_str() );
	pElement->AddAttribute( CXMLAttribute::schemaName, m_sURI.c_str() );
	if ( bNamespace ) pElement->AddAttribute( L"xmlns:xsi", CXMLAttribute::xmlnsInstance );
	return pElement;
}

//////////////////////////////////////////////////////////////////////
// CSchema validate instance

BOOL CSchema::Validate(CXMLElement* pXML, BOOL bFix) const
{
	if ( pXML == NULL ) return FALSE;
	
	if ( ! pXML->IsNamed( m_sPlural.c_str() ) ) return FALSE;
	if ( ! CheckURI( pXML->GetAttributeValue( CXMLAttribute::schemaName ).c_str() ) ) return FALSE;
	
	CXMLElement* pBody = pXML->GetFirstElement();
	if ( pBody == NULL ) return FALSE;
	if ( ! pBody->IsNamed( m_sSingular.c_str() ) ) return FALSE;
	
	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		CSchemaMemberPtr pMember = m_pMembers.GetNext( pos );
		
		std::wstring str = pMember->GetValueFrom( pBody, NO_VALUE, FALSE );
		if ( str == NO_VALUE ) continue;
		
		if ( pMember->m_bNumeric )
		{
			float nNumber = 0.0f;
			bool bValid = true;

			if ( str.length() && _stscanf( str.c_str(), L"%f", &nNumber ) != 1 ) 
				bValid = false;
			if ( nNumber < pMember->m_nMinOccurs || nNumber > pMember->m_nMaxOccurs )
				bValid = false;
			if ( !bValid )
			{
				if ( !bFix ) return FALSE;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_bYear )
		{
			int32_t nYear = 0;
			if ( _stscanf( str.c_str(), L"%i", &nYear ) != 1 || nYear < 1000 || nYear > 9999 )
			{
				if ( !bFix ) return FALSE;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_bGUID )
		{
			Hashes::Guid tmp;
			if ( !(Hashes::fromGuid( str.c_str(), &tmp[ 0 ] ) && tmp.validate() ) )
			{
				if ( !bFix ) return FALSE;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_nMaxLength > 0 )
		{
			if ( str.length() > pMember->m_nMaxLength )
			{
				if ( ! bFix ) return FALSE;
				
				str = str.substr( 0,  pMember->m_nMaxLength  );
				pMember->SetValueTo( pBody, str );
			}
		}
		else if ( pMember->m_bBoolean )
		{
			if ( str == L"1" || _wcsicmp( str.c_str(), L"true" ) == 0 )
				str = L"true";
			else if ( str == L"0" || _wcsicmp( str.c_str(), L"false" ) == 0 )
				str = L"false";
			else if ( !bFix ) return FALSE;
			pMember->SetValueTo( pBody );
		}
	}
	
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CSchema indexed words

std::wstring CSchema::GetIndexedWords(const CXMLElement* pXML) const
{
	std::wstring str;
	
	if ( pXML == NULL ) return str;
	
	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		CSchemaMemberPtr pMember = m_pMembers.GetNext( pos );
		
		if ( pMember->m_bIndexed )
		{
			std::wstring strMember = pMember->GetValueFrom( pXML, NULL, FALSE );
			
			if ( strMember.length() )
			{
				if ( str.length() ) str += L' ';
				str += strMember;
			}
		}
	}
	ToLower( str );	
	return str;
}

std::wstring CSchema::GetVisibleWords(const CXMLElement* pXML) const
{
	std::wstring str;
	
	if ( pXML == NULL ) return str;
	
	for ( POSITION pos = m_pMembers.GetHeadPosition(); pos ; )
	{
		CSchemaMemberPtr pMember = m_pMembers.GetNext( pos );
		
		if ( !pMember->m_bHidden )
		{
			std::wstring strMember = pMember->GetValueFrom( pXML, NULL, FALSE );
			
			if ( strMember.length() )
			{
				if ( str.length() ) str += ' ';
				str += strMember;
			}
		}
	}
	return str;
}

//////////////////////////////////////////////////////////////////////
// CSchema member resolution

void CSchema::ResolveTokens(std::wstring& str, CXMLElement* pXML) const
{
	for ( ;; )
	{
		int32_t nOpen = str.find(  '{'  );
		if ( nOpen < 0 ) break;
		int32_t nClose = str.find(  '}'  );
		if ( nClose <= nOpen ) break;
		
		std::wstring strMember = str.substr( (std::min)( size_t(  nOpen + 1 ), str.size() ),  nClose - nOpen - 1  );
		strMember.erase( 0, strMember.find_first_not_of( L" \t\r\n" ) ); strMember.erase( strMember.find_last_not_of( L" \t\r\n" ) + 1 );

		std::wstring strValue;

		if ( CSchemaMemberPtr pMember = GetMember( strMember.c_str() ) )
		{
			strValue = pMember->GetValueFrom( pXML, NULL, TRUE );
		}

		str = str.substr( 0,  nOpen  ) + strValue + str.substr( (std::min)( size_t(  nClose + 1  ), str.size() ) );
	}
}

//////////////////////////////////////////////////////////////////////
// CSchema common schema URIs

const wchar_t*	CSchema::uriApplication				= L"http://www.shareaza.com/schemas/application.xsd";
const wchar_t*	CSchema::uriAudio					= L"http://www.limewire.com/schemas/audio.xsd";
const wchar_t* CSchema::uriArchive					= L"http://www.shareaza.com/schemas/archive.xsd";
const wchar_t*	CSchema::uriBook					= L"http://www.limewire.com/schemas/book.xsd";
const wchar_t*	CSchema::uriImage					= L"http://www.shareaza.com/schemas/image.xsd";
const wchar_t*	CSchema::uriVideo					= L"http://www.limewire.com/schemas/video.xsd";
const wchar_t*	CSchema::uriROM						= L"http://www.shareaza.com/schemas/rom.xsd";
const wchar_t*	CSchema::uriDocument				= L"http://www.shareaza.com/schemas/wordProcessing.xsd";
const wchar_t*	CSchema::uriSpreadsheet				= L"http://www.shareaza.com/schemas/spreadsheet.xsd";
const wchar_t* CSchema::uriPresentation			= L"http://www.shareaza.com/schemas/presentation.xsd";
const wchar_t* CSchema::uriCollection				= L"http://www.shareaza.com/schemas/collection.xsd";

const wchar_t* CSchema::uriLibrary					= L"http://www.shareaza.com/schemas/libraryRoot.xsd";

const wchar_t* CSchema::uriFolder					= L"http://www.shareaza.com/schemas/folder.xsd";
const wchar_t* CSchema::uriCollectionsFolder		= L"http://www.shareaza.com/schemas/collectionsFolder.xsd";
const wchar_t* CSchema::uriFavouritesFolder		= L"http://www.shareaza.com/schemas/favouritesFolder.xsd";
const wchar_t* CSchema::uriSearchFolder			= L"http://www.shareaza.com/schemas/searchFolder.xsd";
const wchar_t* CSchema::uriAllFiles				= L"http://www.shareaza.com/schemas/allFiles.xsd";

const wchar_t*	CSchema::uriApplicationRoot			= L"http://www.shareaza.com/schemas/applicationRoot.xsd";
const wchar_t*	CSchema::uriApplicationAll			= L"http://www.shareaza.com/schemas/applicationAll.xsd";

const wchar_t*	CSchema::uriBookRoot				= L"http://www.shareaza.com/schemas/bookRoot.xsd";
const wchar_t*	CSchema::uriBookAll					= L"http://www.shareaza.com/schemas/bookAll.xsd";

const wchar_t*	CSchema::uriImageRoot				= L"http://www.shareaza.com/schemas/imageRoot.xsd";
const wchar_t*	CSchema::uriImageAll				= L"http://www.shareaza.com/schemas/imageAll.xsd";
const wchar_t*	CSchema::uriImageAlbum				= L"http://www.shareaza.com/schemas/imageAlbum.xsd";

const wchar_t*	CSchema::uriMusicRoot				= L"http://www.shareaza.com/schemas/musicRoot.xsd";
const wchar_t*	CSchema::uriMusicAll				= L"http://www.shareaza.com/schemas/musicAll.xsd";
const wchar_t*	CSchema::uriMusicAlbumCollection	= L"http://www.shareaza.com/schemas/musicAlbumCollection.xsd";
const wchar_t*	CSchema::uriMusicArtistCollection	= L"http://www.shareaza.com/schemas/musicArtistCollection.xsd";
const wchar_t*	CSchema::uriMusicGenreCollection	= L"http://www.shareaza.com/schemas/musicGenreCollection.xsd";
const wchar_t*	CSchema::uriMusicAlbum				= L"http://www.shareaza.com/schemas/musicAlbum.xsd";
const wchar_t*	CSchema::uriMusicArtist				= L"http://www.shareaza.com/schemas/musicArtist.xsd";
const wchar_t*	CSchema::uriMusicGenre				= L"http://www.shareaza.com/schemas/musicGenre.xsd";

const wchar_t*	CSchema::uriVideoRoot				= L"http://www.shareaza.com/schemas/videoRoot.xsd";
const wchar_t*	CSchema::uriVideoAll				= L"http://www.shareaza.com/schemas/videoAll.xsd";
const wchar_t*	CSchema::uriVideoSeriesCollection	= L"http://www.shareaza.com/schemas/videoSeriesCollection.xsd";
const wchar_t*	CSchema::uriVideoSeries				= L"http://www.shareaza.com/schemas/videoSeries.xsd";
const wchar_t*	CSchema::uriVideoFilmCollection		= L"http://www.shareaza.com/schemas/videoFilmCollection.xsd";
const wchar_t*	CSchema::uriVideoFilm				= L"http://www.shareaza.com/schemas/videoFilm.xsd";
const wchar_t*	CSchema::uriVideoMusicCollection	= L"http://www.shareaza.com/schemas/videoMusicCollection.xsd";

const wchar_t*	CSchema::uriDocumentRoot			= L"http://www.shareaza.com/schemas/documentRoot.xsd";
const wchar_t*	CSchema::uriDocumentAll				= L"http://www.shareaza.com/schemas/documentAll.xsd";

const wchar_t*	CSchema::uriGhostFolder				= L"http://www.shareaza.com/schemas/ghostFolder.xsd";

const wchar_t* CSchema::uriComments				= L"http://www.shareaza.com/schemas/comments.xsd";

const wchar_t* CSchema::uriBitTorrent				= L"http://www.shareaza.com/schemas/bittorrent.xsd";


//////////////////////////////////////////////////////////////////////
// CSchemaColumns 列配置读写

BOOL CSchemaColumns::LoadColumns(CSchemaPtr pSchema, CSchemaMemberList* pColumns)
{
	if ( ! pSchema || ! pColumns ) return FALSE;
	pColumns->RemoveAll();

	std::wstring strMembers = theApp.GetProfileString( L"Interface",
		( L"SchemaColumns." + pSchema->m_sSingular ).c_str(), L"(EMPTY)" );

	if ( strMembers == L"(EMPTY)" ) strMembers = pSchema->m_sDefaultColumns;

	for ( POSITION pos = pSchema->GetMemberIterator() ; pos ; )
	{
		CSchemaMemberPtr pMember = pSchema->GetNextMember( pos );
		if ( !pMember->m_bHidden && strMembers.find(  L"|" + pMember->m_sName + L"|"  ) != std::wstring::npos )
			pColumns->AddTail( pMember );
	}

	return TRUE;
}

BOOL CSchemaColumns::SaveColumns(CSchemaPtr pSchema, CSchemaMemberList* pColumns)
{
	if ( ! pSchema || ! pColumns ) return FALSE;

	std::wstring strMembers;

	for ( POSITION pos = pColumns->GetHeadPosition() ; pos ; )
	{
		CSchemaMemberPtr pMember = pColumns->GetNext( pos );
		strMembers += '|';
		strMembers += pMember->m_sName;
		strMembers += '|';
	}

	theApp.WriteProfileString( L"Interface",
		( L"SchemaColumns." + pSchema->m_sSingular ).c_str(), strMembers.c_str() );

	return TRUE;
}

BOOL CSchemaColumns::ToggleColumnHelper(CSchemaPtr pSchema, CSchemaMemberList* pSource, CSchemaMemberList* pTarget, UINT nToggleID, BOOL bSave)
{
	if ( ! pSchema ) return FALSE;

	UINT nID = ID_SCHEMA_MENU_MIN;

	pTarget->RemoveAll();
	pTarget->insert( pTarget->end(), pSource->begin(), pSource->end() );

	for ( POSITION pos = pSchema->GetMemberIterator() ; pos ; nID++ )
	{
		CSchemaMemberPtr pMember = pSchema->GetNextMember( pos );

		if ( pMember->m_bHidden )
		{
			nID--;
			continue;
		}
		if ( nID == nToggleID )
		{
			if ( ( pos = pTarget->Find( pMember ) ) != 0 )
			{
				pTarget->RemoveAt( pos );
			}
			else
			{
				pTarget->AddTail( pMember );
			}

			if ( bSave ) SaveColumns( pSchema, pTarget );

			return TRUE;
		}
	}

	return FALSE;
}
