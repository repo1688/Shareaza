#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Transfers.h"
#include "Uploads.h"
#include "UploadFile.h"
#include "UploadFiles.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "UploadTransfer.h"
#include "UploadTransferHTTP.h"

#include "SharedFile.h"
#include "Download.h"
#include "Downloads.h"


//////////////////////////////////////////////////////////////////////
// CUploadTransfer construction

CUploadTransfer::CUploadTransfer(PROTOCOLID nProtocol)
	: CTransfer			( nProtocol )
	, m_pQueue			( NULL )
	, m_pBaseFile		( NULL )
	, m_nUserRating		( urNew )
	, m_nFileBase		( 0 )
	, m_bFilePartial	( FALSE )
	, m_bLive			( TRUE )
	, m_nRequests		( 0 )
	, m_nUploaded		( 0 )
	, m_tContent		( 0 )
	, m_bStopTransfer	( FALSE )
	, m_tRotateTime		( 0 )
	, m_tAverageTime	( 0 )
	, m_nAveragePos		( 0 )
	, m_tRatingTime		( 0 )
	, m_nMaxRate		( 0 )
	, m_pFile			( NULL )
{
	m_nBandwidth		= Settings.Bandwidth.Request;
	m_nOffset			= 0; // ?
	ZeroMemory( m_nAverageRate, sizeof( m_nAverageRate ) );

	Uploads.Add( this );
}

CUploadTransfer::~CUploadTransfer()
{
	Close();
	UploadFiles.Remove( this );
	Uploads.Remove( this );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer remove record

void CUploadTransfer::Remove(BOOL bMessage, const wchar_t* pszReason)
{
	assert( this != NULL );

	if ( bMessage && m_oFile.m_sName.length() > 0 )
	{
		wprintf( L"Removed upload of \"%s\" to %s.\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );
	}

	m_nUploaded = 1;
	Close( pszReason );

	delete this;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer close connection

void CUploadTransfer::Close(const wchar_t* pszReason)
{
	AssumeLock( Transfers.m_pSection, "Transfers.m_pSection" );

	if ( m_nState == upsNull ) return;
	m_nState = upsNull;

	CTransfer::Close( pszReason );
	UploadQueues.Dequeue( this );
	CloseFile();

	if ( m_nUploaded == 0 ) Remove( FALSE );
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer promotion


//////////////////////////////////////////////////////////////////////
// CUploadTransfer rename handler

BOOL CUploadTransfer::OnRename(const wchar_t* pszSource, const wchar_t* pszTarget)
{
	if ( ! m_pFile || ! m_pFile->FindByPath( pszSource ) )
		// Unknown name
		return FALSE;

	if ( pszTarget == NULL )
	{
		// Dequeue, close transfer and release a file
		wprintf( L"Stopped uploading \"%s\" to %s because the file was deleted.\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );
		Close();
		return TRUE;
	}
	else if ( pszTarget == (const wchar_t*)1 )
	{
		// Just release a file
		CloseFile();
		return TRUE;
	}
	else
	{
		// Reopen file
		m_oFile.m_sPath = pszTarget;
		if ( OpenFile() )
		{
			// Successfully reopened
			return TRUE;
		}

		wprintf( L"Stopped uploading \"%s\" to %s because the file was deleted.\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );
		Close();
		return FALSE;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer statistics

float CUploadTransfer::GetProgress() const
{
	if ( m_nState != upsUploading || m_nLength == 0 || m_nLength == SIZE_UNKNOWN ) return 0;
	return (float)m_nPosition / (float)m_nLength;
}

uint32_t CUploadTransfer::GetAverageSpeed()
{
	if ( m_nState != upsUploading || m_nLength == 0 || m_nLength == SIZE_UNKNOWN ) return GetMeasuredSpeed();
	uint32_t nTime = (uint32_t)( ( uv_hrtime() - m_tContent ) / 1000000000ull );
	return nTime ? (uint32_t)( m_nPosition / nTime ) : 0;
}

uint32_t CUploadTransfer::GetMaxSpeed() const
{
	return m_nMaxRate;
}

uint32_t CUploadTransfer::GetMeasuredSpeed()
{
	// Calculate Output
	MeasureOut();

	// Return calculated speed
	return m_mOutput.nMeasure;
}

void CUploadTransfer::SetSpeedLimit(uint32_t nLimit)
{
	ZeroMemory( m_nAverageRate, sizeof m_nAverageRate );
	m_nBandwidth	= nLimit;
	m_tAverageTime	= 0;
	m_nAveragePos	= 0;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer run handler

BOOL CUploadTransfer::OnRun()
{
	uint64_t tNow = uv_hrtime();

	LongTermAverage( tNow );
	RotatingQueue( tNow );
	CalculateRating( tNow );
	return CTransfer::OnRun();
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer read and write handlers

BOOL CUploadTransfer::OnRead()
{
	uint64_t tLastRead = m_mInput.tLast;

	if ( ! CTransfer::OnRead() ) return FALSE;

	if ( m_mInput.tLast != tLastRead && ! m_bLive )
	{
		m_bLive = TRUE;
		Uploads.EnforcePerHostLimit( this );
	}

	return TRUE;
}

BOOL CUploadTransfer::OnWrite()
{
	uint64_t tLastSend = m_mOutput.tLast;

	if ( ! CTransfer::OnWrite() ) return FALSE;

	if ( m_mOutput.tLast != tLastSend && ! m_bLive )
	{
		m_bLive = TRUE;
		Uploads.EnforcePerHostLimit( this );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer long term averaging

void CUploadTransfer::LongTermAverage(uint64_t tNow)
{
	if ( m_nState != upsUploading || m_nLength == 0 || m_nLength == SIZE_UNKNOWN ) return;

	uint32_t nSpeed = GetMeasuredSpeed();
	m_nMaxRate = std::max( m_nMaxRate, nSpeed );

	if ( Settings.Live.BandwidthScale < 100 )
	{
		nSpeed = nSpeed * 100 / std::max( uint32_t( 1 ), Settings.Live.BandwidthScale );
	}

	m_nAverageRate[ m_nAveragePos ] = std::max( m_nAverageRate[ m_nAveragePos ], nSpeed );

	if ( tNow - m_tAverageTime < 2000ull * 1000000ull || m_nAverageRate[ m_nAveragePos ] == 0 ) return;

	m_tAverageTime = tNow;
	m_nAveragePos = ( m_nAveragePos + 1 ) % ULA_SLOTS;

	uint32_t nAverage = 0;

	for ( int32_t nPos = 0 ; nPos < ULA_SLOTS ; nPos++ )
	{
		if ( m_nAverageRate[ nPos ] == 0 ) return;
		nAverage += m_nAverageRate[ nPos ];
	}

	m_nAverageRate[ m_nAveragePos ] = 0;
	nAverage = nAverage / ULA_SLOTS * 9 / 8;
	nAverage = std::max( nAverage, Settings.Uploads.ClampdownFloor );

	if ( nAverage < m_nBandwidth * ( 100 - Settings.Uploads.ClampdownFactor ) / 100 )
	{
		uint32_t nOld = m_nBandwidth;	// Save

		m_nBandwidth = std::min( nAverage, m_nBandwidth );

		wprintf( L"Changing upload throttle on %s from %s to %s\n", m_sAddress.c_str(), Settings.SmartSpeed( nOld ).c_str(), Settings.SmartSpeed( m_nBandwidth ).c_str() );
	}
	else if ( m_pQueue && m_pQueue->GetAvailableBandwidth() )
	{
		uint32_t nOld = m_nBandwidth;	// Save
		ZeroMemory( m_nAverageRate, sizeof( m_nAverageRate ) );

		uint32_t nIncrease = m_pQueue->GetAvailableBandwidth() / ( m_pQueue->GetTransferCount() + 1 );
		if ( nIncrease + m_nBandwidth < m_nMaxRate )
			m_nBandwidth += nIncrease;
		else
			m_nBandwidth = m_nMaxRate;

		wprintf( L"Changing upload throttle on %s from %s to %s\n", m_sAddress.c_str(), Settings.SmartSpeed( nOld ).c_str(), Settings.SmartSpeed( m_nBandwidth ).c_str() );
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer rotating queue

void CUploadTransfer::RotatingQueue(uint64_t tNow)
{
	CRazaSingleLock pLock( &UploadQueues.m_pSection );
	if ( ! pLock.Lock( 250 ) )
		return;

	if ( m_pQueue != NULL && UploadQueues.Check( m_pQueue ) &&	//Is this queue able to rotate?
		 m_pQueue->m_bRotate && m_pQueue->IsActive( this ) && ! m_bStopTransfer )
	{
		uint64_t tRotationLength = (uint64_t)m_pQueue->m_nRotateTime * 1000000ull;

		// High ranked users can get a longer rotate time
		if ( ( m_pQueue->m_bRewardUploaders ) && ( m_nUserRating == urCredit ) )
			tRotationLength <<= 1;

		pLock.Unlock();

		if ( m_tRotateTime == 0 )									//If the upload hasn't started yet
		{
			if ( m_nState == upsUploading ) m_tRotateTime = tNow;	//Set the upload as having started
		}
		else if ( tNow - m_tRotateTime >= tRotationLength )			//Otherwise check if it should rotate
		{
			m_bStopTransfer	= TRUE;
		}
	}
	else
	{
		m_tRotateTime = 0;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer calculate rating

void CUploadTransfer::CalculateRating(uint64_t tNow)
{	//calculate a download rating for this transfer / user
	if ( tNow > m_tRatingTime + 15000ull * 1000000ull ) //Recalculate rating every 15 seconds
	{
		QWORD nDownloaded = Downloads.GetAmountDownloadedFrom( &(m_pHost.sin_addr) );
		m_tRatingTime = tNow;
		if ( nDownloaded > 128 * 1024)	//They have uploaded to us. (Transfers < 128k are ignored)
		{
			if ( nDownloaded > m_nUploaded ) //If they have sent more to us than we have to them
				m_nUserRating = urCredit;			//They get the highest rating
			else
				m_nUserRating = urSharing;			//Otherwise, #2. (still known sharer)
		}
		else							//They have not uploaded to us.
		{
			if ( m_nUploaded < 4*1024*1024 ) //If they have not gotten at least 4MB
				m_nUserRating = urNew;			//They are a new user- give uncertain rating
			else
				m_nUserRating = urNotSharing;	//Else, probably not uploading to us.
		}
	}

	//ToDo: Maybe add a 'remote client' class to retain transfer stats for an hour or so?
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer hash utilities

void CUploadTransfer::ClearHashes()
{
	m_oFile.m_oSHA1.clear();
	m_oFile.m_oTiger.clear();
	m_oFile.m_oED2K.clear();
	m_oFile.m_oBTH.clear();
	m_oFile.m_oMD5.clear();
}

BOOL CUploadTransfer::HashesFromURN(const wchar_t* pszURN)
{
	if ( !m_oFile.m_oSHA1 ) m_oFile.m_oSHA1.fromUrn( pszURN );
	if ( !m_oFile.m_oTiger ) m_oFile.m_oTiger.fromUrn( pszURN );
	if ( !m_oFile.m_oED2K ) m_oFile.m_oED2K.fromUrn( pszURN );
	if ( !m_oFile.m_oMD5 ) m_oFile.m_oMD5.fromUrn( pszURN );
	if ( !m_oFile.m_oBTH ) m_oFile.m_oBTH.fromUrn( pszURN );
	if ( !m_oFile.m_oBTH ) m_oFile.m_oBTH.fromUrn< Hashes::base16Encoding >( pszURN );
	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer request utilities

void CUploadTransfer::ClearRequest()
{
	m_oFile.m_sName.clear();
	m_oFile.m_sPath.clear();
	m_sFileTags.clear();

	m_nFileBase		= 0;
	m_oFile.m_nSize			= 0;
	m_bFilePartial	= FALSE;

	m_nOffset		= SIZE_UNKNOWN;
	m_nLength		= SIZE_UNKNOWN;
	m_nPosition		= 0;
	m_nRequests ++;

	ClearHashes();
	ClearHeaders();
}

BOOL CUploadTransfer::RequestComplete(const CLibraryFile* pFile)
{
	assert( pFile != NULL );

	// Check all hashes except m_oFile.m_oBTH
	if ( validAndUnequal( m_oFile.m_oSHA1, pFile->m_oSHA1 ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oTiger, pFile->m_oTiger ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oED2K, pFile->m_oED2K ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oMD5, pFile->m_oMD5 ) ) return FALSE;

	m_oFile.m_sName	= pFile->m_sName;
	m_oFile.m_sPath	= pFile->GetPath();
	m_nFileBase	= pFile->GetBase();
	m_oFile.m_nSize	= pFile->GetSize();
	m_sFileTags	= pFile->m_sShareTags;
	m_bFilePartial = FALSE;

	m_oFile.m_oSHA1 = pFile->m_oSHA1;
	m_oFile.m_oTiger = pFile->m_oTiger;
	m_oFile.m_oED2K = pFile->m_oED2K;
	m_oFile.m_oBTH = pFile->m_oBTH;
	m_oFile.m_oMD5 = pFile->m_oMD5;

	return TRUE;
}

BOOL CUploadTransfer::RequestPartial(CDownload* pDownload)
{
	assert( pDownload != NULL );

	// Check all hashes except m_oFile.m_oBTH
	if ( validAndUnequal( m_oFile.m_oSHA1, pDownload->m_oSHA1 ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oTiger, pDownload->m_oTiger ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oED2K, pDownload->m_oED2K ) ) return FALSE;
	if ( validAndUnequal( m_oFile.m_oMD5, pDownload->m_oMD5 ) ) return FALSE;

	m_oFile.m_sName	= pDownload->m_sName;
    m_oFile.m_sPath = pDownload->GetPath( 0 );
	m_nFileBase	= 0;
	m_oFile.m_nSize	= pDownload->m_nSize;
	m_sFileTags.clear();
	m_bFilePartial = TRUE;

	// Try to get existing file object from download
	CFragmentedFile* pFile = pDownload->GetFile();
	if ( ! pFile )
		return FALSE;

	AttachFile( pFile );

	if ( m_oFile.m_oSHA1 && !pDownload->m_oSHA1 )
	{
		pDownload->m_oSHA1 = m_oFile.m_oSHA1;
	}
	else
	{
		m_oFile.m_oSHA1 = pDownload->m_oSHA1;
	}

	if ( m_oFile.m_oTiger && ! pDownload->m_oTiger )
	{
		pDownload->m_oTiger = m_oFile.m_oTiger;
	}
	else
	{
		m_oFile.m_oTiger = pDownload->m_oTiger;
	}

	if ( m_oFile.m_oED2K && ! pDownload->m_oED2K )
	{
		pDownload->m_oED2K = m_oFile.m_oED2K;
	}
	else
	{
		m_oFile.m_oED2K = pDownload->m_oED2K;
	}

	if ( m_oFile.m_oBTH && ! pDownload->m_oBTH )
	{
		pDownload->m_oBTH = m_oFile.m_oBTH;
	}
	else
	{
		m_oFile.m_oBTH = pDownload->m_oBTH;
	}

	if ( m_oFile.m_oMD5 && ! pDownload->m_oMD5 )
	{
		pDownload->m_oMD5 = m_oFile.m_oMD5;
	}
	else
	{
		m_oFile.m_oMD5 = pDownload->m_oMD5;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadTransfer file utilities

void CUploadTransfer::StartSending(int32_t nState)
{
	m_nState	= nState;
	m_nPosition	= 0;
	m_tContent	= m_mOutput.tLast = uv_hrtime();
	OnWrite();
}

void CUploadTransfer::AllocateBaseFile()
{
	m_pBaseFile = UploadFiles.GetFile( this );
}

BOOL CUploadTransfer::IsFileOpen() const
{
	return m_pFile && m_pFile->IsOpen();
}

BOOL CUploadTransfer::OpenFile()
{
	if ( IsFileOpen() )
		return TRUE;

	CFragmentedFile* pFile = new CFragmentedFile;
	if ( pFile && pFile->Open( &m_oFile, FALSE ) )
	{
		AttachFile( pFile );
		return TRUE;
	}
	pFile->Release();

	wprintf( L"Can't open \"%s\" to upload to host %s due to disk or file error.\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );

	return FALSE;
}

void CUploadTransfer::CloseFile()
{
	if ( m_pFile )
	{
		CFragmentedFile* pOld = m_pFile;
		m_pFile = NULL;
		pOld->Release();
	}
}

BOOL CUploadTransfer::WriteFile(QWORD nOffset, LPCVOID pData, QWORD nLength, QWORD* pnWritten)
{
	if ( ! IsFileOpen() )
		return FALSE;

	return m_pFile->Write( nOffset, pData, nLength, pnWritten);
}

BOOL CUploadTransfer::ReadFile(QWORD nOffset, LPVOID pData, QWORD nLength, QWORD* pnRead)
{
	if ( ! IsFileOpen() )
		return FALSE;

	return m_pFile->Read( nOffset, pData, nLength, pnRead );
}

void CUploadTransfer::AttachFile(CFragmentedFile* pFile)
{
	if ( pFile && m_pFile == pFile )
	{
		m_pFile = NULL;
		pFile->Release();
	}
	else
	{
		CFragmentedFile* pOld = m_pFile;
		m_pFile = pFile;
		if ( pOld ) pOld->Release();
	}
}
