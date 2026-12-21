#include "StdAfx.h"
#include "Shareaza.h"
#include "BTTrackerRequest.h"
#include "Download.h"
#include "DownloadGroups.h"
#include "DownloadSource.h"
#include "DownloadTask.h"
#include "DownloadTransfer.h"
#include "Downloads.h"
#include "FragmentedFile.h"
#include "Library.h"
#include "LibraryBuilder.h"
#include "LibraryHistory.h"
#include "Network.h"
#include "Settings.h"
#include "SharedFile.h"
#include "Transfers.h"
#include "Uploads.h"
#include "XML.h"
#include <tinyxml2.h>
#include "ValueConv.h"
#include <chrono>

uint32_t GetCurrentTimeInSeconds() {
	// Get the current system time
	SYSTEMTIME st;
	GetSystemTime(&st);

	// Convert the SYSTEMTIME to FILETIME
	FILETIME ft;
	SystemTimeToFileTime(&st, &ft);

	// Convert the FILETIME to ULARGE_INTEGER to handle the large 64-bit value
	ULARGE_INTEGER uli;
	uli.LowPart = ft.dwLowDateTime;
	uli.HighPart = ft.dwHighDateTime;

	// Convert 100-nanosecond intervals since January 1, 1601 (UTC) to seconds since January 1, 1970 (UTC)
	// Subtract the number of 100-nanosecond intervals from 1601 to 1970
	const ULONGLONG EPOCH_DIFFERENCE = 116444736000000000ULL;
	uli.QuadPart -= EPOCH_DIFFERENCE;

	// Convert 100-nanosecond intervals to seconds
	uli.QuadPart /= 10000000;

	// Cast to DWORD. Note: This will overflow in 2106.
	return static_cast<uint32_t>(uli.QuadPart);
}

//////////////////////////////////////////////////////////////////////
// CDownload construction

CDownload::CDownload() :
	m_nSerID		( Downloads.GetFreeSID() )
,	m_bExpanded		( Settings.Downloads.AutoExpand )
,	m_bSelected		( FALSE )
,	m_tCompleted	( 0 )
,	m_tAdded		( GetCurrentTimeInSeconds() )
,	m_nRunCookie	( 0 )
,	m_nGroupCookie	( 0 )

,	m_bTempPaused	( FALSE )
,	m_bPaused		( FALSE )
,	m_bBoosted		( FALSE )
,	m_bShared		( Settings.Uploads.SharePartials )
,	m_bComplete		( false )
,	m_tSaved		( 0 )
,	m_tBegan		( 0 )
,	m_bDownloading	( false )
,	m_nCompletedAtBegan ( 0 )
,	m_nStartFrom	( 0 )
#pragma warning(suppress:4355) // 'this' : used in base member initializer list
,	m_pTask			( this )
,	m_bStableName	( false )
{
}

CDownload::~CDownload()
{
	AbortTask();
	DownloadGroups.Unlink( this );
}

bool CDownload::HasStableName() const
{
	return ! m_sName.empty() && ( m_bStableName || HasHash() );
}

void CDownload::SetStableName(bool bStable)
{
	m_bStableName = bStable;
}

float CDownload::GetProgress() const
{
	return IsMoving() ? m_pTask.GetProgress() : CDownloadWithExtras::GetProgress();
}

//////////////////////////////////////////////////////////////////////
// CDownload check if a task is already running

bool CDownload::IsTasking() const
{
	return ( m_pTask.GetTaskType() != dtaskNone );
}

bool CDownload::IsMoving() const
{
	return ( m_pTask.GetTaskType() == dtaskCopy );
}

dtask CDownload::GetTaskType() const
{
	return m_pTask.GetTaskType();
}

void CDownload::AbortTask()
{
	m_pTask.Abort();
}

void CDownload::Allocate()
{
	m_pTask.Allocate();
}

void CDownload::Copy()
{
	m_pTask.Copy();
}

void CDownload::MergeFile(CListCompat< std::wstring >* pFiles, BOOL bValidation, const Fragments::List* pGaps)
{
	m_pTask.MergeFile( pFiles, bValidation, pGaps );
}

//////////////////////////////////////////////////////////////////////
// CDownload control : pause

void CDownload::Pause(BOOL bRealPause)
{
	if ( m_bComplete || m_bPaused )
		return;

	wprintf( L"Pausing download of \"%s\".\n", GetDisplayName().c_str() );

	m_bTempPaused = TRUE;

	if ( bRealPause )
		m_bPaused = TRUE;

	StopTrying();

	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownload control : resume

void CDownload::Resume()
{
	if ( IsCompleted() )
		return;

	if ( ! IsPaused() )
	{
		StartTrying();
		return;
	}

	wprintf( L"Resuming download of \"%s\".\n", GetDisplayName().c_str() );

	if ( IsFileOpen() )
	{
		for ( POSITION posSource = GetIterator(); posSource ; )
		{
			CDownloadSource* pSource = GetNext( posSource );

			pSource->OnResume();
		}
	}

	m_bPaused				= FALSE;
	m_bTempPaused			= FALSE;
	m_tReceived				= GetTickCount();
	m_bTorrentTrackerError	= FALSE;

	// Try again
	ClearFileError();

	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownload control : remove

void CDownload::Remove()
{
	StopTrying();
	CloseTorrent();
	CloseTransfers();
	AbortTask();

	wprintf( L"Cleared download \"%s\".\n", GetDisplayName().c_str() );

	if ( IsCompleted() )
		CloseFile();
	else
		DeleteFile();

	if ( ! m_sPath.empty() )
	{
		DeleteFileEx( ( m_sPath + L".png" ).c_str(), FALSE, FALSE, TRUE );
		DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, TRUE );
		DeleteFileEx( m_sPath.c_str(), FALSE, FALSE, TRUE );
		m_sPath.clear();
	}

	Downloads.Remove( this );
}

//////////////////////////////////////////////////////////////////////
// CDownload control : boost

void CDownload::Boost()
{
	if ( ! IsFileOpen() || m_bBoosted ) return;

	wprintf( L"Boosting download \"%s\" by removing bandwidth caps.\n", GetDisplayName().c_str() );

	for ( CDownloadTransfer* pTransfer = GetFirstTransfer() ; pTransfer ; pTransfer = pTransfer->m_pDlNext )
	{
		pTransfer->Boost();
	}

	m_bBoosted = TRUE;
	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownload control : sharing

void CDownload::Share(BOOL bShared)
{
	m_bShared = bShared;
	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownload control : Stop trying

void CDownload::StopTrying()
{
	if ( !IsTrying() || ( IsCompleted() && !IsSeeding() ) )
		return;

	m_tBegan = 0;
	m_bDownloading = false;
	Downloads.m_nTryingCount--;

	// if m_bTorrentRequested = TRUE, raza sends Stop
	// CloseTorrent() additionally closes uploads
	if ( IsTorrent() )
		CloseTorrent();

	CloseTransfers();
	CloseFile();
	StopSearch();
	SetModified();
}

//////////////////////////////////////////////////////////////////////
// CDownload control : StartTrying

void CDownload::StartTrying()
{
	assert( !IsCompleted() || IsSeeding() );
	assert( !IsPaused() );
	if ( IsTrying() || IsPaused() || ( IsCompleted() && !IsSeeding() ) )
		return;

	if ( !Network.IsConnected() && !Network.Connect( TRUE ) )
		return;

	m_tBegan = GetTickCount();
	m_nCompletedAtBegan = GetVolumeComplete();
	Downloads.m_nTryingCount++;

	if ( ! GetEmptyFragmentList().empty() )
		SetStartFrom( GetEmptyFragmentList().begin()->begin() );
	else
		SetStartFrom();
}

QWORD CDownload::GetRealSpeed()
{
	uint32_t tTime = GetTickCount() - m_tBegan;
	if ( tTime > 0 )
		return ( GetVolumeComplete() - m_nCompletedAtBegan ) * 1000 / tTime;
	return 0;
}

void CDownload::SetStartFrom(QWORD nStartFrom)
{
	m_nStartFrom = nStartFrom;
	m_tStartFromSet = GetTickCount();
}

QWORD CDownload::GetNonRandomEnd(bool bForce)
{
	if ( m_nBitrate < 8 )
		return 0;

	if ( m_nBitrate == ~(QWORD)0 )
		return this->m_nSize;

	QWORD nByterate = ( m_nBitrate / 8 );

	if ( Settings.Downloads.MediaBuffer && m_tStartFromSet > 0 &&
		( GetRealSpeed() > nByterate || GetAverageSpeed() > nByterate || bForce ) )
		return m_nStartFrom + ( ( ( GetTickCount() - m_tStartFromSet + Settings.Downloads.MediaBuffer ) / 1000 ) * nByterate );

	return 0;
}

//////////////////////////////////////////////////////////////////////
// CDownload control : GetStartTimer

uint32_t CDownload::GetStartTimer() const
{
	return m_tBegan ;
}

//////////////////////////////////////////////////////////////////////
// CDownload state checks

bool CDownload::IsStarted() const
{
	return GetVolumeComplete() > 0;
}

bool CDownload::IsPaused(bool bRealState /*= false*/) const
{
	if ( bRealState )
		return m_bPaused != 0;
	else
		return m_bTempPaused != 0;
}

// Is the download receiving data?
bool CDownload::IsDownloading() const
{
	return m_bDownloading;
}

bool CDownload::IsCompleted() const
{
	return m_bComplete;
}

bool CDownload::IsBoosted() const
{
	return ( m_bBoosted != 0 );
}

// Is the download currently trying to download?
bool CDownload::IsTrying() const
{
	return ( m_tBegan != 0 );
}

bool CDownload::IsShared() const
{
	return m_bShared ||
		( Settings.Gnutella1.EnableToday && m_oSHA1 ) ||
		( Settings.Gnutella2.EnableToday && HasHash() ) ||
		( Settings.eDonkey.EnableToday && m_oED2K ) ||
		( Settings.DC.EnableToday && m_oTiger ) ||
		( Settings.BitTorrent.EnableToday && IsTorrent() && ( IsSeeding() || IsStarted() ) );
}

uint32_t CDownload::GetDateAddedInSeconds() const
{
	return m_tAdded;
}

std::wstring CDownload::GetDateAdded() const
{
	const ULONGLONG EPOCH_DIFFERENCE = 116444736000000000ULL;
	ULARGE_INTEGER uli;
	uli.QuadPart = static_cast<ULONGLONG>(m_tAdded) * 10000000 + EPOCH_DIFFERENCE;

	// Convert ULARGE_INTEGER to FILETIME
	FILETIME ft;
	ft.dwLowDateTime = uli.LowPart;
	ft.dwHighDateTime = uli.HighPart;

	// Convert FILETIME to SYSTEMTIME
	SYSTEMTIME st;
	FileTimeToSystemTime(&ft, &st);

	// Format the SYSTEMTIME to a CString
	std::wstring result;
	result = std::format( L"{:02}/{:02}/{:04} {:02}:{:02}:{:02}",  st.wDay,  st.wMonth,  st.wYear,  st.wHour,  st.wMinute,  st.wSecond );

	return result;
}

std::wstring CDownload::GetDownloadStatus() const
{
	std::wstring strText;
	int32_t nSources = GetEffectiveSourceCount();

	if ( IsCompleted() )
	{
		if ( IsSeeding() )
		{
			if ( m_bTorrentTrackerError )
				LoadString( strText, IDS_STATUS_TRACKERDOWN );
			else
				LoadString( strText, IDS_STATUS_SEEDING );
		}
		else
			LoadString( strText, IDS_STATUS_COMPLETED );
	}
	else if ( IsPaused() )
	{
		if ( GetFileError() != ERROR_SUCCESS )
			if ( IsMoving() )
				LoadString( strText, IDS_STATUS_CANTMOVE );
			else
				LoadString( strText, IDS_STATUS_FILEERROR );
		else
			LoadString( strText, IDS_STATUS_PAUSED );
	}
	else if ( IsMoving() )
		LoadString( strText, IDS_STATUS_MOVING );
	else if ( IsStarted() && GetProgress() == 100.0f )
		LoadString( strText, IDS_STATUS_VERIFYING );
	else if ( IsDownloading() )
	{
		uint32_t nTime = GetTimeRemaining();

		if ( nTime == 0xFFFFFFFF )
			LoadString( strText, IDS_STATUS_ACTIVE );
		else if ( nTime == 0 )
			LoadString( strText, IDS_STATUS_DOWNLOADING );
		else if ( nTime > 86400 )
			strText = std::format( L"{}:{:02}:{:02}:{:02}",  nTime / 86400,  ( nTime / 3600 ) % 24,  ( nTime / 60 ) % 60,  nTime % 60  );
		else
			strText = std::format( L"{}:{:02}:{:02}",  nTime / 3600,  ( nTime / 60 ) % 60,  nTime % 60  );
	}
	else if ( ! IsTrying() )
		LoadString( strText, IDS_STATUS_QUEUED );
	else if ( nSources > 0 )
		LoadString( strText, IDS_STATUS_PENDING );
	else if ( IsTorrent() )
	{
		if ( GetTaskType() == dtaskAllocate )
			LoadString( strText, IDS_STATUS_CREATING );
		else if ( m_bTorrentTrackerError )
			LoadString( strText, IDS_STATUS_TRACKERDOWN );
		else
			LoadString( strText, IDS_STATUS_TORRENT );
	}
	else
		LoadString( strText, IDS_STATUS_QUEUED );

	return strText;
}

int32_t CDownload::GetClientStatus() const
{
	return IsCompleted() ? -1 : (int32_t)GetEffectiveSourceCount();
}

std::wstring CDownload::GetDownloadSources() const
{
	int32_t nTotalSources = GetSourceCount();
	int32_t nSources = GetEffectiveSourceCount();

	std::wstring strText;
	if ( IsCompleted() )
	{
		if ( m_bVerify == TRI_TRUE )
			LoadString( strText, IDS_STATUS_VERIFIED );
		else if ( m_bVerify == TRI_FALSE )
			LoadString( strText, IDS_STATUS_UNVERIFIED );
	}
	else if ( nTotalSources == 0 )
		LoadString( strText, IDS_STATUS_NOSOURCES );
	else if ( nSources == nTotalSources )
	{
		std::wstring strSource;
		LoadSourcesString( strSource,  nSources );
		strText = std::format( L"({} {})",  nSources,  strSource.c_str()  );
	}
	else
	{
		std::wstring strSource;
		LoadSourcesString( strSource,  nTotalSources, true );
		strText = std::format( L"({}/{} {})",  nSources,  nTotalSources,  strSource.c_str()  );
	}
	return strText;
}

//////////////////////////////////////////////////////////////////////
// CDownload run handler

void CDownload::OnRun()
{
	// Set the currently downloading state
	// (Used to optimize display in Ctrl/Wnd functions)
	m_bDownloading = false;

	uint32_t tNow = GetTickCount();

	if ( ! IsPaused() )
	{
		if ( GetFileError() != ERROR_SUCCESS  )
		{
			// File or disk errors
			Pause( FALSE );
		}
		else if ( IsMoving() )
		{
			if ( ! IsCompleted() && ! IsTasking() )
				OnDownloaded();
		}
		else if ( IsTrying() || IsSeeding() )
		{
			// This download is trying to download
			OpenDownload();
			
			if (GetEffectiveSourceCount() == 0)
				Downloads.m_nTryingNoSourcesCount++;

			//'Dead download' check- if download appears dead, give up and allow another to start.
			if ( ! IsCompleted() && ( tNow - GetStartTimer() ) > ( 3 * 60 * 60 * 1000 )  )
			{	//If it's not complete, and we've been trying for at least 3 hours

				uint32_t tHoursToTry = min( ( GetEffectiveSourceCount() + 49u ) / 50u, 9lu ) + Settings.Downloads.StarveGiveUp;

				if (  ( tNow - m_tReceived ) > ( tHoursToTry * 60 * 60 * 1000 ) )
				{	//And have had no new data for 5-14 hours

					if ( IsTorrent() )	//If it's a torrent
					{
						if ( Downloads.GetTryingCount( true, Settings.BitTorrent.DownloadTorrents ) >= Settings.BitTorrent.DownloadTorrents )
						{	//If there are other torrents that could start
							StopTrying();		//Give up for now, try again later
							return;
						}
					}
					else			//It's a regular download
					{
						if ( Downloads.GetTryingCount() >= ( Settings.Downloads.MaxFiles + Settings.Downloads.MaxFileSearches ) )
						{	//If there are other downloads that could try
							StopTrying();		//Give up for now, try again later
							return;
						}
					}
				}
			}	//End of 'dead download' check

			// Run the download
			RunTorrent( tNow );
			RunSearch( tNow );
			RunValidation();

			if ( IsSeeding() )
			{
				// Mark as collapsed to get correct heights when dragging files
				if ( ! Settings.General.DebugBTSources && m_bExpanded )
					m_bExpanded = FALSE;
			}
			else
			{
				if ( IsComplete() && IsFileOpen() )
				{
					if ( IsFullyVerified() )
						OnDownloaded();
				}
				else if ( CheckTorrentRatio() )
				{
					if ( Network.IsConnected() )
						StartTransfersIfNeeded( tNow );
					else
					{
						StopTrying();
						return;
					}
				}
			}

			// Calculate the current downloading state
			if ( HasActiveTransfers() )
				m_bDownloading = true;

			// Mutate regular download to torrent download
			if ( Settings.BitTorrent.EnablePromote && m_oBTH && ! IsTorrent() )
			{
				m_pTorrent.Clear();
				m_pTorrent.m_oMD5	= m_oMD5;
				m_pTorrent.m_oBTH	= m_oBTH;
				m_pTorrent.m_oSHA1	= m_oSHA1;
				m_pTorrent.m_oED2K	= m_oED2K;
				m_pTorrent.m_oTiger	= m_oTiger;
				m_pTorrent.m_sName	= m_sName;
				m_pTorrent.m_nSize	= m_nSize;
				SetTorrent();
			}
		}
		else if ( ! IsCompleted() && m_bVerify != TRI_TRUE )
		{
			// This is pending download
			if ( Network.IsConnected() )
			{
				// We have extra regular downloads 'trying' so when a new slot
				// is ready, a download has sources and is ready to go.
				if ( Downloads.GetTryingCount() < ( Settings.Downloads.MaxFiles + Settings.Downloads.MaxFileSearches ) )
				{
					if ( ! IsTorrent() ||
						// Torrents only try when 'ready to go'. (Reduce tracker load)
						( Downloads.GetCount() < Settings.BitTorrent.DownloadTorrents 
						|| Downloads.GetTryingCount( true,  Settings.BitTorrent.DownloadTorrents ) < Settings.BitTorrent.DownloadTorrents ) )
					{
						Resume();
					}
				}
			}
		}
	}

	// Don't save Downloads with many sources too often, since it's slow
	if ( tNow - m_tSaved >=
		( GetCount() > 20 ? 5 * Settings.Downloads.SaveInterval : Settings.Downloads.SaveInterval ) )
	{
		if ( IsModified() )
		{
			FlushFile();
			if ( Save() )
				m_tSaved = tNow;
		}
	}
}

//////////////////////////////////////////////////////////////////////
// CDownload download complete handler

void CDownload::OnDownloaded()
{
//	assert( m_bComplete == false );

	wprintf( L"Completed download of \"%s\".\n", GetDisplayName().c_str() );

	m_tCompleted = GetTickCount();
	m_bDownloading = false;

	StopSearch();

	CloseTransfers();

	// AppendMetadata();

	if ( GetTaskType() == dtaskMergeFile )
	{
		AbortTask();
	}

	m_pTask.Copy();
}

//////////////////////////////////////////////////////////////////////
// CDownload moved handler

void CDownload::OnMoved()
{
	CRazaSingleLock pTransfersLock( &Transfers.m_pSection, TRUE );

	// We just completed torrent
	if ( IsTorrent() )
	{
		if ( IsFullyVerified() )
		{
			// Set to FALSE to prevent sending 'stop' announce to tracker
			m_bTorrentRequested = FALSE;
			StopTrying();

			// Send 'completed' announce to tracker
			SendCompleted();

			// This torrent is now seeding
			m_bSeeding = TRUE;
			m_bVerify = TRI_TRUE;
			m_bTorrentStarted = TRUE;
			m_bTorrentRequested = TRUE;
		}
		else // Something wrong (?), since we moved the torrent
		{
			// Explicitly set to TRUE to send stop announce to tracker
			m_bTorrentRequested = TRUE;
			StopTrying();
		}
	}
	else
		StopTrying();

	assert( ! m_sPath.empty() );
	DeleteFileEx( ( m_sPath + L".png" ).c_str(), FALSE, FALSE, TRUE );
	DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, TRUE );
	DeleteFileEx( m_sPath.c_str(), FALSE, FALSE, TRUE );
	m_sPath.clear();

	// Download finalized, tracker notified, set flags that we completed
	m_bComplete		= true;
	m_tCompleted	= GetTickCount();
}

//////////////////////////////////////////////////////////////////////
// CDownload open the file

BOOL CDownload::OpenDownload()
{
	if ( m_sName.empty() )
		// Download has no name yet, postponing
		return TRUE;

	if ( IsFileOpen() )
		// Already opened
		return TRUE;

	SetModified();

	if ( IsTorrent() && ! ( m_oSHA1 || m_oTiger || m_oED2K || m_oMD5 ) )
	{
		if ( Open( m_pTorrent ) )
			return TRUE;
	}
	else
	{
		if ( Open( this ) )
			return TRUE;
	}

	if ( m_nSize != SIZE_UNKNOWN && ! Downloads.IsSpaceAvailable( m_nSize, Downloads.dlPathIncomplete ) )
	{
		std::wstring sFileError;
		sFileError = std::format( L"Insufficient disk space to download \"{{}}\" ({{}}).", m_sName.c_str(), Settings.SmartVolume( m_nSize ).c_str() );
		SetFileError( ERROR_DISK_FULL, sFileError.c_str() );

		wprintf( L"%s\n", sFileError.c_str() );
	}

	return FALSE;
}

//////////////////////////////////////////////////////////////////////
// CDownload prepare file

BOOL CDownload::PrepareFile()
{
	return OpenDownload() && IsRemaining();
}

//////////////////////////////////////////////////////////////////////
// CDownload seed

BOOL CDownload::SeedTorrent()
{
	if ( IsMoving() || IsCompleted() )
		return FALSE;

	assert( IsFileOpen() == FALSE );
	if ( IsFileOpen() )
		return FALSE;

	assert( m_pTorrent.GetCount() );

	auto_ptr< CFragmentedFile > pFragmentedFile( new CFragmentedFile );
	if ( ! pFragmentedFile.get() )
		// Out of memory
		return FALSE;

	if ( ! pFragmentedFile->Open( m_pTorrent, FALSE ) )
	{
		SetFileError( pFragmentedFile->GetFileError(), pFragmentedFile->GetFileErrorString().c_str() );
		return FALSE;
	}

	AttachFile( pFragmentedFile.release() );

	if ( IsSingleFileTorrent() )
	{
		// Refill missed hashes for single-file torrent
		CBTInfo::CBTFile* pBTFile = m_pTorrent.m_pFiles.GetHead();
		if ( ! m_pTorrent.m_oSHA1 && pBTFile->m_oSHA1 )
			m_pTorrent.m_oSHA1 = pBTFile->m_oSHA1;
		if ( ! m_pTorrent.m_oTiger && pBTFile->m_oTiger )
			m_pTorrent.m_oTiger = pBTFile->m_oTiger;
		if ( ! m_pTorrent.m_oED2K && pBTFile->m_oED2K )
			m_pTorrent.m_oED2K = pBTFile->m_oED2K;
		if ( ! m_pTorrent.m_oMD5 && pBTFile->m_oMD5 )
			m_pTorrent.m_oMD5 = pBTFile->m_oMD5;

		// Refill missed hash for library file
		CQuickLock oLock( Library.m_pSection );
		if ( CLibraryFile* pLibraryFile = LibraryMaps.LookupFileByPath( pBTFile->FindFile().c_str() ) )
		{
			if ( ! pLibraryFile->m_oBTH && m_oBTH )
			{
				Library.RemoveFile( pLibraryFile );

				pLibraryFile->m_oBTH = m_oBTH;

				Library.AddFile( pLibraryFile );
			}
		}
	}

	// Refill missed hashes
	if ( ! m_oSHA1 && m_pTorrent.m_oSHA1 )
		m_oSHA1 = m_pTorrent.m_oSHA1;
	if ( ! m_oTiger && m_pTorrent.m_oTiger )
		 m_oTiger = m_pTorrent.m_oTiger;
	if ( ! m_oED2K && m_pTorrent.m_oED2K )
		m_oED2K = m_pTorrent.m_oED2K;
	if ( ! m_oMD5 && m_pTorrent.m_oMD5 )
		m_oMD5 = m_pTorrent.m_oMD5;

	GenerateTorrentDownloadID();

	m_bSeeding = TRUE;
	m_bComplete = true;
	m_tCompleted = GetTickCount();
	m_bVerify = TRI_TRUE;

	memset( m_pTorrentBlock, TRI_TRUE, m_nTorrentBlock );
	m_nTorrentSuccess = m_nTorrentBlock;

	MakeComplete();
	ResetVerification();

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownload load and save

BOOL CDownload::Load(const wchar_t* pszName)
{
	assert( m_sPath.empty() );
	m_sPath = pszName;

	BOOL bSuccess = FALSE;

	int32_t nResult = LoadFile( m_sPath.c_str() );
	if ( nResult == 1 )
		bSuccess = TRUE;
	else if ( nResult < 0 )
		return FALSE;

	if ( ! bSuccess )
	{
		nResult = LoadFile( ( m_sPath + L".sav" ).c_str() );
		if ( nResult == 1 )
		{
			bSuccess = TRUE;
			Save();
		}
		else if ( nResult < 0 )
		{
			return FALSE;
		}
	}

	m_nSaveCookie = m_nCookie;

	return bSuccess;
}

int32_t CDownload::LoadFile(const wchar_t* pszPath)
{
	// New format: semantic XML document
	if ( PathFileExists( pszPath ) )
	{
		tinyxml2::XMLDocument* pDoc = ( [&]() -> tinyxml2::XMLDocument* { tinyxml2::XMLDocument* pXmlDoc = new tinyxml2::XMLDocument(); if ( pXmlDoc->LoadFile( Conv::Utf8( pszPath ).c_str() ) != tinyxml2::XML_SUCCESS || pXmlDoc->RootElement() == NULL ) { delete pXmlDoc; return NULL; } return pXmlDoc; }() );
		if ( pDoc != NULL )
		{
			bool bLoaded = false;
			try
			{
				const tinyxml2::XMLElement* pRoot = pDoc->RootElement();
				if ( pRoot != NULL && strcmp( pRoot->Name(), "download" ) == 0 )
					bLoaded = FromXML( pRoot );
			}
			catch ( const CRazaException& )
			{
			// Ignore parse errors (malformed data)
		}

			delete pDoc;

			if ( bLoaded )
				return 1;

			wprintf( L"Unable to open local file \"%s\" for download, aborting.\n", pszPath );
			return 0;
		}
		// Not valid XML
		wprintf( L"Unable to open local file \"%s\" for download, aborting.\n", pszPath );
		return 0;
	}

	return 0;
}

BOOL CDownload::Save(BOOL bFlush)
{
	CRazaSingleLock pTransfersLock( &Transfers.m_pSection, TRUE );

	if ( m_sPath.empty() )
	{
		// From incomplete folder
		m_sPath = Settings.Downloads.IncompletePath + L"\\" + GetFilename() + L".sd";
	}

	m_nSaveCookie = m_nCookie;
	m_tSaved = GetTickCount();

	if ( m_bComplete && !m_bSeeding )
		return TRUE;

	if ( m_bSeeding && !Settings.BitTorrent.AutoSeed )
		return TRUE;

	DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, FALSE );

	tinyxml2::XMLDocument oDoc;
	oDoc.Clear();
	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "download" );
	oDoc.InsertEndChild( pRoot );
	{ std::string strVal = Conv::Utf8( L"shareaza-download" ); if ( !strVal.empty() ) (pRoot)->SetAttribute( "format", strVal.c_str() ); };

	try
	{
		ToXML( pRoot );
	}
	catch ( const CRazaException& )
	{
		DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, FALSE );
		return FALSE;
	}

	const std::wstring strSav = std::wstring( L"\\\\?\\" ) + m_sPath + L".sav";

	// Data is written with FILE_FLAG_WRITE_THROUGH, so no extra flush is needed
	UNREFERENCED_PARAMETER( bFlush );

	if ( ! ( [&]() -> bool { tinyxml2::XMLPrinter oPrinter( NULL, false, 0 ); oDoc.Print( &oPrinter ); size_t nXmlSize = oPrinter.CStrSize(); if ( nXmlSize > 0 && oPrinter.CStr()[ nXmlSize - 1 ] == 0 ) nXmlSize--; CRazaFile pXmlFile; if ( ! pXmlFile.Open( strSav.c_str(), CRazaFile::modeWrite | CRazaFile::modeCreate | CRazaFile::osWriteThrough ) ) return false; try { if ( nXmlSize ) pXmlFile.Write( oPrinter.CStr(), (UINT)nXmlSize ); pXmlFile.Close(); } catch ( const CRazaException& ) { pXmlFile.Abort(); return false; } return true; }() ) || ! PathFileExists( strSav.c_str() ) )
	{
		DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, FALSE );
		return FALSE;
	}

	BOOL bSuccess = ::MoveFileEx( strSav.c_str(),
		( std::wstring( L"\\\\?\\" ) + m_sPath ).c_str(),
		MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH );

	if ( ! bSuccess )
		DeleteFileEx( ( m_sPath + L".sav" ).c_str(), FALSE, FALSE, FALSE );

	return bSuccess;
}

BOOL CDownload::OnVerify(const CLibraryFile* pFile, TRISTATE bVerified)
{
	ASSUME_LOCK( Library.m_pSection );

	if ( ! CDownloadWithExtras::OnVerify( pFile, bVerified ) )
		return FALSE;

	if ( bVerified != TRI_FALSE && ( ! IsTorrent() || IsSingleFileTorrent() ) )
	{
		if ( ! m_oSHA1 && pFile->m_oSHA1 )
			m_oSHA1 = pFile->m_oSHA1;
		if ( ! m_oTiger && pFile->m_oTiger )
			m_oTiger = pFile->m_oTiger;
		if ( ! m_oED2K && pFile->m_oED2K )
			m_oED2K = pFile->m_oED2K;
		if ( ! m_oMD5 && pFile->m_oMD5 )
			m_oMD5 = pFile->m_oMD5;

		// Auto-start for certain file extensions
		const std::wstring strExt = PathFindExtension( pFile->GetPath().c_str() );
		if ( _wcsicmp( strExt.c_str(), L".torrent" ) == 0 )
		{
			wprintf( L"Auto-starting torrent file: %s\n", pFile->GetPath().c_str() );
			theApp.OpenTorrent( pFile->GetPath().c_str(), TRUE );
		}
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CDownload serialize



void CDownload::ForceComplete()
{
	m_bPaused = FALSE;
	m_bTempPaused = FALSE;
	m_bVerify = TRI_FALSE;
	MakeComplete();
	StopTrying();
	Share( FALSE );
	OnDownloaded();
}

BOOL CDownload::Launch(int32_t nIndex, CRazaSingleLock* pLock, BOOL bForceOriginal)
{
	UNREFERENCED_PARAMETER( nIndex );
	UNREFERENCED_PARAMETER( pLock );
	UNREFERENCED_PARAMETER( bForceOriginal );

	// 外部程序集成已移除：不再启动已下载文件。
	return FALSE;
}

BOOL CDownload::Enqueue(int32_t nIndex, CRazaSingleLock* pLock)
{
	UNREFERENCED_PARAMETER( nIndex );
	UNREFERENCED_PARAMETER( pLock );

	return TRUE;
}

bool CDownload::Resize(QWORD nNewSize)
{
	if ( m_nSize == nNewSize )
		return false;

	// Check for possible change to multi-file download
	if ( ! m_oSHA1 && ! m_oTiger && ! m_oED2K && ! m_oMD5 && ( m_oBTH || IsTorrent() ) && IsFileOpen() )
	{
		// Remove old file
		AbortTask();
		ClearVerification();
		CloseFile();
		DeleteFile();

		// Create a fresh one
		AttachFile( new CFragmentedFile );
	}

	SetSize( nNewSize );

	return true;
}


//////////////////////////////////////////////////////////////////////
// CDownload XML persistence

void CDownload::ToXML(tinyxml2::XMLElement* pNode)
{
	CDownloadWithExtras::ToXML( pNode );

	(pNode)->SetAttribute( "expanded", m_bExpanded != FALSE );
	(pNode)->SetAttribute( "paused", m_bPaused != FALSE );
	(pNode)->SetAttribute( "boosted", m_bBoosted != FALSE );
	(pNode)->SetAttribute( "shared", m_bShared != FALSE );
	(pNode)->SetAttribute( "serialId", (uint32_t)m_nSerID );
	(pNode)->SetAttribute( "added", (uint32_t)m_tAdded );
	{ std::string strVal = Conv::Utf8( m_sTargetFolder ); if ( !strVal.empty() ) (pNode)->SetAttribute( "targetFolder", strVal.c_str() ); };
}

bool CDownload::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( ! CDownloadWithExtras::FromXML( pNode ) )
		return false;

	m_bExpanded = (pNode)->BoolAttribute( "expanded", false ) ? TRUE : FALSE;
	m_bPaused = (pNode)->BoolAttribute( "paused", false ) ? TRUE : FALSE;
	m_bTempPaused = m_bPaused;
	m_bBoosted = (pNode)->BoolAttribute( "boosted", false ) ? TRUE : FALSE;
	m_bShared = (pNode)->BoolAttribute( "shared", false ) ? TRUE : FALSE;
	m_nSerID = (uint32_t)(pNode)->UnsignedAttribute( "serialId" );

	DownloadGroups.Link( this );

	m_tAdded = (uint32_t)(pNode)->UnsignedAttribute( "added" );
	m_sTargetFolder = Conv::Wide( (pNode)->Attribute( "targetFolder" ) );

	return true;
}
