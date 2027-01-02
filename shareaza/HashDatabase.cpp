#include "StdAfx.h"
#include "XML.h"
#include "Shareaza.h"
#include "Settings.h"
#include "HashDatabase.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CHashDatabase LibraryHashDB;

//////////////////////////////////////////////////////////////////////
// CHashDatabase construction

CHashDatabase::CHashDatabase()
	: m_bOpen	( false )
	, m_nOffset	( 0 )
	, m_pIndex	( nullptr )
	, m_nIndex	( 0 )
	, m_nBuffer	( 0 )
	, m_tLastCommit	( 0 )
	, m_bDirty	( false )
{
}

CHashDatabase::~CHashDatabase()
{
	Close();
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase create

bool CHashDatabase::Create()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	Close();

	m_sPath = Settings.General.UserPath + L"\\Data\\TigerTree.dat";

	// XML format
	if ( RazaPathFileExists( m_sPath.c_str() ) && LoadXML() )
		return true;

	Close();

	// Create an empty XML database
	m_bOpen = true;
	m_bDirty = true;

	if ( SaveXML() )
		return true;

	m_bOpen = false;
	m_bDirty = false;
	return false;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase close

void CHashDatabase::Close()
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );

	if ( m_bOpen && m_bDirty )
		SaveXML();

	delete [] m_pIndex;
	m_pIndex = nullptr;
	m_oData.clear();

	m_bOpen		= false;
	m_nOffset	= 0;
	m_nIndex	= 0;
	m_nBuffer	= 0;
	m_bDirty	= false;
	m_tLastCommit = 0;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase XML storage

bool CHashDatabase::LoadXML()
{
	tinyxml2::XMLDocument* pDoc = LoadXMLDocument( m_sPath );
	if ( pDoc == nullptr )
		return false;

	bool bOk = false;

	try
	{
		const tinyxml2::XMLElement* pRoot = pDoc->RootElement();
		if ( pRoot != nullptr && RazaStrICmp( pRoot->Name(), "hashDatabase" ) == 0 )
		{
			delete [] m_pIndex;
			m_pIndex = nullptr;
			m_nIndex = 0;
			m_nBuffer = 0;
			m_nOffset = 0;
			m_oData.clear();

			uint32_t nRecords = 0;
			for ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement() ; pElem ; pElem = pElem->NextSiblingElement() )
			{
				if ( RazaStrICmp( pElem->Name(), "tigerTree" ) == 0 || RazaStrICmp( pElem->Name(), "ed2k" ) == 0 )
					nRecords++;
			}

			if ( nRecords != 0 )
			{
				m_pIndex = new HASHDB_INDEX[ nRecords ];
				std::memset( m_pIndex, 0,  sizeof(HASHDB_INDEX) * nRecords );
				m_nBuffer = nRecords;
			}

			for ( const tinyxml2::XMLElement* pElem = pRoot->FirstChildElement() ; pElem ; pElem = pElem->NextSiblingElement() )
			{
				const uint32_t nIndex = (uint32_t)(pElem)->UnsignedAttribute( "index" );
				if ( nIndex == 0 || m_nIndex >= m_nBuffer )
					continue;

				uint32_t nType = 0;
				uint32_t nHeader = 0;
				uint32_t nSerialSize = 0;

				if ( RazaStrICmp( pElem->Name(), "tigerTree" ) == 0 )
				{
					nType = HASH_TIGERTREE;
					nHeader = (uint32_t)(pElem)->UnsignedAttribute( "height" );
					CTigerTree oTree;
					oTree.SetHeight( nHeader );
					nSerialSize = oTree.GetSerialSize();
				}
				else if ( RazaStrICmp( pElem->Name(), "ed2k" ) == 0 )
				{
					nType = HASH_ED2K;
					nHeader = (uint32_t)(pElem)->UnsignedAttribute( "size" );
					CED2K oSet;
					oSet.SetSize( nHeader );
					nSerialSize = oSet.GetSerialSize();
				}
				else
				{
					continue;
				}

				std::vector<uint8_t> oRecord;
				if ( nSerialSize != 0 )
				{
					if ( ! Conv::Base64Decode( (pElem)->Attribute( "data" ), oRecord ) ||
						(uint32_t)oRecord.size() != nSerialSize )
						continue;
				}

				const uint32_t nLength = sizeof(uint32_t) + nSerialSize;
				const uint32_t nOffset = (uint32_t)m_oData.size();
				m_oData.resize( nOffset + nLength );

				uint8_t* pDst = &m_oData[ nOffset ];
				memcpy( pDst, &nHeader, sizeof(uint32_t) );
				if ( nSerialSize != 0 )
					memcpy( pDst + sizeof(uint32_t), &oRecord[0], nSerialSize );

				HASHDB_INDEX* pIndex = &m_pIndex[ m_nIndex ];
				pIndex->nIndex = nIndex;
				pIndex->nType = nType;
				pIndex->nOffset = nOffset;
				pIndex->nLength = nLength;
				m_nIndex++;
			}

			m_nOffset = (uint32_t)m_oData.size();
			m_bOpen = true;
			m_bDirty = false;
			m_tLastCommit = uv_hrtime();
			bOk = true;
		}
	}
	catch ( const CRazaException& )
	{
		bOk = false;
	}

	delete pDoc;
		pDoc = nullptr;

	if ( ! bOk )
	{
		delete [] m_pIndex;
		m_pIndex = nullptr;
		m_oData.clear();
		m_nIndex = 0;
		m_nBuffer = 0;
		m_nOffset = 0;
	}

	return bOk;
}

bool CHashDatabase::SaveXML()
{
	try
	{
		tinyxml2::XMLDocument oDoc;
		oDoc.Clear();
		oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
		tinyxml2::XMLElement* pRoot = oDoc.NewElement( "hashDatabase" );
		oDoc.InsertEndChild( pRoot );
		{ std::string strVal = Conv::Utf8( L"shareaza-hash-database" ); if ( !strVal.empty() ) (pRoot)->SetAttribute( "format", strVal.c_str() ); };

		for ( uint32_t nItem = 0 ; nItem < m_nIndex ; nItem++ )
		{
			const HASHDB_INDEX* pIndex = &m_pIndex[ nItem ];
			if ( pIndex->nIndex == 0 || pIndex->nLength < sizeof(uint32_t) )
				continue;
			if ( pIndex->nOffset > m_oData.size() ||
				pIndex->nLength > m_oData.size() - pIndex->nOffset )
				continue;

			const uint8_t* pData = &m_oData[ pIndex->nOffset ];
			uint32_t nHeader = 0;
			memcpy( &nHeader, pData, sizeof(uint32_t) );

			if ( pIndex->nType == HASH_TIGERTREE )
			{
				tinyxml2::XMLElement* pElem = (pRoot)->InsertNewChildElement( "tigerTree" );
				(pElem)->SetAttribute( "index", (uint32_t)pIndex->nIndex );
				(pElem)->SetAttribute( "height", (uint32_t)nHeader );
				if ( pIndex->nLength > sizeof(uint32_t) )
					(pElem)->SetAttribute( "data", Conv::Base64Encode( pData + sizeof(uint32_t), pIndex->nLength - sizeof(uint32_t) ).c_str() );
			}
			else if ( pIndex->nType == HASH_ED2K )
			{
				tinyxml2::XMLElement* pElem = (pRoot)->InsertNewChildElement( "ed2k" );
				(pElem)->SetAttribute( "index", (uint32_t)pIndex->nIndex );
				(pElem)->SetAttribute( "size", (uint32_t)nHeader );
				if ( pIndex->nLength > sizeof(uint32_t) )
					(pElem)->SetAttribute( "data", Conv::Base64Encode( pData + sizeof(uint32_t), pIndex->nLength - sizeof(uint32_t) ).c_str() );
			}
		}

		std::wstring strTemp = m_sPath + L".tmp";

		if ( ! SaveXMLDocument( oDoc, strTemp ) )
		{
			{ uv_fs_t oFs44 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs44, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs44 ); } }
			return false;
		}

		uv_fs_t oFsM17 = {}; const int nResM17 = uv_fs_rename( nullptr, &oFsM17, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( m_sPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM17 ); if ( nResM17 != 0 )
		{
			{ uv_fs_t oFs45 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs45, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs45 ); } }
			return false;
		}
	}
	catch ( const CRazaException& )
	{
		return false;
	}

	m_tLastCommit = uv_hrtime();
	m_bDirty = false;
	return true;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase lookup

HASHDB_INDEX* CHashDatabase::Lookup(uint32_t nIndex, uint32_t nType) const
{
	assert( m_bOpen );
	HASHDB_INDEX* pIndex = m_pIndex;

	for ( uint32_t nCount = m_nIndex ; nCount ; nCount--, pIndex++ )
	{
		if ( pIndex->nIndex == nIndex && pIndex->nType == nType ) return pIndex;
	}

	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase prepare to store

HASHDB_INDEX* CHashDatabase::PrepareToStore(uint32_t nIndex, uint32_t nType, uint32_t nLength)
{
	assert( m_bOpen );
	HASHDB_INDEX* pIndex = Lookup( nIndex, nType );

	if ( pIndex != nullptr && pIndex->nLength != nLength )
	{
		pIndex->nIndex = 0;
		pIndex = nullptr;
	}

	if ( pIndex != nullptr ) return pIndex;

	HASHDB_INDEX* pBestIndex	= nullptr;
	uint32_t nBestOverhead			= 0xFFFFFFFF;
	uint32_t nCount;

	for ( pIndex = m_pIndex, nCount = m_nIndex ; nCount ; nCount--, pIndex++ )
	{
		if ( pIndex->nIndex == 0 && pIndex->nLength >= nLength )
		{
			uint32_t nOverhead = pIndex->nLength - nLength;

			if ( nOverhead < nBestOverhead )
			{
				pBestIndex = pIndex;
				nBestOverhead = nOverhead;
				if ( nOverhead == 0 ) break;
			}
		}
	}

	if ( pBestIndex != nullptr )
	{
		pIndex = pBestIndex;
	}
	else
	{
		if ( m_nIndex >= m_nBuffer )
		{
			m_nBuffer += 64;
			HASHDB_INDEX* pNew = new HASHDB_INDEX[ m_nBuffer ];
			if ( m_pIndex )
			{
				if ( m_nIndex ) std::memcpy( pNew, m_pIndex, sizeof(HASHDB_INDEX) * m_nIndex );
				delete [] m_pIndex;
			}
			m_pIndex = pNew;
		}

		pIndex = m_pIndex + m_nIndex++;
		pIndex->nOffset = m_nOffset;
		pIndex->nLength = nLength;

		m_nOffset += nLength;
	}

	pIndex->nIndex	= nIndex;
	pIndex->nType	= nType;

	return pIndex;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase erase

bool CHashDatabase::Erase(uint32_t nIndex, uint32_t nType)
{
	assert( m_bOpen );

	HASHDB_INDEX* pIndex = Lookup( nIndex, nType );
	if ( pIndex == nullptr ) return false;
	pIndex->nIndex = 0;
	m_bDirty = true;
	SaveXML();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase commit the changes and flush

bool CHashDatabase::Commit()
{
	assert( m_bOpen );

	m_bDirty = true;

	// Rewriting the whole XML store is much more expensive than appending a
	// binary record, so bulk hashing flushes at most once per minute; Close()
	// always flushes the pending changes.
	const uint64_t tNow = uv_hrtime();
	if ( m_tLastCommit != 0 && (uint64_t)( tNow - m_tLastCommit ) < 60000ull * 1000000ull )
		return true;

	return SaveXML() ? true : false;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase delete all (irrespective of type)

bool CHashDatabase::DeleteAll(uint32_t nIndex)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;
	if ( nIndex == 0 ) return false;

	HASHDB_INDEX* pIndex = m_pIndex;
	uint32_t nChanged = 0;

	for ( uint32_t nCount = m_nIndex ; nCount ; nCount--, pIndex++ )
	{
		if ( pIndex->nIndex == nIndex )
		{
			pIndex->nIndex = 0;
			nChanged++;
		}
	}

	if ( nChanged != 0 )
	{
		m_bDirty = true;
		SaveXML();
	}
	return nChanged != 0;
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase tiger-tree access

bool CHashDatabase::GetTiger(uint32_t nIndex, CTigerTree* pTree)
{
	pTree->Clear();

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;

	HASHDB_INDEX* pIndex = Lookup( nIndex, HASH_TIGERTREE );
	if ( pIndex == nullptr ) return false;
	if ( pIndex->nLength < sizeof(uint32_t) || pIndex->nOffset > m_oData.size() ||
		pIndex->nLength > m_oData.size() - pIndex->nOffset )
		return false;

	const uint8_t* pData = &m_oData[ pIndex->nOffset ];
	uint32_t nHeight = 0;
	memcpy( &nHeight, pData, sizeof(uint32_t) );
	pTree->SetHeight( nHeight );

	if ( uint32_t nSize = pTree->GetSerialSize() )
	{
		if ( pIndex->nLength < sizeof(uint32_t) + nSize )
			return false;
		pTree->Load( pData + sizeof(uint32_t) );
	}

	return true;
}

bool CHashDatabase::StoreTiger(uint32_t nIndex, CTigerTree* pTree)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;

	const uint32_t nSize = pTree->GetSerialSize();
	HASHDB_INDEX* pIndex = PrepareToStore( nIndex, HASH_TIGERTREE, nSize + sizeof(uint32_t) );
	if ( pIndex == nullptr ) return false;

	if ( pIndex->nOffset + pIndex->nLength > m_oData.size() )
		m_oData.resize( pIndex->nOffset + pIndex->nLength );

	uint8_t* pData = &m_oData[ pIndex->nOffset ];
	const uint32_t nHeight = pTree->GetHeight();
	memcpy( pData, &nHeight, sizeof(uint32_t) );
	pTree->Save( pData + sizeof(uint32_t) );

	Commit();

	return true;
}

bool CHashDatabase::DeleteTiger(uint32_t nIndex)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;
	return Erase( nIndex, HASH_TIGERTREE );
}

//////////////////////////////////////////////////////////////////////
// CHashDatabase ED2K hashset access

bool CHashDatabase::GetED2K(uint32_t nIndex, CED2K* pSet)
{
	pSet->Clear();

	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;

	HASHDB_INDEX* pIndex = Lookup( nIndex, HASH_ED2K );
	if ( pIndex == nullptr ) return false;
	if ( pIndex->nLength < sizeof(uint32_t) || pIndex->nOffset > m_oData.size() ||
		pIndex->nLength > m_oData.size() - pIndex->nOffset )
		return false;

	const uint8_t* pData = &m_oData[ pIndex->nOffset ];
	uint32_t nListSize = 0;
	memcpy( &nListSize, pData, sizeof(uint32_t) );
	pSet->SetSize( nListSize );

	if ( uint32_t nSize = pSet->GetSerialSize() )
	{
		if ( pIndex->nLength < sizeof(uint32_t) + nSize )
			return false;
		pSet->Load( pData + sizeof(uint32_t) );
	}

	return true;
}

bool CHashDatabase::StoreED2K(uint32_t nIndex, CED2K* pSet)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;

	const uint32_t nSize = pSet->GetSerialSize();
	HASHDB_INDEX* pIndex = PrepareToStore( nIndex, HASH_ED2K, nSize + sizeof(uint32_t) );
	if ( pIndex == nullptr ) return false;

	if ( pIndex->nOffset + pIndex->nLength > m_oData.size() )
		m_oData.resize( pIndex->nOffset + pIndex->nLength );

	uint8_t* pData = &m_oData[ pIndex->nOffset ];
	const uint32_t nListSize = pSet->GetSize();
	memcpy( pData, &nListSize, sizeof(uint32_t) );
	if ( nSize != 0 )
		pSet->Save( pData + sizeof(uint32_t) );

	Commit();

	return true;
}

bool CHashDatabase::DeleteED2K(uint32_t nIndex)
{
	std::unique_lock< decltype(m_pSection) > pLock( m_pSection );
	if ( m_bOpen == false ) return false;
	return Erase( nIndex, HASH_ED2K );
}
