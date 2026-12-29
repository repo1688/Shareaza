#include "StdAfx.h"

#include "Shareaza.h"

#include "Settings.h"

#include "SharedFile.h"

#include "SharedFolder.h"

#include "Library.h"

#include "LibraryBuilder.h"

#include "LibraryDictionary.h"

#include "LibraryFolders.h"

#include "LibraryHistory.h"

#include "HashDatabase.h"



#include "Network.h"

#include "Download.h"

#include "Downloads.h"

#include "ShareazaURL.h"

#include "Buffer.h"



#include "XML.h"

#include <tinyxml2.h>

#include "ValueConv.h"

#include "Schema.h"

#include "SchemaCache.h"



#include "Transfers.h"







//////////////////////////////////////////////////////////////////////

// CLibraryFile construction



CLibraryFile::CLibraryFile(CLibraryFolder* pFolder, const wchar_t* pszName) :

	m_pNextSHA1			( NULL )

,	m_pNextTiger		( NULL )

,	m_pNextED2K			( NULL )

,	m_pNextBTH			( NULL )

,	m_pNextMD5			( NULL )

,	m_nScanCookie		( 0ul )

,	m_nUpdateCookie		( 0ul )

,	m_nSelectCookie		( 0ul )

,	m_pFolder			( pFolder )

,	m_nIndex			( 0ul )

,	m_bShared			( TRI_UNKNOWN )

,	m_nVirtualBase		( 0ull )

,	m_nVirtualSize		( 0ull )

,	m_bVerify			( TRI_UNKNOWN )

,	m_pSchema			( NULL )

,	m_pMetadata			( NULL )

,	m_bMetadataAuto		( FALSE )

,	m_bMetadataModified	( FALSE )

,	m_nRating			( 0 )

,	m_nUploadsToday		( 0ul )

,	m_nUploadsTotal		( 0ul )

,	m_bBogus			( FALSE )

,	m_nHitsToday		( 0ul )

,	m_nHitsTotal		( 0ul )

,	m_nSearchCookie		( 0ul )

,	m_nSearchWords		( 0ul )

,	m_pNextHit			( NULL )

,	m_bNewFile			( FALSE )

,	m_tCreateTime		( 0 )

{

	ZeroMemory( &m_pTime, sizeof(m_pTime) );

	ZeroMemory( &m_pMetadataTime, sizeof(m_pMetadataTime) );

	if ( pszName )

	{

		m_sName = pszName;

		m_pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

	}

	if ( pFolder )

		m_sPath = pFolder->m_sPath;



}



CLibraryFile::~CLibraryFile()

{

	Library.RemoveFile( this );



	delete m_pMetadata;



	for ( CSharedSource* pSource : m_pSources )

	{

		delete pSource;

	}



	assert( Library.LookupFile( m_nIndex ) == NULL );

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile path computation





std::wstring CLibraryFile::GetFolder() const

{

	if ( m_pFolder )

		return m_pFolder->m_sPath;

	else

		return std::wstring();

}



std::wstring CLibraryFile::GetPath() const

{

	if ( m_pFolder )

		return m_pFolder->m_sPath + L'\\' + m_sName;

	else

		return m_sName;

}



std::wstring CLibraryFile::GetSearchName() const

{

	int32_t nBase = 0;

	std::wstring str;



	if ( m_pFolder && m_pFolder->m_pParent )

	{

		for ( const CLibraryFolder* pFolder = m_pFolder ; ; pFolder = pFolder->m_pParent )

		{

			if ( pFolder->m_pParent == NULL )

			{

				nBase = pFolder->m_sPath.length();

				break;

			}

		}

	}



	if ( nBase <= 0 )

	{

		str = m_sName;

	}

	else

	{

		assert( m_pFolder->m_sPath.length() > nBase );

		str = m_pFolder->m_sPath.substr( std::min( size_t(  nBase + 1  ), m_pFolder->m_sPath.size() ) ) + L'\\' + m_sName;

	}



	ToLower( str );

	return str;

}



CXMLElement* CLibraryFile::CreateXML(CXMLElement* pRoot, BOOL bSharedOnly, XmlType nType) const

{

	if ( bSharedOnly && ! IsShared() )

		return NULL;



	CXMLElement* pFile;



	switch ( nType )

	{

	case xmlDC:

		pFile = pRoot->AddElement( L"File" );

		if ( pFile )

		{

			pFile->AddAttribute( L"Name", m_sName.c_str() );

			pFile->AddAttribute( L"Size", m_nSize );

			pFile->AddAttribute( L"TTH", m_oTiger.toString().c_str() );

		}

		break;



	default:

		pFile = pRoot->AddElement( L"file" );

		if ( pFile )

		{

			if ( m_oSHA1 && m_oTiger )

			{

				pFile->AddElement( L"id" )->SetValue( L"urn:bitprint:" + m_oSHA1.toString() + L'.' + m_oTiger.toString() );

			}

			else if ( m_oSHA1 )

			{

				pFile->AddElement( L"id" )->SetValue( m_oSHA1.toUrn() );

			}

			else if ( m_oTiger )

			{

				pFile->AddElement( L"id" )->SetValue( m_oTiger.toUrn() );

			}



			if ( m_oMD5 )

			{

				pFile->AddElement( L"id" )->SetValue( m_oMD5.toUrn() );

			}



			if ( m_oED2K )

			{

				pFile->AddElement( L"id" )->SetValue( m_oED2K.toUrn() );

			}



			if ( m_oBTH )

			{

				pFile->AddElement( L"id" )->SetValue( m_oBTH.toUrn() );

			}



			if ( CXMLElement* pDescription = pFile->AddElement( L"description" ) )

			{

				pDescription->AddElement( L"name" )->SetValue( m_sName );



				std::wstring str;

				str = std::format( L"{}",  GetSize()  );

				pDescription->AddElement( L"size" )->SetValue( str );

			}



			if ( m_pMetadata && m_pSchema )

			{

				if ( CXMLElement* pMetadata = pFile->AddElement( L"metadata" ) )

				{

					CXMLElement* pMetadataContent = m_pMetadata->Clone();

					pMetadataContent->AddAttribute( L"xmlns", m_pSchema->GetURI().c_str() );

					pMetadata->AddElement( pMetadataContent );

				}

			}

		}

	}



	return pFile;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile shared check



bool CLibraryFile::IsShared(bool bIgnoreOverride) const

{

	AssumeLock( Library.m_pSection, "Library.m_pSection" );



	// Don't share offline files

	if ( m_pFolder && m_pFolder->IsOffline() )

		return false;



	// Don't share private torrents

	if ( IsPrivateTorrent() )

		return false;



	// Use override shared flag of file

	if ( m_bShared != TRI_UNKNOWN && ! bIgnoreOverride )

		return ( m_bShared == TRI_TRUE );



	// Ghost files by default shared, then use folder shared flag

	return ! m_pFolder || m_pFolder->IsShared();

}



void CLibraryFile::SetShared(bool bShared, bool bOverride)

{

	TRISTATE bNewShare = bOverride ? ( bShared ? TRI_TRUE : TRI_FALSE ) : TRI_UNKNOWN;



	// Don't share not verified files

	if ( m_bVerify == TRI_FALSE )

		bNewShare = TRI_FALSE;



	// Don't share private torrents

	if ( bNewShare != TRI_FALSE && IsPrivateTorrent() )

		bNewShare = TRI_FALSE;



	if ( bNewShare == TRI_UNKNOWN )

	{

		// Use folder default shared flag

		bool bFolderShared = ! m_pFolder || m_pFolder->IsShared();

		bNewShare = bShared ?

			( bFolderShared ? TRI_UNKNOWN : TRI_TRUE ) :

			( bFolderShared ? TRI_FALSE : TRI_UNKNOWN );

	}



	if ( m_bShared != bNewShare )

	{

		m_bShared = bNewShare;

		m_nUpdateCookie++;



		LibraryDictionary.Invalidate();

	}

}



bool CLibraryFile::IsPrivateTorrent() const

{

	return ( m_pSchema && m_pMetadata &&

		m_pSchema->CheckURI( CSchema::uriBitTorrent ) &&

		_wcsicmp( m_pMetadata->GetAttributeValue( L"privateflag", L"true" ).c_str(), L"true" ) == 0 );

}



uint32_t CLibraryFile::GetCreationTime()

{

	if ( m_tCreateTime )

		return m_tCreateTime;



	if ( m_pFolder && m_pFolder->IsOffline() )

		return 0;



	HANDLE hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + GetPath() ).c_str(), FILE_READ_ATTRIBUTES,

		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,

		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

	if ( hFile == INVALID_HANDLE_VALUE )

		return 0;



	FILETIME ftLastWriteTime;

	BOOL bResult = GetFileTime( hFile, NULL, NULL, &ftLastWriteTime );



	CloseHandle( hFile );



	if ( ! bResult )

		return 0;



	return m_tCreateTime = (uint32_t)( ( MakeQword( ftLastWriteTime.dwLowDateTime,

		ftLastWriteTime.dwHighDateTime ) ) / 10000000ULL - 11644473600ULL );

}





BOOL CLibraryFile::CheckFileAttributes(QWORD nSize, BOOL bSharedOnly, BOOL bAvailableOnly) const

{

	return ( nSize == SIZE_UNKNOWN || nSize == 0 || nSize == m_nSize ) &&

		( ! bAvailableOnly || m_pFolder ) &&

		( ! bSharedOnly || IsShared() );

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile schema URI test



BOOL CLibraryFile::IsSchemaURI(const wchar_t* pszURI) const

{

	if ( m_pSchema == NULL )

	{

		return ( pszURI == NULL || *pszURI == NULL );

	}

	else

	{

		return m_pSchema->CheckURI( pszURI );

	}

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile rated (or commented)



BOOL CLibraryFile::IsRated() const

{

	return ( m_nRating || m_sComments.length() );

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile rated but have no metadata





BOOL CLibraryFile::IsHashed() const

{

	return m_oSHA1 && m_oTiger && m_oMD5 && m_oED2K; // m_oBTH ignored

}



BOOL CLibraryFile::IsNewFile() const

{

	return m_bNewFile;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile rebuild hashes and metadata





//////////////////////////////////////////////////////////////////////

// CLibraryFile rename



BOOL CLibraryFile::Rename(const wchar_t* pszName)

{

	if ( ! m_pFolder ) return FALSE;

	if ( ! pszName || ! *pszName ) return FALSE;

	if ( wcschr( pszName, '\\' ) ) return FALSE;



	std::wstring strNew = m_pFolder->m_sPath + L'\\' + pszName;



	// Close the file handle

	theApp.OnRename( GetPath().c_str() );



	if ( MoveFile( GetPath().c_str(), strNew.c_str() ) )

	{

		// Success. Tell the file to use its new name

		theApp.OnRename( GetPath().c_str(), strNew.c_str() );

	}

	else

	{

		// Failure. Continue using its old name

		theApp.OnRename( GetPath().c_str(), GetPath().c_str() );

		return FALSE;

	}























	Library.RemoveFile( this );



	m_sName = pszName;



	m_pFolder->OnFileRename( this );



	Library.AddFile( this );



	return TRUE;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile delete



BOOL CLibraryFile::Delete(BOOL bDeleteGhost)

{

	if ( m_pFolder )

	{

		// Delete file

		BOOL bToRecycleBin = ( ( GetAsyncKeyState( VK_SHIFT ) & 0x8000 ) == 0 );

		if ( ! DeleteFileEx( GetPath().c_str(), TRUE, bToRecycleBin, TRUE ) )

		{

			return FALSE;

		}

	}



	OnDelete( bDeleteGhost );



	return TRUE;

}



BOOL CLibraryFile::AddMetadata(const CLibraryFile* pFile)

{

	BOOL bAdded = FALSE;



	for ( const CSharedSource* pSource : pFile->m_pSources )

	{

		if ( AddAlternateSource( pSource->m_sURL.c_str(), &pSource->m_pTime ) )

		{

			bAdded = TRUE;

		}

	}



	if ( pFile->m_oBTH && ! m_oBTH )

	{

		m_oBTH = pFile->m_oBTH;

		bAdded = TRUE;

	}



	if ( pFile->m_bVerify == TRI_FALSE && m_bVerify != TRI_FALSE )

	{

		m_bVerify = TRI_FALSE;

		SetShared( false );

		bAdded = TRUE;

	}



	if ( pFile->m_bBogus && ! m_bBogus )

	{

		m_bBogus = TRUE;

		bAdded = TRUE;

	}



	if ( pFile->m_nHitsToday || pFile->m_nHitsTotal || pFile->m_nUploadsToday || pFile->m_nUploadsTotal )

	{

		m_nHitsToday += pFile->m_nHitsToday;

		m_nHitsTotal += pFile->m_nHitsTotal;

		m_nUploadsToday += pFile->m_nUploadsToday;

		m_nUploadsTotal += pFile->m_nUploadsTotal;

		bAdded = TRUE;

	}



	if ( pFile->m_pSchema && ! m_pSchema )

	{

		m_pSchema = pFile->m_pSchema;

		bAdded = TRUE;

	}



	if ( pFile->m_pMetadata )

	{

		CXMLElement* pXML = pFile->m_pMetadata->Clone();

		if ( ! m_pMetadata || pXML->Merge( m_pMetadata, TRUE ) )

		{

			delete m_pMetadata;

			m_pMetadata = pXML;

			m_bMetadataAuto = pFile->m_bMetadataAuto;

			bAdded = TRUE;

		}

		else

		{

			delete pXML;

		}

	}



	if ( pFile->m_nRating && ! m_nRating )

	{

		m_nRating = pFile->m_nRating;

		bAdded = TRUE;

	}



	if ( ! pFile->m_sComments.empty() && m_sComments.empty() )

	{

		std::wstring strUntransl;

		strUntransl = L"Ghost File";

		if ( StrIStr( pFile->m_sComments.c_str(), strUntransl.c_str() ) == NULL )

		{

			m_sComments = pFile->m_sComments;

			bAdded = TRUE;

		}

	}



	if ( ! pFile->m_sShareTags.empty() && m_sShareTags.empty() )

	{

		m_sShareTags = pFile->m_sShareTags;

		bAdded = TRUE;

	}



	if ( bAdded )

		ModifyMetadata();



	return bAdded;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile metadata access



void CLibraryFile::UpdateMetadata(const CDownload* pDownload)

{

	// Disable sharing of incomplete files

	if ( pDownload->m_bVerify == TRI_FALSE )

	{

		m_bVerify = TRI_FALSE;

		SetShared( false );

		m_bBogus = TRUE;

	}



	// Get BTIH of recently downloaded file

	if ( ! m_oBTH && pDownload->IsSingleFileTorrent() )

	{

		m_oBTH = pDownload->m_oBTH;

	}



	// Get metadata of recently downloaded file

	if ( pDownload->HasMetadata() )

	{

		if ( m_pMetadata )

		{

			// Update existing

			BOOL bMetadataAuto = m_bMetadataAuto;

			if ( MergeMetadata( pDownload->m_pXML ) )

			{

				// Preserve flag

				m_bMetadataAuto = bMetadataAuto;

			}

		}

		else if ( CXMLElement* pBody = pDownload->m_pXML->GetFirstElement() )

		{

			// Recreate metadata

			TRACE( "Using download XML:%s", AnsiEncode(pBody->ToString( FALSE, TRUE ).c_str()).c_str() );

			m_pSchema = SchemaCache.Get( pDownload->m_pXML->GetAttributeValue(

				CXMLAttribute::schemaName ).c_str() );

			m_pMetadata = pBody->Clone();

			m_bMetadataAuto = TRUE;

			ModifyMetadata();

		}

	}

}



BOOL CLibraryFile::SetMetadata(CXMLElement*& pXML, BOOL bMerge, BOOL bOverwrite)

{

	AssumeLock( Library.m_pSection, "Library.m_pSection" );



	if ( m_pMetadata == NULL && pXML == NULL )

		// No need

		return TRUE;



	CSchemaPtr pSchema = NULL;



	if ( pXML != NULL )

	{

		// Try fully specified XML first, for example <videos ...><video ... /></videos>

		pSchema = SchemaCache.Get( pXML->GetAttributeValue( CXMLAttribute::schemaName ).c_str() );

		if ( pSchema == NULL )

		{

			// Then try short version, for example <video ... />

			pSchema = SchemaCache.Guess( pXML->GetName().c_str() );

			if ( pSchema == NULL )

			{

				pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

			}

			if ( pSchema )

			{

				// Recreate full XML

				if ( CXMLElement* pFullXML = pSchema->Instantiate( TRUE ) )

				{

					if ( pFullXML->AddElement( pXML ) )

						pXML = pFullXML;

					else

						delete pFullXML;

				}

			}

		}



		if ( pSchema == NULL || ! pSchema->Validate( pXML, TRUE ) )

			// Invalid XML

			return FALSE;



		if ( m_pMetadata && bMerge )

		{

			pXML->GetFirstElement()->Merge( m_pMetadata, ! bOverwrite );

		}



		if ( m_pMetadata && m_pSchema == pSchema &&

			m_pMetadata->Equals( pXML->GetFirstElement() ) )

			// No need

			return TRUE;

	}

	else

	{

		pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

	}



	Library.RemoveFile( this );



	delete m_pMetadata;



	m_pSchema		= pSchema;

	m_pMetadata		= pXML ? pXML->GetFirstElement()->Detach() : NULL;

	m_bMetadataAuto	= FALSE;



	delete pXML;

	pXML = NULL;



	ModifyMetadata();



	Library.AddFile( this );



	return TRUE;

}



BOOL CLibraryFile::MergeMetadata(CXMLElement*& pXML, BOOL bOverwrite)

{

	return SetMetadata( pXML, TRUE, bOverwrite );

}



BOOL CLibraryFile::MergeMetadata(const CXMLElement* pXML)

{

	BOOL bResult = FALSE;

	if ( CXMLElement* pCloned = pXML->Clone() )

	{

		bResult = SetMetadata( pCloned, TRUE, FALSE );

		delete pCloned;

	}

	return bResult;

}





void CLibraryFile::ModifyMetadata()

{

	m_bMetadataModified = TRUE;

	GetSystemTimeAsFileTime( &m_pMetadataTime );

}



std::wstring CLibraryFile::GetMetadataWords() const

{

	if ( m_pSchema != NULL && m_pMetadata != NULL )

	{

		return m_pSchema->GetIndexedWords( m_pMetadata );

	}

	else

	{

		return std::wstring();

	}

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile hash volume lookups



CTigerTree* CLibraryFile::GetTigerTree()

{

	if ( ! m_oTiger )

		// Not hashed yet

		return NULL;



	if ( ! m_pFolder )

		// Virtual file

		return NULL;



	CTigerTree* pTiger = new CTigerTree();

	if ( ! pTiger )

		// Out of memory

		return NULL;



	if ( ! LibraryHashDB.GetTiger( m_nIndex, pTiger ) )

	{

		delete pTiger;

		// Database error

		return NULL;

	}



	pTiger->SetupParameters( m_nSize );



	Hashes::TigerHash oRoot;

	pTiger->GetRoot( &oRoot[ 0 ] );

	oRoot.validate();

	if ( m_oTiger != oRoot )

	{

		// Wrong hash

		LibraryHashDB.DeleteTiger( m_nIndex );



		Library.RemoveFile( this );

		m_oTiger.clear();

		Library.AddFile( this );



		delete pTiger;

		return NULL;

	}



	// OK

	return pTiger;

}



CED2K* CLibraryFile::GetED2K()

{

	if ( ! m_oED2K )

		// Not hashed yet

		return NULL;



	if ( ! m_pFolder )

		// Virtual file

		return NULL;



	CED2K* pED2K = new CED2K();

	if ( ! pED2K )

		// Out of memory

		return NULL;



	if ( ! LibraryHashDB.GetED2K( m_nIndex, pED2K ) )

	{

		delete pED2K;

		// Database error

		return NULL;

	}



	Hashes::Ed2kHash oRoot;

	pED2K->GetRoot( &oRoot[ 0 ] );

	oRoot.validate();

	if ( m_oED2K != oRoot )

	{

		// Wrong hash

		LibraryHashDB.DeleteED2K( m_nIndex );



		Library.RemoveFile( this );

		m_oED2K.clear();

		Library.AddFile( this );



		delete pED2K;

		return NULL;

	}



	return pED2K;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile alternate sources



CSharedSource* CLibraryFile::AddAlternateSources(const wchar_t* pszURLs)

{

	if ( pszURLs == NULL ) return NULL;

	if ( *pszURLs == 0 ) return NULL;



	CSharedSource* pFirst = NULL;



	CMapStringToFILETIME oUrls;

	SplitStringToURLs( pszURLs, oUrls );




	for ( auto& [strURL, tSeen] : oUrls )

	{

		if ( CSharedSource* pSource = AddAlternateSource( strURL.c_str(), &tSeen ) )

		{

			pFirst = pSource;

		}

	}



	return pFirst;

}



CSharedSource* CLibraryFile::AddAlternateSource(const wchar_t* pszURL, const FILETIME* tSeen)

{

	if ( pszURL == NULL ) return NULL;

	if ( *pszURL == 0 ) return NULL;



	std::wstring strURL( pszURL );

	CShareazaURL pURL;



	FILETIME tSeenLocal = {};

	BOOL bSeen = tSeen && tSeen->dwLowDateTime && tSeen->dwHighDateTime;



	int32_t nPos = strURL.rfind(  ' '  );

	if ( nPos > 0 )

	{

		std::wstring strTime = strURL.substr( std::min( size_t(  nPos + 1  ), strURL.size() ) );

		strURL = strURL.substr( 0,  nPos  );

		strURL.erase( strURL.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( TimeFromString( strTime.c_str(), &tSeenLocal ) )

		{

			bSeen = TRUE;

			tSeen = &tSeenLocal;

		}

	}



	if ( ! pURL.Parse( strURL.c_str() ) ) return NULL;



	if ( Network.IsFirewalledAddress( &pURL.m_pAddress, Settings.Connection.IgnoreOwnIP ) ||

		 Network.IsReserved( (IN_ADDR*)&pURL.m_pAddress ) ) return NULL;



	if ( ! pURL.Equals( *this ) ) return NULL;



	for ( CSharedSource* pSource : m_pSources )

	{

		if ( _wcsicmp( pSource->m_sURL.c_str(), strURL.c_str() ) == 0 )

		{

			pSource->Freshen( bSeen ? tSeen : NULL );

			return pSource;

		}

	}



	CSharedSource* pSource = new CSharedSource( strURL.c_str(), bSeen ? tSeen : NULL );

	m_pSources.push_back( pSource );



	return pSource;

}



std::wstring CLibraryFile::GetAlternateSources(std::list< std::wstring >* pState, int32_t nMaximum, PROTOCOLID nProtocol)

{

	std::wstring strSources;

	SYSTEMTIME stNow;

	FILETIME ftNow;



	GetSystemTime( &stNow );

	SystemTimeToFileTime( &stNow, &ftNow );



	for ( CSharedSource* pSource : m_pSources )

	{

		if ( ! pSource->IsExpired( ftNow ) &&

			 ( pState == NULL || std::find( pState->begin(), pState->end(), pSource->m_sURL ) == pState->end() ) )

		{

			if ( ( nProtocol == PROTOCOL_HTTP ) && ( wcsncmp( pSource->m_sURL.c_str(), L"http://", 7 ) != 0 ) )

				continue;



			if ((nProtocol == PROTOCOL_SSL) && (wcsncmp(pSource->m_sURL.c_str(), L"https://", 8) != 0))

				continue;



			if ( pState != NULL ) pState->push_back( pSource->m_sURL );



			if ( pSource->m_sURL.find(  L"Zhttp://"  ) != std::wstring::npos ||

				pSource->m_sURL.find(  L"Z%2C http://"  ) != std::wstring::npos )

			{

				// Ignore buggy URLs

				TRACE( "CLibraryFile::GetAlternateSources() Bad URL: %s\n", AnsiEncode(pSource->m_sURL.c_str()).c_str() );

			}

			else

			{

				std::wstring strURL = pSource->m_sURL;

				/* Replace */ for ( size_t rpos = 0; ( rpos = strURL.find(  L",", rpos ) ) != std::wstring::npos; ) { strURL.replace( rpos, wcslen(  L"," ),  L"%2C"  ); rpos += wcslen(  L"%2C"  ); };



				if ( strSources.length() ) strSources += L", ";

				strSources += strURL;

				strSources += ' ';

				strSources += TimeToString( &pSource->m_pTime );

			}



			if ( nMaximum == 1 ) break;

			else if ( nMaximum > 1 ) nMaximum --;

		}

	}



	return strSources;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile XML serialization



//////////////////////////////////////////////////////////////////////

// CXMLElement <-> tinyxml2 conversion for metadata trees



static CXMLElement* ImportXmlElement(const tinyxml2::XMLElement* pSrc)

{

	if ( pSrc == NULL )

		return NULL;



	CXMLElement* pElem = new CXMLElement( NULL, Conv::Wide( pSrc->Name() ).c_str() );



	for ( const tinyxml2::XMLAttribute* pAttr = pSrc->FirstAttribute() ; pAttr ; pAttr = pAttr->Next() )

		pElem->AddAttribute( Conv::Wide( pAttr->Name() ).c_str(), Conv::Wide( pAttr->Value() ).c_str() );



	for ( const tinyxml2::XMLNode* pChild = pSrc->FirstChild() ; pChild ; pChild = pChild->NextSibling() )

	{

		if ( const tinyxml2::XMLText* pText = pChild->ToText() )

		{

			std::wstring strValue = pElem->GetValue();

			strValue += Conv::Wide( pText->Value() );

			pElem->SetValue( strValue );

		}

		else if ( const tinyxml2::XMLElement* pSub = pChild->ToElement() )

		{

			CXMLElement* pChildElem = ImportXmlElement( pSub );

			if ( pChildElem )

				pElem->AddElement( pChildElem );

		}

	}



	return pElem;

}



static void ExportXmlElement(const CXMLElement* pSrc, tinyxml2::XMLDocument& oDoc, tinyxml2::XMLElement* pParent)

{

	if ( pSrc == NULL || pParent == NULL )

		return;



	tinyxml2::XMLElement* pElem = oDoc.NewElement( Conv::Utf8( pSrc->GetName() ).c_str() );

	if ( pElem == NULL )

		return;

	pParent->InsertEndChild( pElem );



	for ( auto pos = pSrc->GetAttributes().begin() ; pos != pSrc->GetAttributes().end() ; )

	{

		const CXMLAttribute* pAttr = (pos++)->second;

		pElem->SetAttribute( Conv::Utf8( pAttr->GetName() ).c_str(), Conv::Utf8( pAttr->GetValue() ).c_str() );

	}



	std::wstring strValue = pSrc->GetValue();

	if ( ! strValue.empty() )

		pElem->SetText( Conv::Utf8( strValue ).c_str() );



	for ( auto pos = pSrc->GetElements().begin() ; pos != pSrc->GetElements().end() ; )

		ExportXmlElement( *pos++, oDoc, pElem );

}



//////////////////////////////////////////////////////////////////////



void CLibraryFile::ToXML(tinyxml2::XMLElement* pNode)

{

	{ std::string strVal = Conv::Utf8( m_sName ); if ( !strVal.empty() ) (pNode)->SetAttribute( "name", strVal.c_str() ); };

	(pNode)->SetAttribute( "index", (uint32_t)m_nIndex );

	(pNode)->SetAttribute( "size", (uint64_t)m_nSize );

	{ std::string strTime = Conv::FileTimeToIso( m_pTime ); if ( !strTime.empty() ) (pNode)->SetAttribute( "modified", strTime.c_str() ); };

	(pNode)->SetAttribute( "shared", Conv::TriToStr( m_bShared ) );



	(pNode)->SetAttribute( "virtualSize", (uint64_t)m_nVirtualSize );

	if ( m_nVirtualSize > 0 )

		(pNode)->SetAttribute( "virtualBase", (uint64_t)m_nVirtualBase );



	if ( m_oSHA1 ) (pNode)->SetAttribute( "sha1", Conv::Utf8( (m_oSHA1).toString< Hashes::base16Encoding >() ).c_str() );

	if ( m_oTiger ) (pNode)->SetAttribute( "tiger", Conv::Utf8( (m_oTiger).toString< Hashes::base16Encoding >() ).c_str() );

	if ( m_oMD5 ) (pNode)->SetAttribute( "md5", Conv::Utf8( (m_oMD5).toString< Hashes::base16Encoding >() ).c_str() );

	if ( m_oED2K ) (pNode)->SetAttribute( "ed2k", Conv::Utf8( (m_oED2K).toString< Hashes::base16Encoding >() ).c_str() );

	if ( m_oBTH ) (pNode)->SetAttribute( "bth", Conv::Utf8( (m_oBTH).toString< Hashes::base16Encoding >() ).c_str() );

	(pNode)->SetAttribute( "verify", Conv::TriToStr( m_bVerify ) );



	if ( m_pSchema != NULL && m_pMetadata != NULL )

	{

		{ std::string strVal = Conv::Utf8( m_pSchema->GetURI() ); if ( !strVal.empty() ) (pNode)->SetAttribute( "schema", strVal.c_str() ); };

		tinyxml2::XMLElement* pMetadata = (pNode)->InsertNewChildElement( "metadata" );

		ExportXmlElement( m_pMetadata, *pNode->GetDocument(), pMetadata );

	}



	(pNode)->SetAttribute( "rating", m_nRating );

	{ std::string strVal = Conv::Utf8( m_sComments ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comments", strVal.c_str() ); };

	{ std::string strVal = Conv::Utf8( m_sShareTags ); if ( !strVal.empty() ) (pNode)->SetAttribute( "shareTags", strVal.c_str() ); };

	(pNode)->SetAttribute( "metadataAuto", m_bMetadataAuto != FALSE );

	{ std::string strTime = Conv::FileTimeToIso( m_pMetadataTime ); if ( !strTime.empty() ) (pNode)->SetAttribute( "metadataTime", strTime.c_str() ); };

	m_bMetadataModified = FALSE;



	(pNode)->SetAttribute( "hitsTotal", (uint32_t)m_nHitsTotal );

	(pNode)->SetAttribute( "uploadsTotal", (uint32_t)m_nUploadsTotal );

	(pNode)->SetAttribute( "bogus", m_bBogus != FALSE );



	if ( ! m_pSources.empty() )

	{

		tinyxml2::XMLElement* pSources = (pNode)->InsertNewChildElement( "sources" );

		for ( CSharedSource* pSource : m_pSources )

		{

			pSource->ToXML( (pSources)->InsertNewChildElement( "source" ) );

		}

	}

}



bool CLibraryFile::FromXML(const tinyxml2::XMLElement* pNode)

{

	if ( pNode == NULL )

		return false;



	m_sName = Conv::Wide( (pNode)->Attribute( "name" ) );

	if ( m_sName.empty() )

		return false;



	m_nIndex = (uint32_t)(pNode)->UnsignedAttribute( "index" );

	m_nSize = (pNode)->Unsigned64Attribute( "size" );

	Conv::IsoToFileTime( (pNode)->Attribute( "modified" ), m_pTime );

	m_bShared = Conv::StrToTri( (pNode)->Attribute( "shared" ), TRI_UNKNOWN );



	m_nVirtualSize = (pNode)->Unsigned64Attribute( "virtualSize" );

	m_nVirtualBase = ( m_nVirtualSize > 0 ) ? (pNode)->Unsigned64Attribute( "virtualBase" ) : 0;



	m_oSHA1.clear();

	{ const char* pszHash = (pNode)->Attribute( "sha1" ); if ( pszHash && *pszHash ) (m_oSHA1).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_oTiger.clear();

	{ const char* pszHash = (pNode)->Attribute( "tiger" ); if ( pszHash && *pszHash ) (m_oTiger).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_oMD5.clear();

	{ const char* pszHash = (pNode)->Attribute( "md5" ); if ( pszHash && *pszHash ) (m_oMD5).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_oED2K.clear();

	{ const char* pszHash = (pNode)->Attribute( "ed2k" ); if ( pszHash && *pszHash ) (m_oED2K).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_oBTH.clear();

	{ const char* pszHash = (pNode)->Attribute( "bth" ); if ( pszHash && *pszHash ) (m_oBTH).fromString< Hashes::base16Encoding >( Conv::Wide( pszHash ).c_str() ); };

	m_bVerify = Conv::StrToTri( (pNode)->Attribute( "verify" ), TRI_UNKNOWN );



	const std::wstring strURI = Conv::Wide( (pNode)->Attribute( "schema" ) );

	const tinyxml2::XMLElement* pMetadata = pNode->FirstChildElement( "metadata" );

	if ( ! strURI.empty() && pMetadata != NULL )

	{

		const tinyxml2::XMLElement* pMetaRoot = pMetadata->FirstChildElement();

		if ( pMetaRoot != NULL )

		{

			m_pMetadata = ImportXmlElement( pMetaRoot );

			if ( m_pMetadata == NULL )

				RazaThrowMemoryException();

			m_pSchema = SchemaCache.Get( strURI.c_str() );

			if ( m_pSchema == NULL )

			{

				delete m_pMetadata;

				m_pMetadata = NULL;

			}

			else if ( m_nBitrate == 0 )

			{

				QWORD nLength = 0;

				std::wstring sMinutes = m_pMetadata->GetAttributeValue( L"minutes" );

				std::wstring sSeconds = m_pMetadata->GetAttributeValue( L"seconds" );

				if ( ! sMinutes.empty() )

				{

					double nMins = 0.0;

					swscanf_s( sMinutes.c_str(), L"%lf", &nMins );

					nLength = (QWORD)( nMins * (double)60 );	// Convert to seconds

				}

				if ( ! sSeconds.empty() )

					swscanf_s( sSeconds.c_str(), L"%I64i", &nLength );



				if ( m_nSize > 0 && nLength > 0 )

					m_nBitrate = ( m_nSize / nLength ) * 8;

			}

		}

	}

	if ( m_pSchema == NULL )

	{

		m_pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

	}



	m_nRating = (int32_t)(pNode)->IntAttribute( "rating" );

	m_sComments = Conv::Wide( (pNode)->Attribute( "comments" ) );

	m_sShareTags = Conv::Wide( (pNode)->Attribute( "shareTags" ) );

	m_bMetadataAuto = (pNode)->BoolAttribute( "metadataAuto", false ) ? TRUE : FALSE;

	Conv::IsoToFileTime( (pNode)->Attribute( "metadataTime" ), m_pMetadataTime );

	m_bMetadataModified = FALSE;



	m_nHitsTotal = (uint32_t)(pNode)->UnsignedAttribute( "hitsTotal" );

	m_nUploadsTotal = (uint32_t)(pNode)->UnsignedAttribute( "uploadsTotal" );

	m_bBogus = (pNode)->BoolAttribute( "bogus", false ) ? TRUE : FALSE;



	SYSTEMTIME stNow;

	FILETIME ftNow;

	GetSystemTime( &stNow );

	SystemTimeToFileTime( &stNow, &ftNow );



	for ( const tinyxml2::XMLElement* pSources = pNode->FirstChildElement( "sources" ) ; pSources ; pSources = pSources->NextSiblingElement( "sources" ) )

	{

		for ( const tinyxml2::XMLElement* pSourceElem = pSources->FirstChildElement( "source" ) ; pSourceElem ; pSourceElem = pSourceElem->NextSiblingElement( "source" ) )

		{

			CSharedSource* pSource = new CSharedSource();

			if ( ! pSource->FromXML( pSourceElem ) )

			{

				delete pSource;

				continue;

			}

			if ( ! pSource->IsExpired( ftNow ) )

				m_pSources.push_back( pSource );	// Ownership transferred to m_pSources

			else

				delete pSource;

		}

	}



	return true;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile serialize





//////////////////////////////////////////////////////////////////////

// CLibraryFile threaded scan



BOOL CLibraryFile::ThreadScan(uint32_t nScanCookie, QWORD nSize, FILETIME* pTime/*, const wchar_t* pszMetaData*/)

{

	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	assert( m_pFolder );



	m_nScanCookie = nScanCookie;



	if ( m_nSize != nSize || CompareFileTime( &m_pTime, pTime ) != 0 )

	{

		Library.RemoveFile( this );



		CopyMemory( &m_pTime, pTime, sizeof(FILETIME) );

		m_nSize = nSize;



		m_oSHA1.clear();

		m_oTiger.clear();

		m_oMD5.clear();

		m_oED2K.clear();



		Library.AddFile( this );



		m_nUpdateCookie++;



		return TRUE;

	}

	else

	{

		// If file is already in library but hashing was delayed - hash it again.

		// Without -hash/-starthash, pre-existing unhashed files are not

		// re-queued by periodic folder scans (no automatic hashing).

		if ( m_nIndex && ! IsHashed() && theApp.m_bHashing )

		{

			LibraryBuilder.Add( this );

		}



		return m_bMetadataModified;

	}

}



BOOL CLibraryFile::IsReadable() const

{

	if ( ! m_pFolder )

		return FALSE;



	HANDLE hFile = CreateFile( ( std::wstring( L"\\\\?\\" ) + GetPath() ).c_str(), GENERIC_READ,

		FILE_SHARE_READ | FILE_SHARE_DELETE, NULL,

		OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL );

	if ( hFile != INVALID_HANDLE_VALUE )

	{

		CloseHandle( hFile );

		return TRUE;

	}

	return FALSE;

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile delete handler

// bDeleteGhost is used only when deleting ghost files



void CLibraryFile::OnDelete(BOOL bDeleteGhost, TRISTATE bCreateGhost)

{

	if ( m_pFolder )

	{

		if ( bCreateGhost == TRI_TRUE )

		{

			if ( ! IsRated() )

			{

				std::wstring strTransl = L"Ghost File";

				std::wstring strUntransl;

				strUntransl = L"Ghost File";

				if ( strTransl == strUntransl )

				{

					m_sComments = strUntransl;

				}

				else

				{

					m_sComments = strTransl + L" (" + strUntransl + L")";

				}

			}

			Ghost();

			return;

		}

		else if ( IsRated() && bCreateGhost != TRI_FALSE )

		{

			Ghost();

			return;

		}

	}



	// Remove file from all albums and folders

	LibraryFolders.OnFileDelete( this, bDeleteGhost );



	// Remove file from library history

	LibraryHistory.OnFileDelete( this );



	// Remove tiger/ed2k hash trees

	LibraryHashDB.DeleteAll( m_nIndex );



	delete this;

}



void CLibraryFile::Ghost()

{

	AssumeLock( Library.m_pSection, "Library.m_pSection" );



	SYSTEMTIME pTime;

	GetSystemTime( &pTime );

	SystemTimeToFileTime( &pTime, &m_pTime );



	// Remove file from library maps, builder and dictionaries

	Library.RemoveFile( this );



	// Remove file from all albums and folders (skipping ghost files)

	LibraryFolders.OnFileDelete( this, FALSE );



	// Remove file from library history

	LibraryHistory.OnFileDelete( this );



	// Remove tiger/ed2k hash trees

	LibraryHashDB.DeleteAll( m_nIndex );



	m_pFolder = NULL;

	m_sPath.clear();

	Library.AddFile( this );

}



//////////////////////////////////////////////////////////////////////

// CLibraryFile download verification



BOOL CLibraryFile::OnVerifyDownload(const CLibraryRecent* pRecent)

{

	assert( IsAvailable() );

	assert( IsHashed() );



	if ( Settings.Downloads.VerifyFiles && m_bVerify == TRI_UNKNOWN && m_nVirtualSize == 0 )

	{

		if ( (bool)m_oSHA1 && (bool)pRecent->m_oSHA1 && pRecent->m_oSHA1.isTrusted() )

		{

			m_bVerify = ( m_oSHA1 == pRecent->m_oSHA1 ) ? TRI_TRUE : TRI_FALSE;

		}

		if ( m_bVerify != TRI_FALSE && (bool)m_oTiger && (bool)pRecent->m_oTiger && pRecent->m_oTiger.isTrusted() )

		{

			m_bVerify = ( m_oTiger == pRecent->m_oTiger ) ? TRI_TRUE : TRI_FALSE;

		}

		if ( m_bVerify != TRI_FALSE && (bool)m_oED2K && (bool)pRecent->m_oED2K && pRecent->m_oED2K.isTrusted() )

		{

			m_bVerify = ( m_oED2K == pRecent->m_oED2K ) ? TRI_TRUE : TRI_FALSE;

		}

		if ( m_bVerify != TRI_FALSE && (bool)m_oMD5 && (bool)pRecent->m_oMD5 && pRecent->m_oMD5.isTrusted() )

		{

			m_bVerify = ( m_oMD5 == pRecent->m_oMD5 ) ? TRI_TRUE : TRI_FALSE;

		}

		if ( m_bVerify != TRI_FALSE && (bool)m_oBTH && (bool)pRecent->m_oBTH && pRecent->m_oBTH.isTrusted() )

		{

			m_bVerify = ( m_oBTH == pRecent->m_oBTH ) ? TRI_TRUE : TRI_FALSE;

		}



		Downloads.OnVerify( this, m_bVerify );



		if ( m_bVerify == TRI_TRUE )

		{

			wprintf( L"Successfully verified download \"%s\".\n", m_sName.c_str() );

		}

		else if ( m_bVerify == TRI_FALSE )

		{

			m_bShared = TRI_FALSE;

			wprintf( L"WARNING: Download \"%s\" failed verification, it may not be the file you intended to download!\n", m_sName.c_str() );

			return FALSE;

		}

	}



	AddAlternateSources( pRecent->m_sSources.c_str() );



	return TRUE;

}





//////////////////////////////////////////////////////////////////////

// CSharedSource construction



CSharedSource::CSharedSource(const wchar_t* pszURL, const FILETIME* pTime)

{

	ZeroMemory( &m_pTime, sizeof( m_pTime ) );



	if ( pszURL != NULL )

	{

		m_sURL = pszURL;

		Freshen( pTime );

	}

}



void CSharedSource::ToXML(tinyxml2::XMLElement* pNode) const

{

	{ std::string strVal = Conv::Utf8( m_sURL ); if ( !strVal.empty() ) (pNode)->SetAttribute( "url", strVal.c_str() ); };

	{ std::string strTime = Conv::FileTimeToIso( m_pTime ); if ( !strTime.empty() ) (pNode)->SetAttribute( "seen", strTime.c_str() ); };

}



bool CSharedSource::FromXML(const tinyxml2::XMLElement* pNode)

{

	if ( pNode == NULL )

		return false;



	m_sURL = Conv::Wide( (pNode)->Attribute( "url" ) );

	if ( m_sURL.empty() )

		return false;



	if ( ! Conv::IsoToFileTime( (pNode)->Attribute( "seen" ), m_pTime ) )

		Freshen();



	return true;

}





void CSharedSource::Freshen(const FILETIME* pTime)

{

	SYSTEMTIME tNow1;

	GetSystemTime( &tNow1 );



	if ( pTime != NULL )

	{

		FILETIME tNow2;



		SystemTimeToFileTime( &tNow1, &tNow2 );

		(LONGLONG&)tNow2 += 10000000;



		if ( CompareFileTime( pTime, &tNow2 ) <= 0 )

		{

			m_pTime = *pTime;

		}

		else

		{

			SystemTimeToFileTime( &tNow1, &m_pTime );

		}

	}

	else

	{

		SystemTimeToFileTime( &tNow1, &m_pTime );

	}

}



BOOL CSharedSource::IsExpired(FILETIME& tNow) const

{

	LONGLONG nElapse = *((LONGLONG*)&tNow) - *((LONGLONG*)&m_pTime);

	return nElapse > (LONGLONG)Settings.Library.SourceExpire * 10000000;

}

