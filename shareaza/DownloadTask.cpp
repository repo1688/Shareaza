#include "StdAfx.h"
#if defined(_WIN32)
#include <winioctl.h>
#endif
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

	Verify( BeginThread( "Download Task : Allocate" ) );
}

void CDownloadTask::Copy()
{
	Construct( dtaskCopy );

	m_sDestination = DownloadGroups.GetCompletedPath( m_pDownload );
	while ( ! m_sDestination.empty() && m_sDestination.back() == RazaPathSep )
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
#if defined(_WIN32)
	HANDLE hFile = CreateFile( m_pDownload->m_sPath.c_str(), GENERIC_WRITE,
		FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
		NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL );
	VerifyFileAccess( hFile, m_pDownload->m_sPath.c_str() );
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
		DeviceIoControl( hFile, FSCTL_SET_SPARSE, NULL, 0, NULL, 0, (LPDWORD)&dwOut, NULL );
	}

	if ( m_pDownload->m_nSize > 0 && m_pDownload->m_nSize != SIZE_UNKNOWN )
	{
		LARGE_INTEGER nOffset;
		nOffset.QuadPart = m_pDownload->m_nSize - 1;
		SetFilePointerEx( hFile, nOffset, NULL, FILE_BEGIN );

		uint8_t bZero = 0;
		uint32_t nSize = 0;
		WriteFile( hFile, &bZero, 1, (LPDWORD)&nSize, NULL );
	}

	CloseHandle( hFile );
#else
	// POSIX has no FSCTL_SET_SPARSE equivalent; ftruncate sets the logical
	// size so resume offsets and progress behave identically.
	const std::string sUtf8Path = RazaUtf16ToUtf8( m_pDownload->m_sPath.c_str() );
	RazaFileHandle hFile = ::open( sUtf8Path.c_str(), O_WRONLY | O_CREAT | O_CLOEXEC, 0644 );
	if ( hFile < 0 )
		return;

	struct stat st = {};
	if ( fstat( hFile, &st ) == 0 && st.st_size != 0 )
	{
		::close( hFile );
		return;
	}

	if ( m_pDownload->m_nSize > 0 && m_pDownload->m_nSize != SIZE_UNKNOWN )
		::ftruncate( hFile, static_cast< off_t >( m_pDownload->m_nSize ) );

	::close( hFile );
#endif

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

#if defined(_WIN32)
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
#endif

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
