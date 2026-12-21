#include "StdAfx.h"
#include "Shareaza.h"
#include "UploadFile.h"
#include "UploadTransfer.h"
#include "FragmentedFile.h"
#include "Statistics.h"


//////////////////////////////////////////////////////////////////////
// CUploadFile construction

CUploadFile::CUploadFile(CUploadTransfer* pUpload)
	: CShareazaFile( *pUpload )
	, m_pAddress( pUpload->m_pHost.sin_addr )
	, m_nRequests( 0 )
	, m_oFragments( pUpload->m_nSize )
	, m_bSelected( FALSE )
{
	m_pTransfers.push_back( pUpload );
}

CUploadFile::~CUploadFile()
{
}

//////////////////////////////////////////////////////////////////////
// CUploadFile transfer operations

void CUploadFile::Add(CUploadTransfer* pUpload)
{
	if ( std::find( m_pTransfers.begin(), m_pTransfers.end(), pUpload ) == m_pTransfers.end() ) m_pTransfers.push_back( pUpload );
}

BOOL CUploadFile::Remove(CUploadTransfer* pUpload)
{
	auto it = std::find( m_pTransfers.begin(), m_pTransfers.end(), pUpload );
	if ( it == m_pTransfers.end() ) return FALSE;

	m_pTransfers.erase( it );

	return IsEmpty();
}

CUploadTransfer* CUploadFile::GetActive() const
{
	if ( IsEmpty() ) return NULL;

	for ( POSITION pos = m_pTransfers.GetHeadPosition() ; pos ; )
	{
		CUploadTransfer* pUpload = m_pTransfers.GetNext( pos );
		if ( pUpload->m_nState != upsNull ) return pUpload;
	}

	return m_pTransfers.GetTail();
}

void CUploadFile::Remove()
{
	for ( POSITION pos = m_pTransfers.GetHeadPosition() ; pos ; )
	{
		CUploadTransfer* pUpload = m_pTransfers.GetNext( pos );
		pUpload->Remove();
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadFile fragments

void CUploadFile::AddFragment(QWORD nOffset, QWORD nLength)
{
	if ( m_oFragments.empty() )
	{
		Statistics.Current.Uploads.Files++;
	}
	
	m_oFragments.insert( Fragments::Fragment( nOffset, nOffset + nLength ) );
}

