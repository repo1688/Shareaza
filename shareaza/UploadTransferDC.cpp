#include "StdAfx.h"
#include "Shareaza.h"
#include "DCClient.h"
#include "Library.h"
#include "SharedFolder.h"
#include "LibraryFolders.h"
#include "UploadTransfer.h"
#include "UploadTransferDC.h"
#include "Settings.h"
#include "Transfers.h"
#include "Uploads.h"
#include "UploadFile.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "XML.h"

#define FILE_NOT_AVAILABLE	L"$Error File Not Available|"
#define UPLOAD_BUSY			L"$MaxedOut|"
#define UPLOAD_QUEUE		L"$MaxedOut {}|"


CUploadTransferDC::CUploadTransferDC(CDCClient* pClient)
	: CUploadTransfer	( PROTOCOL_DC )
	, m_pClient			( pClient )
	, m_tRankingCheck	( 0 )
	, m_bGet			( FALSE )
{
	assert( pClient != NULL );

	m_pServer = pClient->m_pServer;
	m_sRemoteNick = pClient->m_sRemoteNick;
}

CUploadTransferDC::~CUploadTransferDC()
{
	assert( m_pClient == NULL );
}

BOOL CUploadTransferDC::IsIdle() const
{
	return ( m_nState < upsUploading );
}

void CUploadTransferDC::Close(UINT nError)
{
	if ( CDCClient* pClient = m_pClient )
	{
		m_pClient = NULL;

		pClient->OnUploadClose();
	}

	Cleanup();

	CUploadTransfer::Close( nError );
}

void CUploadTransferDC::Cleanup(BOOL bDequeue)
{
	if ( bDequeue )
		UploadQueues.Dequeue( this );

	if ( m_nState == upsUploading )
	{
		if ( m_pBaseFile && m_nLength != SIZE_UNKNOWN )
			m_pBaseFile->AddFragment( m_nOffset, m_nPosition );

		CloseFile();
	}

	ClearRequest();

	m_pBaseFile	= NULL;

	m_nState = upsReady;
}

uint32_t CUploadTransferDC::GetMeasuredSpeed()
{
	if ( m_pClient == NULL )
		return 0;

	m_pClient->MeasureOut();

	return m_pClient->m_mOutput.nMeasure;
}

void CUploadTransferDC::OnDropped()
{
	if ( m_nState == upsQueued )
	{
		wprintf( L"Upload connection to %s was lost, preserving queue position.\n", m_sAddress.c_str() );
	}
	else
	{
		Close( IDS_UPLOAD_DROPPED );
	}
}

BOOL CUploadTransferDC::OnRun()
{
	if ( ! CUploadTransfer::OnRun() )
		return FALSE;

	uint64_t tNow = uv_hrtime();

	switch ( m_nState )
	{
	case upsReady:
	case upsRequest:
		if ( tNow > m_tRequest + (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			Close( IDS_UPLOAD_REQUEST_TIMEOUT );
			return FALSE;
		}
		break;

	case upsQueued:
		if ( tNow > m_tRequest + (uint64_t)Settings.DC.DequeueTime * 1000000ull )
		{
			Close( IDS_UPLOAD_QUEUE_TIMEOUT );
			return FALSE;
		}
		else if ( tNow > m_tRankingCheck + 5ull * 1000000ull ) // Re-check every 5 seconds
		{
			return CheckRanking();
		}
		break;

	case upsUploading:
	case upsResponse:
	case upsBrowse:
	case upsTigerTree:
		if ( tNow > m_mOutput.tLast + (uint64_t)Settings.Connection.TimeoutTraffic * 1000000ull )
		{
			Close( IDS_UPLOAD_TRAFFIC_TIMEOUT );
			return FALSE;
		}
		break;

	default:
		;
	}

	return TRUE;
}

BOOL CUploadTransferDC::OnWrite()
{
	ASSUME_LOCK( Transfers.m_pSection );
	assert( m_pClient );

	m_mOutput.tLast = m_pClient->m_mOutput.tLast;

	if ( m_pClient->GetOutputLength() != 0 )
		// There is data in output buffer
		return TRUE;

	if ( m_nState == upsUploading )
	{
		assert( m_nLength != SIZE_UNKNOWN );

		// No file data left to transfer
		if ( m_nPosition >= m_nLength )
		{
			// File completed

			Uploads.SetStable( GetAverageSpeed() );

			m_nState = upsRequest;
			m_tRequest = uv_hrtime();

			m_pBaseFile->AddFragment( m_nOffset, m_nLength );

			wprintf( L"Finished uploading part of \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );
		}
		else
		{
			// Reading next data chunk of file
			QWORD nToRead = std::min( m_nLength - m_nPosition, 1024000ull ); // 1000 KB
			QWORD nRead = 0;
			std::unique_ptr< uint8_t[] > pBuffer( new uint8_t[ (size_t)nToRead ] );
			if ( ! ReadFile( m_nFileBase + m_nOffset + m_nPosition,
				pBuffer.get(), nToRead, &nRead ) || nToRead != nRead )
			{
				// File error
				return FALSE;
			}
			m_pClient->Write( pBuffer.get(), (uint32_t)nRead );

			m_nPosition += nRead;
			m_nUploaded += nRead;

		}
	}
	else if ( m_nState >= upsResponse )
	{
		// Current transfer completed
		m_nState	= ( m_nState == upsPreQueue ) ? upsQueued : upsRequest;
		m_tRequest	= uv_hrtime();
	}

	return TRUE;
}

BOOL CUploadTransferDC::OnUpload(const std::string& strType, const std::string& strFilename, QWORD nOffset, QWORD nLength, const std::string& strOptions)
{
	assert( m_pClient );

	if ( m_nState >= upsUploading )
	{
		// Drop unsent data
		CLockedBuffer pOutput( m_pClient->GetOutput() );
		pOutput->Clear();

		m_nState = upsRequest;
	}

	ClearRequest();

	m_sUserAgent = m_pClient->GetUserAgent();
	m_pHost = m_pClient->m_pHost;
	m_sAddress = m_pClient->m_sAddress;
	// GeoIP removed: no country update

	m_pClient->m_mInput.pLimit	= &Settings.Bandwidth.Request;
	m_pClient->m_mOutput.pLimit = &m_nBandwidth;

	m_tRequest = uv_hrtime();

	BOOL bZip = ( strOptions.find("ZL1") != std::string::npos );

	if ( strType == "tthl" )
	{
		m_bGet = FALSE;

		if ( strFilename.substr( 0, 4 ) == "TTH/" )
		{
			Hashes::TigerHash oTiger;
			if ( oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
			{
				CRazaSingleLock oLock( &Library.m_pSection );
				if ( oLock.Lock( 1000 ) )
				{
					if ( CLibraryFile* pFile = LibraryMaps.LookupFileByTiger( oTiger, TRUE, TRUE ) )
					{
						if ( RequestTigerTree( pFile, nOffset, nLength ) )
							return TRUE;
					}
				}
			}
		}
	}
	else if ( strType == "file" || strType =="get" )
	{
		m_bGet = ( strType == "get" );

		if ( strFilename == "files.xml" || strFilename == "files.xml.bz2" )
		{
			if ( RequestFileList( TRUE, bZip, strFilename, nOffset, nLength ) )
				return TRUE;
		}
		else if ( strFilename.substr( 0, 4 ) == "TTH/" )
		{
			Hashes::TigerHash oTiger;
			if ( oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
			{
				CRazaSingleLock oLock( &Library.m_pSection );
				if ( oLock.Lock( 1000 ) )
				{
					if ( CLibraryFile* pFile = LibraryMaps.LookupFileByTiger( oTiger, TRUE, TRUE ) )
					{
						if ( RequestFile( pFile, nOffset, nLength ) )
							return TRUE;
					}
				}
			}
		}
	}
	else if ( strType == "list" )
	{
		m_bGet = FALSE;

		if ( RequestFileList( FALSE, bZip, strFilename, nOffset, nLength ) )
			return TRUE;
	}
	else if ( strType == "send" )
	{
		if ( m_bGet )
		{
			if ( m_pXML.GetCount() )
			{
				// Send cached file list
				m_bGet = FALSE;

				StartSending( upsBrowse );

				m_pClient->Write( &m_pXML );

				m_pXML.Clear();

				return TRUE;
			}
			else
			{
				// Send already requested file
				if ( SendFile() )
					return TRUE;
			}
		}
		// else $Send without $Get
	}
	else
	{
		// Invalid request type
		return FALSE;
	}

	wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), AnsiDecode(strFilename.c_str()).c_str() );

	m_pClient->SendCommand( FILE_NOT_AVAILABLE );

	return TRUE;
}

BOOL CUploadTransferDC::CheckRanking()
{
	assert( m_nState == upsQueued );

	m_tRankingCheck = uv_hrtime();

	int32_t nPosition = UploadQueues.GetPosition( this, TRUE );
	if ( nPosition < 0 )
	{
		// Invalid queue position, or queue deleted
		Close( IDS_UPLOAD_DROPPED );
		return FALSE;
	}
	else if ( nPosition == 0 )
	{
		// Ready to send
		m_tRankingCheck += 60ull * 1000000ull;

		if ( m_pClient->IsOnline() )
			return SendFile();
		else
			return m_pClient->Connect();
	}

	// Continue waiting in queue
	return TRUE;
}

BOOL CUploadTransferDC::RequestFile(CLibraryFile* pFile, QWORD nOffset, QWORD nLength)
{
	m_pXML.Clear();

	if ( ! RequestComplete( pFile ) )
	{
		assert( FALSE );
		return FALSE;
	}

	if ( ! UploadQueues.CanUpload( PROTOCOL_DC, pFile, FALSE ) )
	{
		wprintf( L"Upload host %s requested unknown or unavailable object \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );

		m_pClient->SendCommand( FILE_NOT_AVAILABLE );

		return TRUE;
	}

	m_nOffset = nOffset;
	if ( m_nOffset >= m_nSize )
		m_nLength = SIZE_UNKNOWN;
	else
		m_nLength = std::min( ( ( nLength == SIZE_UNKNOWN ) ? m_nSize : nLength ), m_nSize - m_nOffset );
	m_nPosition = 0;

	if ( m_nLength > m_nSize || m_nOffset + m_nLength > m_nSize )
	{
		wprintf( L"Upload host %s requested an unsatisfiable range of file \"%s\".\n", m_sAddress.c_str(), m_sName.c_str() );

		m_pClient->SendCommand( FILE_NOT_AVAILABLE );	

		return TRUE;
	}

	AllocateBaseFile();

	if ( m_bStopTransfer )
	{
		m_tRotateTime = 0;
		m_bStopTransfer	= FALSE;

		CUploadQueue* pQueue = m_pQueue;
		if ( pQueue )
			pQueue->Dequeue( this );
	}

	int32_t nPosition = UploadQueues.GetPosition( this, TRUE );
	if ( nPosition < 0 && UploadQueues.Enqueue( this ) )
	{
		nPosition = UploadQueues.GetPosition( this, TRUE );
	}

	if ( nPosition == 0 )
	{
		// Ready to send
		if ( m_bGet)
			// Wait for $Send
			return TRUE;
		else
			return SendFile();
	}
	else if ( nPosition > 0 )
	{
		// Queued
		wprintf( L"Too busy to upload \"%s\" to %s, queued at #%i of %i (\"%s\").\n", m_sName.c_str(), m_sAddress.c_str(), nPosition, m_pQueue->GetQueuedCount(), m_pQueue->m_sName.c_str() );

		std::wstring strQueued;
		strQueued = std::format( UPLOAD_QUEUE, nPosition );

		m_pClient->SendCommand( strQueued );

		StartSending( upsPreQueue );

		m_tRankingCheck = uv_hrtime();

		return TRUE;
	}
	else
	{
		// Unable to queue anywhere
		UploadQueues.Dequeue( this );
		assert( m_pQueue == NULL );

		wprintf( L"Refusing upload of \"%s\" to %s (%s), all matching queues are full.\n", m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );

		m_pClient->SendCommand( UPLOAD_BUSY );

		return TRUE;
	}
}

BOOL CUploadTransferDC::SendFile()
{
	if ( ! OpenFile() )
	{
		m_pClient->SendCommand( FILE_NOT_AVAILABLE );

		return FALSE;
	}

	if ( m_bGet )
		m_bGet = FALSE;
	else
	{
		std::wstring sAnswer;
		sAnswer = std::format( L"$ADCSND file TTH/{} {} {}|", 
			m_oTiger.toString().c_str(),  m_nOffset,  m_nLength  );

		m_pClient->SendCommand( sAnswer );
	}

	StartSending( upsUploading );

	if ( m_pBaseFile->m_nRequests++ == 0 )
	{
		wprintf( L"Uploading file \"%s\" to host %s...\n", m_sName.c_str(), m_sAddress.c_str() );
		
		PostCoreEvent( CORE_NOW_UPLOADING, 0, (uintptr_t)new std::wstring( m_pBaseFile->m_sPath ) );
	}
	
	wprintf( L"Sending upload content range %I64i-%I64i from \"%s\" to host %s (%s).\n", m_nOffset, m_nOffset + m_nLength - 1, m_sName.c_str(), m_sAddress.c_str(), m_sUserAgent.c_str() );

	return TRUE;
}

BOOL CUploadTransferDC::RequestTigerTree(CLibraryFile* pFile, QWORD nOffset, QWORD nLength)
{
	m_pXML.Clear();

	if ( ! RequestComplete( pFile ) )
	{
		assert( FALSE );
		return FALSE;
	}

	wprintf( L"Uploading tiger-tree data for \"%s\" to %s.\n", m_sName.c_str(), m_sAddress.c_str() );

	std::unique_ptr< const CTigerTree > pTigerTree( pFile->GetTigerTree() );
	if ( ! pTigerTree )
	{
		return FALSE;
	}

	uint8_t* pSerialTree = NULL;
	uint32_t nSerialTree = 0;
	if ( ! pTigerTree->ToBytesLevel1( &pSerialTree, &nSerialTree ) )
	{
		return FALSE;
	}

	if ( nOffset >= nSerialTree )
		nLength = SIZE_UNKNOWN;
	else
		nLength = std::min( ( ( nLength == SIZE_UNKNOWN ) ? nSerialTree : nLength ), nSerialTree - nOffset );

	if ( nLength > nSerialTree || nOffset + nLength > nSerialTree )
	{
		GlobalFree( pSerialTree );
		return FALSE;
	}

	std::wstring sAnswer;
	sAnswer = std::format( L"$ADCSND tthl TTH/{} {} {}|", 
		m_oTiger.toString().c_str(),  nOffset,  nLength  );

	m_pClient->SendCommand( sAnswer );
	
	m_pClient->Write( pSerialTree + nOffset, (size_t)nLength );

	// Start uploading
	m_nOffset = nOffset;
	m_nLength = nLength;
	m_nPosition = 0;

	StartSending( upsTigerTree );

	GlobalFree( pSerialTree );

	return TRUE;
}

BOOL CUploadTransferDC::RequestFileList(BOOL bFile, BOOL bZip, const std::string& strFilename, QWORD nOffset, QWORD nLength)
{
	m_pXML.Clear();

	wprintf( L"Upload host %s (%s) sent a browse user request, responding...\n", m_sAddress.c_str(), m_sUserAgent.c_str() );

	BOOL bBZip = bFile && ( strFilename == "files.xml.bz2" );
	m_sName = ( bFile ? std::wstring( L"/" ) : AnsiDecode(strFilename.c_str()).c_str() );

	// Create library file list
	std::unique_ptr< CXMLElement > pXML( LibraryFolders.CreateXML( m_sName.c_str(), TRUE, xmlDC ) );
	if ( ! pXML )
		// Out of memory
		return FALSE;

	m_pXML.Print( pXML->ToString( TRUE, TRUE, TRUE, TRI_TRUE ), CP_UTF8 );

	// TODO: Implement partial request of file list
	nOffset = 0;
	nLength = m_pXML.m_nLength;

	if ( bBZip )
	{
		// BZip it
		if ( ! RazaCompression::BZip( m_pXML ) )
			// Out of memory
			return FALSE;

		bZip = FALSE;
		nLength = m_pXML.m_nLength;
	}

	if ( bZip )
	{
		// Zip it
		if ( ! RazaCompression::Deflate( m_pXML ) )
			// Out of memory
			return FALSE;
	}

	m_nOffset = nOffset;
	m_nLength = m_pXML.m_nLength;
	m_nPosition = 0;

	if ( m_bGet )
	{
		std::wstring sAnswer;
		sAnswer = std::format( L"$FileLength {}|",  nLength  );

		m_pClient->SendCommand( sAnswer );

		return TRUE;
	}

	std::wstring sAnswer;
	sAnswer = std::format( L"$ADCSND {} {} {} {}{}|", 
		( bFile ? L"file" : L"list" ),  AnsiDecode(strFilename.c_str()).c_str(), 
		nOffset,  nLength,  ( bZip ? L" ZL1" : L"")  );

	m_pClient->SendCommand( sAnswer );

	StartSending( upsBrowse );

	m_pClient->Write( &m_pXML );

	m_pXML.Clear();

	return TRUE;
}
