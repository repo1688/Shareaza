#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Schema.h"
#include "SchemaMember.h"

#include "XML.h"

//////////////////////////////////////////////////////////////////////
// CSchema construction

CSchema::CSchema()
	: m_nType			( stFile )
	, m_bPrivate		( false )
{
}

CSchema::~CSchema()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CSchema member access

std::wstring CSchema::GetFilterSet() const
{
	std::wstring sFilters = L"|";
	for ( const auto& entry : m_pTypeFilters )
	{
		if ( entry.second )
		{
			sFilters += entry.first;
			sFilters += L'|';
		}
	}
	for ( auto& ch : sFilters ) ch = RazaToLower16( ch );
	return sFilters;
}

CSchemaMember* CSchema::GetWritableMember(const wchar_t* pszName) const
{
	if ( !pszName || !*pszName ) return nullptr;

	for ( CSchemaMember* pMember : m_pMembers )
	{
		if ( RazaStrICmp( pMember->m_sName.c_str(), pszName ) == 0 ) return pMember;
	}
	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CSchema clear

void CSchema::Clear()
{
	for ( CSchemaMember* pMember : m_pMembers )
	{
		delete pMember;
	}

	m_pMembers.clear();
}

//////////////////////////////////////////////////////////////////////
// CSchema load

bool CSchema::Load(const wchar_t* pszFile)
{
	std::wstring strFile( pszFile );
	RazaPathRemoveExtension( &strFile[0] );
	strFile.resize( wcslen( strFile.c_str() ) );

	if ( ! LoadSchema( ( strFile + L".xsd" ).c_str() ) ) return false;
	
	LoadDescriptor( ( strFile + L".xml" ).c_str() );

	if ( m_sTitle.empty() )
	{
		m_sTitle = m_sSingular;
		m_sTitle[  0 ] =  wchar_t( toupper( m_sTitle[  0  ] ) ) ;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CSchema load schema

bool CSchema::LoadSchema(const wchar_t* pszFile)
{
	const CXMLElement* pRoot = CXMLElement::FromFile( pszFile );
	if ( nullptr == pRoot ) return false;

	bool bResult = false;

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

				if ( m_sSingular.empty() ) bResult = false;
			}
		}
	}
	
	if ( const CXMLElement* pMapping = pRoot->GetElementByName( L"mapping" ) )
	{
		for ( auto pos = pMapping->GetElements().begin() ; pos != pMapping->GetElements().end() ; )
		{
			if ( const CXMLElement* pNetwork = *pos++ )
			{
				bool bFound = pNetwork->IsNamed( L"network" );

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

bool CSchema::LoadPrimary(const CXMLElement* pRoot, const CXMLElement* pType)
{
	if ( ! pRoot || ! pType ) return false;
	
	if ( ! pType->IsNamed( L"complexType" ) &&
		 ! pType->IsNamed( L"all" ) ) return false;

	for ( auto pos = pType->GetElements().begin() ; pos != pType->GetElements().end() ; )
	{
		const CXMLElement* pElement	= *pos++;
		const std::wstring strElement = pElement->GetName();

		if ( RazaStrICmp( strElement.c_str(), L"attribute" ) == 0 ||
			 RazaStrICmp( strElement.c_str(), L"element" ) == 0 )
		{
			CSchemaMember* pMember = new CSchemaMember( this );

			if ( pMember->LoadSchema( pRoot, pElement ) )
			{
				m_pMembers.push_back( pMember );
			}
			else
			{
				delete pMember;
				return false;
			}
		}
		else if ( RazaStrICmp( strElement.c_str(), L"all" ) == 0 )
		{
			if ( ! LoadPrimary( pRoot, pElement ) ) return false;
		}
	}

	return true;
}

const CXMLElement* CSchema::GetType(const CXMLElement* pRoot, const wchar_t* pszName) const
{
	if ( ! pszName || ! *pszName ) return nullptr;

	for ( auto pos = pRoot->GetElements().begin() ; pos != pRoot->GetElements().end() ; )
	{
		const CXMLElement* pElement = *pos++;

		const std::wstring strElement = pElement->GetName();

		if ( RazaStrICmp( strElement.c_str(), L"simpleType" ) == 0 ||
			 RazaStrICmp( strElement.c_str(), L"complexType" ) == 0 )
		{
			if ( RazaStrICmp( pElement->GetAttributeValue( L"name", L"?" ).c_str(), pszName ) == 0 )
			{
				return pElement;
			}
		}
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CSchema load descriptor

bool CSchema::LoadDescriptor(const wchar_t* pszFile)
{
	CXMLElement* pRoot = CXMLElement::FromFile( pszFile );
	if ( nullptr == pRoot ) return false;
	
	if ( ! CheckURI( pRoot->GetAttributeValue( L"location" ).c_str() ) ||
		 ! pRoot->IsNamed( L"schemaDescriptor" ) )
	{
		delete pRoot;
		return false;
	}
	
	for ( auto pos = pRoot->GetElements().begin() ; pos != pRoot->GetElements().end() ; )
	{
		const CXMLElement* pElement = *pos++;
		
		if ( pElement->IsNamed( L"object" ) )
		{
			const std::wstring strType = pElement->GetAttributeValue( L"type" );
			if ( RazaStrICmp( strType.c_str(), L"file" ) == 0 )
				m_nType = stFile;
			else if ( RazaStrICmp( strType.c_str(), L"folder" ) == 0 || RazaStrICmp( strType.c_str(), L"album" ) == 0 )
				m_nType = stFolder;
			
			if ( pElement->GetAttribute( L"private" ) ) m_bPrivate = true;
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
		else if ( pElement->IsNamed( L"typeFilter" ) )
		{
			LoadDescriptorTypeFilter( pElement );
		}
		else if ( pElement->IsNamed( L"headerContent" ) )
		{
			LoadDescriptorHeaderContent( pElement );
		}
	}

	delete pRoot;

	return true;
}

void CSchema::LoadDescriptorTitles(const CXMLElement* pElement)
{
	for ( auto pos = pElement->GetElements().begin() ; pos != pElement->GetElements().end() ; )
	{
		const CXMLElement* pTitle = *pos++;

		if ( pTitle->IsNamed( L"title" ) )
		{
			if ( RazaStrICmp( pTitle->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0 )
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
	bool bPrompt = false;
	
	for ( auto pos = pElement->GetElements().begin() ; pos != pElement->GetElements().end() ; )
	{
		const CXMLElement* pDisplay = *pos++;
		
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
	
	for ( CSchemaMember* pMember : m_pMembers )
	{
		pMember->m_bPrompt = true;
	}
}

void CSchema::LoadDescriptorExtends(const CXMLElement* pElement)
{
	for ( auto pos = pElement->GetElements().begin() ; pos != pElement->GetElements().end() ; )
	{
		const CXMLElement* pExtend = *pos++;

		if ( pExtend->IsNamed( L"schema" ) )
		{
			std::wstring strURI = pExtend->GetAttributeValue( L"location" );
			if ( strURI.length() ) m_pExtends.push_back( strURI );
		}
	}
}

void CSchema::LoadDescriptorTypeFilter(const CXMLElement* pElement)
{
	for ( auto pos = pElement->GetElements().begin() ; pos != pElement->GetElements().end() ; )
	{
		const CXMLElement* pType = *pos++;

		if ( RazaStrICmp( pType->GetName().c_str(), L"type" ) == 0 )
		{
			m_pTypeFilters[  pType->GetAttributeValue( L"extension" ) ] =  true ;
		}
	}
}

void CSchema::LoadDescriptorHeaderContent(const CXMLElement* pElement)
{
	for ( auto pos = pElement->GetElements().begin() ; pos != pElement->GetElements().end() ; )
	{
		const CXMLElement* pXML = *pos++;
		
		bool bLanguage = RazaStrICmp( pXML->GetAttributeValue( L"language" ).c_str(), Settings.General.Language.c_str() ) == 0;

		if ( pXML->IsNamed( L"title" ) )
		{
			if ( bLanguage || m_sHeaderTitle.empty() )
				m_sHeaderTitle = pXML->GetValue();
				m_sHeaderTitle.erase( 0, m_sHeaderTitle.find_first_not_of( L" \t\r\n" ) );
				m_sHeaderTitle.erase( m_sHeaderTitle.find_last_not_of( L" \t\r\n" ) + 1 );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CSchema instantiate

CXMLElement* CSchema::Instantiate(bool bNamespace) const
{
	CXMLElement* pElement = new CXMLElement( nullptr, m_sPlural.c_str() );
	pElement->AddAttribute( CXMLAttribute::schemaName, m_sURI.c_str() );
	if ( bNamespace ) pElement->AddAttribute( L"xmlns:xsi", CXMLAttribute::xmlnsInstance );
	return pElement;
}

//////////////////////////////////////////////////////////////////////
// CSchema validate instance

bool CSchema::Validate(CXMLElement* pXML, bool bFix) const
{
	if ( pXML == nullptr ) return false;
	
	if ( ! pXML->IsNamed( m_sPlural.c_str() ) ) return false;
	if ( ! CheckURI( pXML->GetAttributeValue( CXMLAttribute::schemaName ).c_str() ) ) return false;
	
	CXMLElement* pBody = pXML->GetFirstElement();
	if ( pBody == nullptr ) return false;
	if ( ! pBody->IsNamed( m_sSingular.c_str() ) ) return false;
	
	for ( CSchemaMemberPtr pMember : m_pMembers )
	{
		
		std::wstring str = pMember->GetValueFrom( pBody, NO_VALUE, false );
		if ( str == NO_VALUE ) continue;
		
		if ( pMember->m_bNumeric )
		{
			float nNumber = 0.0f;
			bool bValid = true;

			if ( str.length() && std::swscanf( str.c_str(), L"%f", &nNumber ) != 1 ) 
				bValid = false;
			if ( nNumber < pMember->m_nMinOccurs || nNumber > pMember->m_nMaxOccurs )
				bValid = false;
			if ( !bValid )
			{
				if ( !bFix ) return false;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_bYear )
		{
			int32_t nYear = 0;
			if ( std::swscanf( str.c_str(), L"%i", &nYear ) != 1 || nYear < 1000 || nYear > 9999 )
			{
				if ( !bFix ) return false;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_bGUID )
		{
			Hashes::Guid tmp;
			if ( !(Hashes::fromGuid( &tmp[ 0 ], str.c_str() ) && tmp.validate() ) )
			{
				if ( !bFix ) return false;
				pMember->SetValueTo( pBody );
			}
		}
		else if ( pMember->m_nMaxLength > 0 )
		{
			if ( str.length() > pMember->m_nMaxLength )
			{
				if ( ! bFix ) return false;
				
				str = str.substr( 0,  pMember->m_nMaxLength  );
				pMember->SetValueTo( pBody, str );
			}
		}
		else if ( pMember->m_bBoolean )
		{
			if ( str == L"1" || RazaStrICmp( str.c_str(), L"true" ) == 0 )
				str = L"true";
			else if ( str == L"0" || RazaStrICmp( str.c_str(), L"false" ) == 0 )
				str = L"false";
			else if ( !bFix ) return false;
			pMember->SetValueTo( pBody );
		}
	}
	
	return true;
}

//////////////////////////////////////////////////////////////////////
// CSchema indexed words

std::wstring CSchema::GetIndexedWords(const CXMLElement* pXML) const
{
	std::wstring str;
	
	if ( pXML == nullptr ) return str;
	
	for ( CSchemaMemberPtr pMember : m_pMembers )
	{
		
		if ( pMember->m_bIndexed )
		{
			std::wstring strMember = pMember->GetValueFrom( pXML, nullptr, false );
			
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

//////////////////////////////////////////////////////////////////////
// CSchema member resolution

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

