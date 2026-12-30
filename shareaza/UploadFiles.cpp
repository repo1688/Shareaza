#include "StdAfx.h"
#include "Shareaza.h"
#include "UploadFiles.h"
#include "UploadFile.h"
#include "UploadTransfer.h"

CUploadFiles UploadFiles;

//////////////////////////////////////////////////////////////////////
// CUploadFiles construction

CUploadFiles::CUploadFiles()
{
}

CUploadFiles::~CUploadFiles()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////
// CUploadFiles clear

void CUploadFiles::Clear()
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
		(*it++)->Remove();
	
	assert( GetCount() == 0 );
}

//////////////////////////////////////////////////////////////////////
// CUploadFiles file allocation

CUploadFile* CUploadFiles::GetFile(CUploadTransfer* pUpload)
{
	for ( CUploadFile* pFile : m_pList )
	{

		if ( pFile->m_pAddress.S_un.S_addr == pUpload->m_pHost.sin_addr.S_un.S_addr )
		{
			if ( RazaStrICmp( pFile->m_sPath.c_str(), pUpload->m_oFile.m_sPath.c_str() ) == 0 )
			{
				pFile->Add( pUpload );
				return pFile;
			}
		}
	}
	
	CUploadFile* pFile = new CUploadFile( pUpload );
	m_pList.push_back( pFile );
	
	return pFile;
}

//////////////////////////////////////////////////////////////////////
// CUploadFiles remove an upload trasnfer

void CUploadFiles::Remove(CUploadTransfer* pTransfer)
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		auto itThis = it++;
		CUploadFile* pFile = *itThis;

		if ( pFile->Remove( pTransfer ) )
		{
			delete pFile;
			m_pList.erase( itThis );
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadFiles move a file with this transfer to the head/tail. (Cheap BT sorting)

void CUploadFiles::MoveToHead(CUploadTransfer* pTransfer)
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		auto itThis = it++;
		CUploadFile* pFile = *itThis;

		if ( pFile->GetActive() == pTransfer )
		{
			m_pList.erase( itThis );
			m_pList.push_front( pFile );
			return;
		}
	}
}

void CUploadFiles::MoveToTail(CUploadTransfer* pTransfer)
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		auto itThis = it++;
		CUploadFile* pFile = *itThis;

		if ( pFile->GetActive() == pTransfer )
		{
			m_pList.erase( itThis );
			m_pList.push_back( pFile );
			return;
		}
	}
}

