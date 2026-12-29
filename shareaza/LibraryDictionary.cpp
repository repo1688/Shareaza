#include "StdAfx.h"
#include "Shareaza.h"

#include "LibraryDictionary.h"
#include "SharedFile.h"
#include "QueryHashMaster.h"
#include "QueryHashTable.h"
#include "QuerySearch.h"

#include "Library.h"
#include "LibraryMaps.h"
#include "Schema.h"
#include "Settings.h"
#include "UploadQueues.h"


CLibraryDictionary LibraryDictionary;


//////////////////////////////////////////////////////////////////////
// CLibraryDictionary construction

CLibraryDictionary::CLibraryDictionary() :
	m_pTable		( NULL )
,	m_bValid		( false )
,	m_nSearchCookie	( 1ul )
{
}

CLibraryDictionary::~CLibraryDictionary()
{
	assert( m_oWordMap.empty() );
	delete m_pTable;
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary add and remove

void CLibraryDictionary::AddFile(const CLibraryFile* pFile)
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	const bool bCanUpload = pFile->IsShared();

	ProcessFile( pFile, true, bCanUpload );

	if ( bCanUpload && m_bValid )
		m_pTable->AddHashes( *pFile );
}

void CLibraryDictionary::RemoveFile(const CLibraryFile* pFile)
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	ProcessFile( pFile, false, pFile->IsShared() );

	// Always invalidate the table when removing a hashed file
	if ( pFile->HasHash() )
		Invalidate();
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary process file

void CLibraryDictionary::ProcessFile(const CLibraryFile* pFile, bool bAdd, bool bCanUpload)
{
	ProcessPhrase( pFile, pFile->GetSearchName(), bAdd, bCanUpload );
	ProcessPhrase( pFile, pFile->GetMetadataWords(), bAdd, bCanUpload );
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary phrase parser

void CLibraryDictionary::ProcessPhrase(const CLibraryFile* pFile, const std::wstring& strPhrase, bool bAdd, bool bCanUpload)
{
	if ( strPhrase.empty() )
		return;

	StringList oKeywords;
	CQueryHashTable::MakeKeywords( strPhrase, oKeywords );
	for ( const std::wstring& sWord : oKeywords )
	{
		ProcessWord( pFile, sWord, bAdd, bCanUpload );
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary word add and remove

void CLibraryDictionary::ProcessWord(const CLibraryFile* pFile, const std::wstring& strWord, bool bAdd, bool bCanUpload)
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	CFileList* pList = NULL;
	auto itW = m_oWordMap.find( strWord );
	if ( itW != m_oWordMap.end() )
		pList = itW->second;

	if ( pList )
	{
		auto itF = std::find( pList->begin(), pList->end(), const_cast< CLibraryFile* >( pFile ) );
		if ( itF != pList->end() )
		{
			if ( ! bAdd )
			{
				pList->erase( itF );
				if ( pList->empty() )
				{
					delete pList;

					Verify( m_oWordMap.erase( strWord ) == 1 );

					if ( bCanUpload && m_bValid )
						Invalidate();
				}
			}
		}
		else
		{
			if ( bAdd )
			{
				pList->push_back( const_cast< CLibraryFile* >( pFile ) );

				if ( bCanUpload && m_bValid )
					m_pTable->AddExactString( strWord );
			}
		}
	}
	else if ( bAdd )
	{
		pList = new CFileList;
		if ( pList )
		{
			pList->push_back( const_cast< CLibraryFile* >( pFile ) );
			m_oWordMap[ strWord ] = pList;

			if ( bCanUpload && m_bValid )
				m_pTable->AddExactString( strWord );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary build hash table

void CLibraryDictionary::BuildHashTable()
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	if ( m_bValid )
		return;

	if ( !m_pTable )
	{
		m_pTable = new CQueryHashTable();
		if ( m_pTable )
			m_pTable->Create();
		else
			return;
	}

	m_pTable->Clear();

	// Add words to hash table
	for ( auto& [strWord, pList] : m_oWordMap )
	{
		for ( const CLibraryFile* pFile : *pList )
		{
			// Check if the file can be uploaded
			if ( pFile->IsShared() )
			{
				// Add the keyword to the table
				m_pTable->AddExactString( strWord );
				break;
			}
		}
	}

	// Add sha1/ed2k hashes to hash table
	for ( const auto& entry : LibraryMaps.GetFiles() )
	{
		const CLibraryFile* pFile = entry.second;

		// Check if the file can be uploaded
		if ( pFile->IsShared() )
			m_pTable->AddHashes( *pFile );
	}

	m_bValid = true;
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary rebuild hash table
//
// Force hash table to re-build.

void CLibraryDictionary::Invalidate()
{
	m_bValid = false;

	QueryHashMaster.Invalidate();
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary retrieve hash table

const CQueryHashTable* CLibraryDictionary::GetHashTable()
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	BuildHashTable();

	return m_pTable;
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary clear

void CLibraryDictionary::Clear()
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	for ( auto& [strWord, pList] : m_oWordMap )
	{
		delete pList;
	}
	m_oWordMap.clear();

	if ( m_pTable )
	{
		m_pTable->Clear();
		m_bValid = true;
	}
}

//////////////////////////////////////////////////////////////////////
// CLibraryDictionary search

CFileList* CLibraryDictionary::Search(
	const CQuerySearch* pSearch, const int32_t nMaximum, const bool bLocal,
	const bool bAvailableOnly)
{
	AssumeLock( Library.m_pSection, "Library.m_pSection" );

	if ( !m_bValid )
	{
		BuildHashTable();
		if ( !m_bValid )
			return NULL;
	}

	// Only check the hash when a search comes from other client.
	if ( !bLocal && !m_pTable->Check( pSearch ) )
		return NULL;

	++m_nSearchCookie;
	CLibraryFile* pHit = NULL;

	CQuerySearch::const_iterator pWordEntry = pSearch->begin();
	const CQuerySearch::const_iterator pLastWordEntry = pSearch->end();
	for ( ; pWordEntry != pLastWordEntry ; ++pWordEntry )
	{
		if ( pWordEntry->first[ 0 ] == L'-' )
			continue;

		std::wstring strWord( pWordEntry->first, static_cast< int32_t >( pWordEntry->second ) );
		auto itW = m_oWordMap.find( strWord );
		CFileList* pList = ( itW != m_oWordMap.end() ) ? itW->second : NULL;
		if ( pList )
		{
			for ( CLibraryFile* pFile : *pList )
			{
				if ( bAvailableOnly && ! pFile->IsAvailable() )
					continue;

				if ( ! bLocal && ! pFile->IsShared() )
					continue;

				if ( pFile->m_nSearchCookie == m_nSearchCookie )
				{
					++pFile->m_nSearchWords;
				}
				else
				{
					pFile->m_nSearchCookie	= m_nSearchCookie;
					pFile->m_nSearchWords	= 1;
					pFile->m_pNextHit		= pHit;
					pHit = pFile;
				}
			}
		}
	}

	size_t nLowerBound = ( pSearch->tableSize() >= 3 )
		? ( pSearch->tableSize() * 2 / 3 ) : pSearch->tableSize();

	CFileList* pHits = NULL;
	for ( ; pHit ; pHit = pHit->m_pNextHit )
	{
		assert( pHit->m_nSearchCookie == m_nSearchCookie );

		if ( pHit->m_nSearchWords < nLowerBound )
			continue;

		if ( pSearch->Match( pHit->GetSearchName().c_str(),
			pHit->m_pSchema ? pHit->m_pSchema->GetURI().c_str() : NULL,
			pHit->m_pMetadata, pHit ) )
		{
			if ( ! pHits )
				pHits = new CFileList;

			pHits->push_back( pHit );

			if ( ! bLocal )
			{
				pHit->m_nHitsToday ++;
				pHit->m_nHitsTotal ++;
			}

			if ( nMaximum > 0 && pHits->size() >= (size_t)nMaximum )
				break;
		}
	}

	return pHits;
}

