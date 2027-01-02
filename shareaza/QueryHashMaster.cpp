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
	, m_bValid		( false )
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
	m_bValid			= false;
	m_bLive				= false;
	m_nCookie			= 0;
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster add neighbour

void CQueryHashMaster::Add(CQueryHashTable* pTable)
{
	assert( m_nPerGroup > 0 );
	assert( pTable->m_nHash > 0 );
	assert( pTable->m_pGroup == nullptr );

	for ( CQueryHashGroup* pGroup : m_pGroups )
	{

		if ( pGroup->m_nHash == pTable->m_nHash &&
			 pGroup->GetCount() < m_nPerGroup )
		{
			pGroup->Add( pTable );
			m_bValid = false;
			return;
		}
	}

	CQueryHashGroup* pGroup = new CQueryHashGroup( pTable->m_nHash );
	m_pGroups.push_back( pGroup );
	pGroup->Add( pTable );
	m_bValid = false;
}

//////////////////////////////////////////////////////////////////////
// CQueryHashMaster remove neighbour

void CQueryHashMaster::Remove(CQueryHashTable* pTable)
{
	if ( pTable->m_pGroup == nullptr ) return;

	CQueryHashGroup* pGroup = pTable->m_pGroup;
	pGroup->Remove( pTable );

	if ( pGroup->GetCount() == 0 )
	{
		auto it = std::find( m_pGroups.begin(), m_pGroups.end(), pGroup );
		assert( it != m_pGroups.end() );
		m_pGroups.erase( it );
		delete pGroup;
	}

	m_bValid = false;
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

	std::unique_lock< decltype(Library.m_pSection) > oLibraryLock( Library.m_pSection, std::defer_lock );
	if ( !oLibraryLock.try_lock_for( std::chrono::milliseconds(500) ) )
		return;

	const CQueryHashTable* pLocalTable = LibraryDictionary.GetHashTable();
	if ( ! pLocalTable )
		return;

	Clear();
	Merge( pLocalTable );

	oLibraryLock.unlock();

	for ( CQueryHashGroup* pGroup : m_pGroups )
	{
		Merge( pGroup );
	}

	std::unique_lock< decltype(Transfers.m_pSection) > oTransfersLock( Transfers.m_pSection, std::defer_lock );
	if ( oTransfersLock.try_lock_for( std::chrono::milliseconds(100) ) )
	{
		for ( auto pos = Downloads.GetList().begin(); pos != Downloads.GetList().end(); )
		{
			const CDownload& oDownload = **pos++;
			if ( oDownload.IsShared() )
			{
				AddFile( oDownload );
			}
 		}
	}

	m_bValid	= true;
	m_bLive		= true;
	m_nCookie	= tNow;
}
