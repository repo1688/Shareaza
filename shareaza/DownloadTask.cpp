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
	, m_nFileError		( NO_ERROR )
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
	m_nFileError = NO_ERROR;
	m_oMergeFiles.clear();
	m_bMergeValidation = FALSE;
	m_fProgress = 0;
}

void CDownloadTask::Allocate()
{
	Construct( dtaskAllocate );

	VERIFY( BeginThread( "Download Task : Allocate" ) );
}

void CDownloadTask::Copy()
{
	Construct( dtaskCopy );

	m_sDestination = DownloadGroups.GetCompletedPath( m_pDownload );
	while ( ! m_sDestination.empty() && m_sDestination.back() == L'\\' )
		m_sDestination.pop_back();

	VERIFY( BeginThread( "Download Task : Copy" ) );
}

void CDownloadTask::MergeFile(CListCompat< std::wstring >* pFiles, BOOL bValidation, const Fragments::List* pGaps)
{
	Construct( dtaskMergeFile );

	m_oMergeFiles = *pFiles;
	if ( pGaps )
		m_oMergeGaps = *pGaps;
	else
		m_oMergeGaps = Fragments::List( m_pDownload->m_nSize );
	m_bMergeValidation = bValidation;

	VERIFY( BeginThread( "Download Task : Merge" ) );
}

bool CDownloadTask::HasSucceeded() const
{
	return m_bSuccess;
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
	HANDLE hFile = CreateFile( m_pDownload->m_sPath.c_str(), GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
	VERIFY_FILE_ACCESS( hFile, m_pDownload->m_sPath.c_str() )
	if ( hFile == INVALID_HANDLE_VALUE )
		return;

	if ( GetFileSize( hFile, NULL ) != 0 )
	{
		CloseHandle( hFile );
		return;
	}

	if ( Settings.Downloads.SparseThreshold &&
		 m_pDownload->m_nSize != SIZE_UNKNOWN &&
		 m_pDownload->m_nSize >= Settings.Downloads.SparseThreshold * 1024 )
	{
		uint32_t dwOut = 0;
		if ( ! DeviceIoControl( hFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, (LPDWORD)&dwOut, NULL ) )
		{
			uint32_t nError = GetLastError();
			wprintf( L"Unable to set sparse file: \"%s\", Win32 error %x.\n", m_pDownload->m_sPath.c_str(), nError );
		}
	}

	if ( m_pDownload->m_nSize > 0 && m_pDownload->m_nSize != SIZE_UNKNOWN )
	{
		uint32_t nOffsetLow	= (uint32_t)( ( m_pDownload->m_nSize - 1 ) & 0x00000000FFFFFFFF );
		uint32_t nOffsetHigh	= (uint32_t)( ( ( m_pDownload->m_nSize - 1 ) & 0xFFFFFFFF00000000 ) >> 32 );
		SetFilePointer( hFile, nOffsetLow, (PLONG)&nOffsetHigh, FILE_BEGIN );

		uint8_t bZero = 0;
		uint32_t nSize = 0;
		WriteFile( hFile, &bZero, 1, (LPDWORD)&nSize, NULL );
	}

	CloseHandle( hFile );

	m_bSuccess = true;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask simple copy

void CDownloadTask::RunCopy()
{
	m_nFileError = m_pDownload->MoveFile( m_sDestination.c_str(), CopyProgressRoutine, this );

	m_bSuccess = ( m_nFileError == ERROR_SUCCESS );

	// Check if task was aborted
	if ( IsThreadEnabled() )
	{
		if ( m_bSuccess )
			m_pDownload->OnMoved();
		else
			m_pDownload->SetFileError( GetFileError(), L"" );
	}
}

DWORD CALLBACK CDownloadTask::CopyProgressRoutine(LARGE_INTEGER TotalFileSize,
	LARGE_INTEGER TotalBytesTransferred, LARGE_INTEGER /*StreamSize*/,
	LARGE_INTEGER /*StreamBytesTransferred*/, DWORD /*dwStreamNumber*/,
	DWORD /*dwCallbackReason*/, HANDLE /*hSourceFile*/, HANDLE /*hDestinationFile*/,
	LPVOID lpData)
{
	CDownloadTask* pThis = (CDownloadTask*)lpData;

	if ( TotalFileSize.QuadPart )
		pThis->m_fProgress = (float)( TotalBytesTransferred.QuadPart * 100 ) / (float)TotalFileSize.QuadPart;
	else
		pThis->m_fProgress = 100.0f;

	return pThis->IsThreadEnabled() ? PROGRESS_CONTINUE : PROGRESS_CANCEL;
}

/////////////////////////////////////////////////////////////////////////////
// CDownloadTask merge

void CDownloadTask::RunMerge()
{
	bool bSuccess = true;
	for ( POSITION pos = m_oMergeFiles.GetHeadPosition(); IsThreadEnabled() && pos; )
	{
		bSuccess = m_pDownload->RunMergeFile( m_oMergeFiles.GetNext( pos ).c_str(), m_bMergeValidation, m_oMergeGaps, this ) && bSuccess;
	}

	m_bSuccess = bSuccess;
}
