#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTInfo.h"
#include "Download.h"
#include "DownloadGroups.h"
#include "DownloadTask.h"
#include "Downloads.h"
#include "FragmentedFile.h"
#include "Library.h"
#include "LibraryFolders.h"
#include "LibraryMaps.h"
#include "SharedFile.h"
#include "Transfers.h"
#include "Uploads.h"

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask construction

CDownloadTask::CDownloadTask(CDownload* pDownload)
	: m_pDownload		( pDownload )
	, m_nTask			( dtaskNone )
	, m_bSuccess		( false )
	, m_nFileError		( 0 )
	, m_bMergeValidation( FALSE )
	, m_fProgress		( 0 )
	, m_oMergeGaps		( 0 )
{
}

CDownloadTask::~CDownloadTask()
{
	Abort();
}

void CDownloadTask::Construct(dtask nTask)
{
	assert( (m_pDownload) != NULL );
	assert( m_nTask == dtaskNone );
	assert( ! IsThreadAlive() );

	m_nTask = nTask;
	m_bSuccess = false;
	m_sDestination.clear();
	m_nFileError = 0;
	m_oMergeFiles.clear();
	m_bMergeValidation = FALSE;
	m_fProgress = 0;
}

void CDownloadTask::Allocate()
{
	Construct( dtaskAllocate );

	Verify( BeginThread( "Download Task : Allocate" ) );
}

void CDownloadTask::Copy()
{
	Construct( dtaskCopy );

	m_sDestination = DownloadGroups.GetCompletedPath( m_pDownload );
	while ( ! m_sDestination.empty() && RazaIsPathSep( m_sDestination.back() ) )
		m_sDestination.pop_back();

	Verify( BeginThread( "Download Task : Copy" ) );
}

void CDownloadTask::MergeFile(std::list< std::wstring >* pFiles, BOOL bValidation, const Fragments::List* pGaps)
{
	Construct( dtaskMergeFile );

	m_oMergeFiles = *pFiles;
	if ( pGaps )
		m_oMergeGaps = *pGaps;
	else
		m_oMergeGaps = Fragments::List( m_pDownload->m_nSize );
	m_bMergeValidation = bValidation;

	Verify( BeginThread( "Download Task : Merge" ) );
}

uint32_t CDownloadTask::GetFileError() const
{
	return m_nFileError;
}

dtask CDownloadTask::GetTaskType() const
{
	return m_nTask;
}

float CDownloadTask::GetProgress() const
{
	return m_fProgress;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask aborting

void CDownloadTask::Abort()
{
	if ( m_nTask == dtaskNone )
		return;

	Exit();

	CloseThread();

	m_nTask = dtaskNone;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask run

void CDownloadTask::OnRun()
{
	switch ( m_nTask )
	{
	case dtaskAllocate:
		RunAllocate();
		break;

	case dtaskCopy:
		RunCopy();
		break;

	case dtaskMergeFile:
		RunMerge();
		break;

	default:
		;
	}

	m_nTask = dtaskNone;
	m_fProgress = 0;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask allocate

void CDownloadTask::RunAllocate()
{
	uv_file hFile;
	{ uv_fs_t oFsM2 = {}; hFile = uv_fs_open( nullptr, &oFsM2, RazaUtf16ToUtf8( m_pDownload->m_sPath.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT, 0644, nullptr ); uv_fs_req_cleanup( &oFsM2 ); }
	VerifyFileAccess( hFile, m_pDownload->m_sPath.c_str() );
	if ( hFile == -1 ) return;

	int64_t nAllocSize = 0;
	{ uv_fs_t oFsM3 = {}; const int nResM3 = uv_fs_fstat( nullptr, &oFsM3, hFile, nullptr ); nAllocSize = nResM3 < 0 ? -1 : static_cast< int64_t >( oFsM3.statbuf.st_size ); uv_fs_req_cleanup( &oFsM3 ); }
	if ( nAllocSize != 0 )
	{
		{ uv_fs_t oFs24 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs24, hFile, nullptr ); uv_fs_req_cleanup( &oFs24 ); } }
		return;
	}

	if ( m_pDownload->m_nSize > 0 && m_pDownload->m_nSize != SIZE_UNKNOWN )
		{ uv_fs_t oFs25 = {}; if ( (hFile) >= 0 ) { uv_fs_ftruncate( nullptr, &oFs25, hFile, static_cast< int64_t >( m_pDownload->m_nSize ), nullptr ); uv_fs_req_cleanup( &oFs25 ); } }

	{ uv_fs_t oFs26 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs26, hFile, nullptr ); uv_fs_req_cleanup( &oFs26 ); } }
	m_bSuccess = true;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask simple copy

void CDownloadTask::RunCopy()
{
	m_nFileError = m_pDownload->MoveFile( m_sDestination.c_str(), CopyProgressRoutine, this );

	m_bSuccess = ( m_nFileError == RazaErrorSuccess );

	// Check if task was aborted
	if ( IsThreadEnabled() )
	{
		if ( m_bSuccess )
			m_pDownload->OnMoved();
		else
			m_pDownload->SetFileError( GetFileError(), L"" );
	}
}

bool CDownloadTask::CopyProgressRoutine(uint64_t nTotal, uint64_t nTransferred, void* pData)
{
	CDownloadTask* pThis = static_cast< CDownloadTask* >( pData );
	if ( nTotal )
		pThis->m_fProgress = static_cast< float >( nTransferred * 100 ) / static_cast< float >( nTotal );
	else
		pThis->m_fProgress = 100.0f;
	return pThis->IsThreadEnabled();
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask merge

void CDownloadTask::RunMerge()
{
	bool bSuccess = true;
	for ( const std::wstring& sFile : m_oMergeFiles )
	{
		if ( ! IsThreadEnabled() ) break;
		bSuccess = m_pDownload->RunMergeFile( sFile.c_str(), m_bMergeValidation, m_oMergeGaps, this ) && bSuccess;
	}

	m_bSuccess = bSuccess;
}
