#include "StdAfx.h"
#include "Shareaza.h"
#include "QueryHashMaster.h"
#include "QueryHashGroup.h"
#include "Neighbour.h"
#include "Library.h"
#include "LibraryDictionary.h"
#include "Transfers.h"
#include "Downloads.h"
#include "Download.h"

CQueryHashMaster QueryHashMaster;


//////////////////////////////////////////////////////////////////////
// CQueryHashMaster construction

CQueryHashMaster::CQueryHashMaster()
	: m_nPerGroup	( 0 )
	, m_bValid		( FALSE )
{
}

CQueryHashMaster::~CQueryHashMaster()
{
	assert( GetCount() == 0 );
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster create

void CQueryHashMaster::Create()
{
	CQueryHashTable::Create();

	m_nPerGroup			= 250;
	m_bValid			= FALSE;
	m_bLive				= false;
	m_nCookie			= 0;
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster add neighbour

void CQueryHashMaster::Add(CQueryHashTable* pTable)
{
	assert( m_nPerGroup > 0 );
	assert( pTable->m_nHash > 0 );
	assert( pTable->m_pGroup == NULL );

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CQueryHashGroup* pGroup = GetNext( pos );

		if ( pGroup->m_nHash == pTable->m_nHash &&
			 pGroup->GetCount() < m_nPerGroup )
		{
			pGroup->Add( pTable );
			m_bValid = FALSE;
			return;
		}
	}

	CQueryHashGroup* pGroup = new CQueryHashGroup( pTable->m_nHash );
	m_pGroups.push_back( pGroup );
	pGroup->Add( pTable );
	m_bValid = FALSE;
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster remove neighbour

void CQueryHashMaster::Remove(CQueryHashTable* pTable)
{
	if ( pTable->m_pGroup == NULL ) return;

	CQueryHashGroup* pGroup = pTable->m_pGroup;
	pGroup->Remove( pTable );

	if ( pGroup->GetCount() == 0 )
	{
		auto it = std::find( m_pGroups.begin(), m_pGroups.end(), pGroup );
		assert( it != m_pGroups.end() );
		m_pGroups.erase( it );
		delete pGroup;
	}

	m_bValid = FALSE;
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster build

void CQueryHashMaster::Build()
{
	uint64_t tNow = uv_hrtime();

	if ( m_bValid )
	{
		if ( tNow - m_nCookie < 600000ull * 1000000ull ) return;
	}
	else
	{
		if ( tNow - m_nCookie < 20000ull * 1000000ull ) return;
	}

	CRazaSingleLock oLibraryLock( &Library.m_pSection );
	if ( !oLibraryLock.Lock( 500 ) )
		return;

	const CQueryHashTable* pLocalTable = LibraryDictionary.GetHashTable();
	if ( ! pLocalTable )
		return;

	Clear();
	Merge( pLocalTable );

	oLibraryLock.Unlock();

	for ( POSITION pos = GetIterator() ; pos ; )
	{
		CQueryHashGroup* pGroup = GetNext( pos );
		Merge( pGroup );
	}

	CRazaSingleLock oTransfersLock( &Transfers.m_pSection );
	if ( oTransfersLock.Lock( 100 ) )
	{
		for ( POSITION pos = Downloads.GetIterator() ; pos ; )
		{
			const CDownload& oDownload = *Downloads.GetNext( pos );
			if ( oDownload.IsShared() )
			{
				AddFile( oDownload );
			}
 		}
	}

	m_bValid	= TRUE;
	m_bLive		= true;
	m_nCookie	= tNow;
}
