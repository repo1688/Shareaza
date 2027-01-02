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

	m_pNextSHA1			( nullptr )

,	m_pNextTiger		( nullptr )

,	m_pNextED2K			( nullptr )

,	m_pNextBTH			( nullptr )

,	m_pNextMD5			( nullptr )

,	m_nScanCookie		( 0ul )

,	m_nUpdateCookie		( 0ul )

,	m_nSelectCookie		( 0ul )

,	m_pFolder			( pFolder )

,	m_nIndex			( 0ul )

,	m_bShared			( TRI_UNKNOWN )

,	m_nVirtualBase		( 0ull )

,	m_nVirtualSize		( 0ull )

,	m_bVerify			( TRI_UNKNOWN )

,	m_pSchema			( nullptr )

,	m_pMetadata			( nullptr )

,	m_bMetadataAuto		( false )

,	m_bMetadataModified	( false )

,	m_nRating			( 0 )

,	m_nUploadsToday		( 0ul )

,	m_nUploadsTotal		( 0ul )

,	m_bBogus			( false )

,	m_nHitsToday		( 0ul )

,	m_nHitsTotal		( 0ul )

,	m_nSearchCookie		( 0ul )

,	m_nSearchWords		( 0ul )

,	m_pNextHit			( nullptr )

,	m_bNewFile			( false )

,	m_tCreateTime		( 0 )

{

	std::memset( &m_pTime, 0,  sizeof(m_pTime) );

	std::memset( &m_pMetadataTime, 0,  sizeof(m_pMetadataTime) );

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

	assert( Library.LookupFile( m_nIndex ) == nullptr );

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

		return RazaJoinPath( m_pFolder->m_sPath, m_sName );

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

			if ( pFolder->m_pParent == nullptr )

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

		str = RazaJoinPath( m_pFolder->m_sPath.substr( std::min( size_t(  nBase + 1  ), m_pFolder->m_sPath.size() ) ), m_sName );

	}

	ToLower( str );

	return str;

}

CXMLElement* CLibraryFile::CreateXML(CXMLElement* pRoot, bool bSharedOnly, XmlType nType) const

{

	if ( bSharedOnly && ! IsShared() )

		return nullptr;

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

				str = std::to_wstring( GetSize() );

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

		RazaStrICmp( m_pMetadata->GetAttributeValue( L"privateflag", L"true" ).c_str(), L"true" ) == 0 );

}

uint32_t CLibraryFile::GetCreationTime()

{

	if ( m_tCreateTime )

		return m_tCreateTime;

	if ( m_pFolder && m_pFolder->IsOffline() )

		return 0;

	uv_fs_t oStat = {};
	const int nStat = uv_fs_stat( nullptr, &oStat, RazaUtf16ToUtf8( GetPath().c_str() ).c_str(), nullptr );
	if ( nStat != 0 )
	{
		uv_fs_req_cleanup( &oStat );
		return 0;
	}
	const uint64_t nSec = static_cast< uint64_t >( oStat.statbuf.st_mtim.tv_sec );
	uv_fs_req_cleanup( &oStat );

	return m_tCreateTime = static_cast< uint32_t >( nSec );

}

bool CLibraryFile::CheckFileAttributes(uint64_t nSize, bool bSharedOnly, bool bAvailableOnly) const

{

	return ( nSize == SIZE_UNKNOWN || nSize == 0 || nSize == m_nSize ) &&

		( ! bAvailableOnly || m_pFolder ) &&

		( ! bSharedOnly || IsShared() );

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile schema URI test

bool CLibraryFile::IsSchemaURI(const wchar_t* pszURI) const

{

	if ( m_pSchema == nullptr )

	{

		return ( pszURI == nullptr || *pszURI == 0 );

	}

	else

	{

		return m_pSchema->CheckURI( pszURI );

	}

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile rated (or commented)

bool CLibraryFile::IsRated() const

{

	return ( m_nRating || m_sComments.length() );

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile rated but have no metadata

bool CLibraryFile::IsHashed() const

{

	return m_oSHA1 && m_oTiger && m_oMD5 && m_oED2K; // m_oBTH ignored

}

bool CLibraryFile::IsNewFile() const

{

	return m_bNewFile;

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile rebuild hashes and metadata

//////////////////////////////////////////////////////////////////////

// CLibraryFile rename

bool CLibraryFile::Rename(const wchar_t* pszName)

{

	if ( ! m_pFolder ) return false;

	if ( ! pszName || ! *pszName ) return false;

	if ( wcschr( pszName, '\\' ) ) return false;

	std::wstring strNew = RazaJoinPath( m_pFolder->m_sPath, pszName );

	// Close the file handle

	theApp.OnRename( GetPath().c_str() );

	uv_fs_t oFsM23 = {}; const int nResM23 = uv_fs_rename( nullptr, &oFsM23, RazaUtf16ToUtf8( GetPath().c_str() ).c_str(), RazaUtf16ToUtf8( strNew.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM23 ); if ( nResM23 == 0 )

	{

		// Success. Tell the file to use its new name

		theApp.OnRename( GetPath().c_str(), strNew.c_str() );

	}

	else

	{

		// Failure. Continue using its old name

		theApp.OnRename( GetPath().c_str(), GetPath().c_str() );

		return false;

	}

	Library.RemoveFile( this );

	m_sName = pszName;

	m_pFolder->OnFileRename( this );

	Library.AddFile( this );

	return true;

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile delete

bool CLibraryFile::Delete(bool bDeleteGhost)

{

	if ( m_pFolder )

	{

		// Delete file

		bool bToRecycleBin = true;

		if ( ! DeleteFileEx( GetPath().c_str(), true, bToRecycleBin, true ) )

		{

			return false;

		}

	}

	OnDelete( bDeleteGhost );

	return true;

}

bool CLibraryFile::AddMetadata(const CLibraryFile* pFile)

{

	bool bAdded = false;

	for ( const CSharedSource* pSource : pFile->m_pSources )

	{

		if ( AddAlternateSource( pSource->m_sURL.c_str(), &pSource->m_pTime ) )

		{

			bAdded = true;

		}

	}

	if ( pFile->m_oBTH && ! m_oBTH )

	{

		m_oBTH = pFile->m_oBTH;

		bAdded = true;

	}

	if ( pFile->m_bVerify == TRI_FALSE && m_bVerify != TRI_FALSE )

	{

		m_bVerify = TRI_FALSE;

		SetShared( false );

		bAdded = true;

	}

	if ( pFile->m_bBogus && ! m_bBogus )

	{

		m_bBogus = true;

		bAdded = true;

	}

	if ( pFile->m_nHitsToday || pFile->m_nHitsTotal || pFile->m_nUploadsToday || pFile->m_nUploadsTotal )

	{

		m_nHitsToday += pFile->m_nHitsToday;

		m_nHitsTotal += pFile->m_nHitsTotal;

		m_nUploadsToday += pFile->m_nUploadsToday;

		m_nUploadsTotal += pFile->m_nUploadsTotal;

		bAdded = true;

	}

	if ( pFile->m_pSchema && ! m_pSchema )

	{

		m_pSchema = pFile->m_pSchema;

		bAdded = true;

	}

	if ( pFile->m_pMetadata )

	{

		CXMLElement* pXML = pFile->m_pMetadata->Clone();

		if ( ! m_pMetadata || pXML->Merge( m_pMetadata, true ) )

		{

			delete m_pMetadata;

			m_pMetadata = pXML;

			m_bMetadataAuto = pFile->m_bMetadataAuto;

			bAdded = true;

		}

		else

		{

			delete pXML;

		}

	}

	if ( pFile->m_nRating && ! m_nRating )

	{

		m_nRating = pFile->m_nRating;

		bAdded = true;

	}

	if ( ! pFile->m_sComments.empty() && m_sComments.empty() )

	{

		std::wstring strUntransl;

		strUntransl = L"Ghost File";

		if ( StrIStr( pFile->m_sComments.c_str(), strUntransl.c_str() ) == nullptr )

		{

			m_sComments = pFile->m_sComments;

			bAdded = true;

		}

	}

	if ( ! pFile->m_sShareTags.empty() && m_sShareTags.empty() )

	{

		m_sShareTags = pFile->m_sShareTags;

		bAdded = true;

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

		m_bBogus = true;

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

			bool bMetadataAuto = m_bMetadataAuto;

			if ( MergeMetadata( pDownload->m_pXML ) )

			{

				// Preserve flag

				m_bMetadataAuto = bMetadataAuto;

			}

		}

		else if ( CXMLElement* pBody = pDownload->m_pXML->GetFirstElement() )

		{

			// Recreate metadata

			#ifndef NDEBUG
			fprintf( stderr, "Using download XML:%s", AnsiEncode(pBody->ToString( false, true ).c_str()).c_str() );
			#else
			;
			#endif

			m_pSchema = SchemaCache.Get( pDownload->m_pXML->GetAttributeValue(

				CXMLAttribute::schemaName ).c_str() );

			m_pMetadata = pBody->Clone();

			m_bMetadataAuto = true;

			ModifyMetadata();

		}

	}

}

bool CLibraryFile::SetMetadata(CXMLElement*& pXML, bool bMerge, bool bOverwrite)

{
	if ( m_pMetadata == nullptr && pXML == nullptr )

		// No need

		return true;

	CSchemaPtr pSchema = nullptr;

	if ( pXML != nullptr )

	{

		// Try fully specified XML first, for example <videos ...><video ... /></videos>

		pSchema = SchemaCache.Get( pXML->GetAttributeValue( CXMLAttribute::schemaName ).c_str() );

		if ( pSchema == nullptr )

		{

			// Then try short version, for example <video ... />

			pSchema = SchemaCache.Guess( pXML->GetName().c_str() );

			if ( pSchema == nullptr )

			{

				pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

			}

			if ( pSchema )

			{

				// Recreate full XML

				if ( CXMLElement* pFullXML = pSchema->Instantiate( true ) )

				{

					if ( pFullXML->AddElement( pXML ) )

						pXML = pFullXML;

					else

						delete pFullXML;

				}

			}

		}

		if ( pSchema == nullptr || ! pSchema->Validate( pXML, true ) )

			// Invalid XML

			return false;

		if ( m_pMetadata && bMerge )

		{

			pXML->GetFirstElement()->Merge( m_pMetadata, ! bOverwrite );

		}

		if ( m_pMetadata && m_pSchema == pSchema &&

			m_pMetadata->Equals( pXML->GetFirstElement() ) )

			// No need

			return true;

	}

	else

	{

		pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

	}

	Library.RemoveFile( this );

	delete m_pMetadata;

	m_pSchema		= pSchema;

	m_pMetadata		= pXML ? pXML->GetFirstElement()->Detach() : nullptr;

	m_bMetadataAuto	= false;

	delete pXML;

	pXML = nullptr;

	ModifyMetadata();

	Library.AddFile( this );

	return true;

}

bool CLibraryFile::MergeMetadata(CXMLElement*& pXML, bool bOverwrite)

{

	return SetMetadata( pXML, true, bOverwrite );

}

bool CLibraryFile::MergeMetadata(const CXMLElement* pXML)

{

	bool bResult = false;

	if ( CXMLElement* pCloned = pXML->Clone() )

	{

		bResult = SetMetadata( pCloned, true, false );

		delete pCloned;

	}

	return bResult;

}

void CLibraryFile::ModifyMetadata()

{

	m_bMetadataModified = true;

	m_pMetadataTime = std::chrono::system_clock::now();

}

std::wstring CLibraryFile::GetMetadataWords() const

{

	if ( m_pSchema != nullptr && m_pMetadata != nullptr )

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

		return nullptr;

	if ( ! m_pFolder )

		// Virtual file

		return nullptr;

	CTigerTree* pTiger = new CTigerTree();

	if ( ! pTiger )

		// Out of memory

		return nullptr;

	if ( ! LibraryHashDB.GetTiger( m_nIndex, pTiger ) )

	{

		delete pTiger;

		// Database error

		return nullptr;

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

		return nullptr;

	}

	// OK

	return pTiger;

}

CED2K* CLibraryFile::GetED2K()

{

	if ( ! m_oED2K )

		// Not hashed yet

		return nullptr;

	if ( ! m_pFolder )

		// Virtual file

		return nullptr;

	CED2K* pED2K = new CED2K();

	if ( ! pED2K )

		// Out of memory

		return nullptr;

	if ( ! LibraryHashDB.GetED2K( m_nIndex, pED2K ) )

	{

		delete pED2K;

		// Database error

		return nullptr;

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

		return nullptr;

	}

	return pED2K;

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile alternate sources

CSharedSource* CLibraryFile::AddAlternateSources(const wchar_t* pszURLs)

{

	if ( pszURLs == nullptr ) return nullptr;

	if ( *pszURLs == 0 ) return nullptr;

	CSharedSource* pFirst = nullptr;

	SourceSeenMap oUrls;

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

CSharedSource* CLibraryFile::AddAlternateSource(const wchar_t* pszURL, const std::chrono::system_clock::time_point* tSeen)

{

	if ( pszURL == nullptr ) return nullptr;

	if ( *pszURL == 0 ) return nullptr;

	std::wstring strURL( pszURL );

	CShareazaURL pURL;

	std::chrono::system_clock::time_point tSeenLocal = {};

	bool bSeen = tSeen && *tSeen != std::chrono::system_clock::time_point();

	int32_t nPos = strURL.rfind(  ' '  );

	if ( nPos > 0 )

	{

		std::wstring strTime = strURL.substr( std::min( size_t(  nPos + 1  ), strURL.size() ) );

		strURL = strURL.substr( 0,  nPos  );

		strURL.erase( strURL.find_last_not_of( L" \t\r\n" ) + 1 );

		if ( TimeFromString( strTime.c_str(), &tSeenLocal ) )

		{

			bSeen = true;

			tSeen = &tSeenLocal;

		}

	}

	if ( ! pURL.Parse( strURL.c_str() ) ) return nullptr;

	if ( Network.IsFirewalledAddress( &pURL.m_pAddress, Settings.Connection.IgnoreOwnIP ) ||

		 Network.IsReserved( (in_addr*)&pURL.m_pAddress ) ) return nullptr;

	if ( ! pURL.Equals( *this ) ) return nullptr;

	for ( CSharedSource* pSource : m_pSources )

	{

		if ( RazaStrICmp( pSource->m_sURL.c_str(), strURL.c_str() ) == 0 )

		{

			pSource->Freshen( bSeen ? tSeen : nullptr );

			return pSource;

		}

	}

	CSharedSource* pSource = new CSharedSource( strURL.c_str(), bSeen ? tSeen : nullptr );

	m_pSources.push_back( pSource );

	return pSource;

}

std::wstring CLibraryFile::GetAlternateSources(std::list< std::wstring >* pState, int32_t nMaximum, PROTOCOLID nProtocol)

{

	std::wstring strSources;

	const auto ftNow = std::chrono::system_clock::now();

	for ( CSharedSource* pSource : m_pSources )

	{

		if ( ! pSource->IsExpired( ftNow ) &&

			 ( pState == nullptr || std::find( pState->begin(), pState->end(), pSource->m_sURL ) == pState->end() ) )

		{

			if ( ( nProtocol == PROTOCOL_HTTP ) && ( wcsncmp( pSource->m_sURL.c_str(), L"http://", 7 ) != 0 ) )

				continue;

			if ((nProtocol == PROTOCOL_SSL) && (wcsncmp(pSource->m_sURL.c_str(), L"https://", 8) != 0))

				continue;

			if ( pState != nullptr ) pState->push_back( pSource->m_sURL );

			if ( pSource->m_sURL.find(  L"Zhttp://"  ) != std::wstring::npos ||

				pSource->m_sURL.find(  L"Z%2C http://"  ) != std::wstring::npos )

			{

				// Ignore buggy URLs

				#ifndef NDEBUG
				fprintf( stderr, "CLibraryFile::GetAlternateSources() Bad URL: %s\n", AnsiEncode(pSource->m_sURL.c_str()).c_str() );
				#else
				;
				#endif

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

	if ( pSrc == nullptr )

		return nullptr;

	CXMLElement* pElem = new CXMLElement( nullptr, Conv::Wide( pSrc->Name() ).c_str() );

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

	if ( pSrc == nullptr || pParent == nullptr )

		return;

	tinyxml2::XMLElement* pElem = oDoc.NewElement( Conv::Utf8( pSrc->GetName() ).c_str() );

	if ( pElem == nullptr )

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

	if ( m_pSchema != nullptr && m_pMetadata != nullptr )

	{

		{ std::string strVal = Conv::Utf8( m_pSchema->GetURI() ); if ( !strVal.empty() ) (pNode)->SetAttribute( "schema", strVal.c_str() ); };

		tinyxml2::XMLElement* pMetadata = (pNode)->InsertNewChildElement( "metadata" );

		ExportXmlElement( m_pMetadata, *pNode->GetDocument(), pMetadata );

	}

	(pNode)->SetAttribute( "rating", m_nRating );

	{ std::string strVal = Conv::Utf8( m_sComments ); if ( !strVal.empty() ) (pNode)->SetAttribute( "comments", strVal.c_str() ); };

	{ std::string strVal = Conv::Utf8( m_sShareTags ); if ( !strVal.empty() ) (pNode)->SetAttribute( "shareTags", strVal.c_str() ); };

	(pNode)->SetAttribute( "metadataAuto", m_bMetadataAuto != false );

	{ std::string strTime = Conv::FileTimeToIso( m_pMetadataTime ); if ( !strTime.empty() ) (pNode)->SetAttribute( "metadataTime", strTime.c_str() ); };

	m_bMetadataModified = false;

	(pNode)->SetAttribute( "hitsTotal", (uint32_t)m_nHitsTotal );

	(pNode)->SetAttribute( "uploadsTotal", (uint32_t)m_nUploadsTotal );

	(pNode)->SetAttribute( "bogus", m_bBogus != false );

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

	if ( pNode == nullptr )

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

	if ( ! strURI.empty() && pMetadata != nullptr )

	{

		const tinyxml2::XMLElement* pMetaRoot = pMetadata->FirstChildElement();

		if ( pMetaRoot != nullptr )

		{

			m_pMetadata = ImportXmlElement( pMetaRoot );

			if ( m_pMetadata == nullptr )

				RazaThrowMemoryException();

			m_pSchema = SchemaCache.Get( strURI.c_str() );

			if ( m_pSchema == nullptr )

			{

				delete m_pMetadata;

				m_pMetadata = nullptr;

			}

			else if ( m_nBitrate == 0 )

			{

				uint64_t nLength = 0;

				std::wstring sMinutes = m_pMetadata->GetAttributeValue( L"minutes" );

				std::wstring sSeconds = m_pMetadata->GetAttributeValue( L"seconds" );

				if ( ! sMinutes.empty() )

				{

					double nMins = 0.0;

					std::swscanf( sMinutes.c_str(), L"%lf", &nMins );

					nLength = (uint64_t)( nMins * (double)60 );	// Convert to seconds

				}

				if ( ! sSeconds.empty() )
				{
					int64_t nParsed = 0;
					if ( RazaParseI64( sSeconds.c_str(), &nParsed ) ) nLength = (uint64_t)nParsed;
				}

				if ( m_nSize > 0 && nLength > 0 )

					m_nBitrate = ( m_nSize / nLength ) * 8;

			}

		}

	}

	if ( m_pSchema == nullptr )

	{

		m_pSchema = SchemaCache.GuessByFilename( m_sName.c_str() );

	}

	m_nRating = (int32_t)(pNode)->IntAttribute( "rating" );

	m_sComments = Conv::Wide( (pNode)->Attribute( "comments" ) );

	m_sShareTags = Conv::Wide( (pNode)->Attribute( "shareTags" ) );

	m_bMetadataAuto = (pNode)->BoolAttribute( "metadataAuto", false ) ? true : false;

	Conv::IsoToFileTime( (pNode)->Attribute( "metadataTime" ), m_pMetadataTime );

	m_bMetadataModified = false;

	m_nHitsTotal = (uint32_t)(pNode)->UnsignedAttribute( "hitsTotal" );

	m_nUploadsTotal = (uint32_t)(pNode)->UnsignedAttribute( "uploadsTotal" );

	m_bBogus = (pNode)->BoolAttribute( "bogus", false ) ? true : false;

	const auto ftNow = std::chrono::system_clock::now();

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

bool CLibraryFile::ThreadScan(uint32_t nScanCookie, uint64_t nSize, const std::chrono::system_clock::time_point* pTime/*, const wchar_t* pszMetaData*/)

{
	assert( m_pFolder );

	m_nScanCookie = nScanCookie;

	if ( m_nSize != nSize || m_pTime != *pTime )

	{

		Library.RemoveFile( this );

		m_pTime = *pTime;

		m_nSize = nSize;

		m_oSHA1.clear();

		m_oTiger.clear();

		m_oMD5.clear();

		m_oED2K.clear();

		Library.AddFile( this );

		m_nUpdateCookie++;

		return true;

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

bool CLibraryFile::IsReadable() const

{

	if ( ! m_pFolder )

		return false;

	uv_file hFile;
	{ uv_fs_t oFs102 = {}; hFile = uv_fs_open( nullptr, &oFs102, RazaUtf16ToUtf8( ( GetPath() ).c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs102 ); }

	if ( hFile != -1 )

	{

		{ uv_fs_t oFs103 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs103, hFile, nullptr ); uv_fs_req_cleanup( &oFs103 ); } }

		return true;

	}

	return false;

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile delete handler

// bDeleteGhost is used only when deleting ghost files

void CLibraryFile::OnDelete(bool bDeleteGhost, TRISTATE bCreateGhost)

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
	m_pTime = std::chrono::system_clock::now();

	// Remove file from library maps, builder and dictionaries

	Library.RemoveFile( this );

	// Remove file from all albums and folders (skipping ghost files)

	LibraryFolders.OnFileDelete( this, false );

	// Remove file from library history

	LibraryHistory.OnFileDelete( this );

	// Remove tiger/ed2k hash trees

	LibraryHashDB.DeleteAll( m_nIndex );

	m_pFolder = nullptr;

	m_sPath.clear();

	Library.AddFile( this );

}

//////////////////////////////////////////////////////////////////////

// CLibraryFile download verification

bool CLibraryFile::OnVerifyDownload(const CLibraryRecent* pRecent)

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

		}

		else if ( m_bVerify == TRI_FALSE )

		{

			m_bShared = TRI_FALSE;

			return false;

		}

	}

	AddAlternateSources( pRecent->m_sSources.c_str() );

	return true;

}

//////////////////////////////////////////////////////////////////////

// CSharedSource construction

CSharedSource::CSharedSource(const wchar_t* pszURL, const std::chrono::system_clock::time_point* pTime)

{

	std::memset( &m_pTime, 0,  sizeof( m_pTime ) );

	if ( pszURL != nullptr )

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

	if ( pNode == nullptr )

		return false;

	m_sURL = Conv::Wide( (pNode)->Attribute( "url" ) );

	if ( m_sURL.empty() )

		return false;

	if ( ! Conv::IsoToFileTime( (pNode)->Attribute( "seen" ), m_pTime ) )

		Freshen();

	return true;

}

void CSharedSource::Freshen(const std::chrono::system_clock::time_point* pTime)
{
	const auto tNow = std::chrono::system_clock::now();
	if ( pTime != nullptr )
	{
		if ( *pTime <= tNow + std::chrono::seconds( 1 ) )
			m_pTime = *pTime;
		else
			m_pTime = tNow;
	}
	else
	{
		m_pTime = tNow;
	}
}

bool CSharedSource::IsExpired(const std::chrono::system_clock::time_point& tNow) const
{
	const auto nElapse = std::chrono::duration_cast< std::chrono::seconds >( tNow - m_pTime ).count();
	return nElapse > static_cast< int64_t >( Settings.Library.SourceExpire );
}

