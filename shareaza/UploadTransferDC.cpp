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
	, m_bGet			( false )
{
	assert( pClient != nullptr );

	m_pServer = pClient->m_pServer;
	m_sRemoteNick = pClient->m_sRemoteNick;
}

CUploadTransferDC::~CUploadTransferDC()
{
	assert( m_pClient == nullptr );
}

bool CUploadTransferDC::IsIdle() const
{
	return ( m_nState < upsUploading );
}

void CUploadTransferDC::Close(const wchar_t* pszReason)
{
	if ( CDCClient* pClient = m_pClient )
	{
		m_pClient = nullptr;

		pClient->OnUploadClose();
	}

	Cleanup();

	CUploadTransfer::Close( pszReason );
}

void CUploadTransferDC::Cleanup(bool bDequeue)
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

	m_pBaseFile	= nullptr;

	m_nState = upsReady;
}

uint32_t CUploadTransferDC::GetMeasuredSpeed()
{
	if ( m_pClient == nullptr )
		return 0;

	m_pClient->MeasureOut();

	return m_pClient->m_mOutput.nMeasure;
}

void CUploadTransferDC::OnDropped()
{
	if ( m_nState == upsQueued )
	{
	}
	else
	{
		Close( L"Upload connection to %s was closed." );
	}
}

bool CUploadTransferDC::OnRun()
{
	if ( ! CUploadTransfer::OnRun() )
		return false;

	uint64_t tNow = uv_hrtime();

	switch ( m_nState )
	{
	case upsReady:
	case upsRequest:
		if ( tNow > m_tRequest + (uint64_t)Settings.Connection.TimeoutHandshake * 1000000ull )
		{
			Close( L"Timed out waiting for request from upload host %s." );
			return false;
		}
		break;

	case upsQueued:
		if ( tNow > m_tRequest + (uint64_t)Settings.DC.DequeueTime * 1000000ull )
		{
			Close( L"Offline queued upload host %s expired, removing." );
			return false;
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
			Close( L"Closing upload connection %s due to lack of traffic." );
			return false;
		}
		break;

	default:
		;
	}

	return true;
}

bool CUploadTransferDC::OnWrite()
{
	assert( m_pClient );

	m_mOutput.tLast = m_pClient->m_mOutput.tLast;

	if ( m_pClient->GetOutputLength() != 0 )
		// There is data in output buffer
		return true;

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

		}
		else
		{
			// Reading next data chunk of file
			uint64_t nToRead = std::min< uint64_t >( m_nLength - m_nPosition, 1024000ull ); // 1000 KB
			uint64_t nRead = 0;
			std::vector< uint8_t > pBuffer( (size_t)nToRead );
			if ( ! ReadFile( m_nFileBase + m_nOffset + m_nPosition,
				pBuffer.data(), nToRead, &nRead ) || nToRead != nRead )
			{
				// File error
				return false;
			}
			m_pClient->Write( pBuffer.data(), (uint32_t)nRead );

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

	return true;
}

bool CUploadTransferDC::OnUpload(const std::string& strType, const std::string& strFilename, uint64_t nOffset, uint64_t nLength, const std::string& strOptions)
{
	assert( m_pClient );

	if ( m_nState >= upsUploading )
	{
		// Drop unsent data
		std::lock_guard< std::recursive_mutex > pOutputSectionLock( *m_pClient->OutputSection() );
		CBuffer* pOutput = m_pClient->GetOutput();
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

	bool bZip = ( strOptions.find("ZL1") != std::string::npos );

	if ( strType == "tthl" )
	{
		m_bGet = false;

		if ( strFilename.substr( 0, 4 ) == "TTH/" )
		{
			Hashes::TigerHash oTiger;
			if ( oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
			{
				std::unique_lock< decltype(Library.m_pSection) > oLock( Library.m_pSection, std::defer_lock );
				if ( oLock.try_lock_for( std::chrono::milliseconds(1000) ) )
				{
					if ( CLibraryFile* pFile = LibraryMaps.LookupFileByTiger( oTiger, true, true ) )
					{
						if ( RequestTigerTree( pFile, nOffset, nLength ) )
							return true;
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
			if ( RequestFileList( true, bZip, strFilename, nOffset, nLength ) )
				return true;
		}
		else if ( strFilename.substr( 0, 4 ) == "TTH/" )
		{
			Hashes::TigerHash oTiger;
			if ( oTiger.fromString( AnsiDecode(strFilename.substr( 4 ).c_str()).c_str() ) )
			{
				std::unique_lock< decltype(Library.m_pSection) > oLock( Library.m_pSection, std::defer_lock );
				if ( oLock.try_lock_for( std::chrono::milliseconds(1000) ) )
				{
					if ( CLibraryFile* pFile = LibraryMaps.LookupFileByTiger( oTiger, true, true ) )
					{
						if ( RequestFile( pFile, nOffset, nLength ) )
							return true;
					}
				}
			}
		}
	}
	else if ( strType == "list" )
	{
		m_bGet = false;

		if ( RequestFileList( false, bZip, strFilename, nOffset, nLength ) )
			return true;
	}
	else if ( strType == "send" )
	{
		if ( m_bGet )
		{
			if ( m_pXML.GetCount() )
			{
				// Send cached file list
				m_bGet = false;

				StartSending( upsBrowse );

				m_pClient->Write( &m_pXML );

				m_pXML.Clear();

				return true;
			}
			else
			{
				// Send already requested file
				if ( SendFile() )
					return true;
			}
		}
		// else $Send without $Get
	}
	else
	{
		// Invalid request type
		return false;
	}

	m_pClient->SendCommand( FILE_NOT_AVAILABLE );

	return true;
}

bool CUploadTransferDC::CheckRanking()
{
	assert( m_nState == upsQueued );

	m_tRankingCheck = uv_hrtime();

	int32_t nPosition = UploadQueues.GetPosition( this, true );
	if ( nPosition < 0 )
	{
		// Invalid queue position, or queue deleted
		Close( L"Upload connection to %s was closed." );
		return false;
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
	return true;
}

bool CUploadTransferDC::RequestFile(CLibraryFile* pFile, uint64_t nOffset, uint64_t nLength)
{
	m_pXML.Clear();

	if ( ! RequestComplete( pFile ) )
	{
		assert( false );
		return false;
	}

	if ( ! UploadQueues.CanUpload( PROTOCOL_DC, pFile, false ) )
	{

		m_pClient->SendCommand( FILE_NOT_AVAILABLE );

		return true;
	}

	m_nOffset = nOffset;
	if ( m_nOffset >= m_oFile.m_nSize )
		m_nLength = SIZE_UNKNOWN;
	else
		m_nLength = std::min( ( ( nLength == SIZE_UNKNOWN ) ? m_oFile.m_nSize : nLength ), m_oFile.m_nSize - m_nOffset );
	m_nPosition = 0;

	if ( m_nLength > m_oFile.m_nSize || m_nOffset + m_nLength > m_oFile.m_nSize )
	{

		m_pClient->SendCommand( FILE_NOT_AVAILABLE );	

		return true;
	}

	AllocateBaseFile();

	if ( m_bStopTransfer )
	{
		m_tRotateTime = 0;
		m_bStopTransfer	= false;

		CUploadQueue* pQueue = m_pQueue;
		if ( pQueue )
			pQueue->Dequeue( this );
	}

	int32_t nPosition = UploadQueues.GetPosition( this, true );
	if ( nPosition < 0 && UploadQueues.Enqueue( this ) )
	{
		nPosition = UploadQueues.GetPosition( this, true );
	}

	if ( nPosition == 0 )
	{
		// Ready to send
		if ( m_bGet)
			// Wait for $Send
			return true;
		else
			return SendFile();
	}
	else if ( nPosition > 0 )
	{
		// Queued

		std::wstring strQueued;
		strQueued = std::format( UPLOAD_QUEUE, nPosition );

		m_pClient->SendCommand( strQueued );

		StartSending( upsPreQueue );

		m_tRankingCheck = uv_hrtime();

		return true;
	}
	else
	{
		// Unable to queue anywhere
		UploadQueues.Dequeue( this );
		assert( m_pQueue == nullptr );

		m_pClient->SendCommand( UPLOAD_BUSY );

		return true;
	}
}

bool CUploadTransferDC::SendFile()
{
	if ( ! OpenFile() )
	{
		m_pClient->SendCommand( FILE_NOT_AVAILABLE );

		return false;
	}

	if ( m_bGet )
		m_bGet = false;
	else
	{
		std::wstring sAnswer;
		sAnswer = std::format( L"$ADCSND file TTH/{} {} {}|", 
			m_oFile.m_oTiger.toString().c_str(),  m_nOffset,  m_nLength  );

		m_pClient->SendCommand( sAnswer );
	}

	StartSending( upsUploading );

	if ( m_pBaseFile->m_nRequests++ == 0 )
	{
		wprintf( L"Uploading file \"%s\" to host %s...\n", m_oFile.m_sName.c_str(), m_sAddress.c_str() );
		
		PostCoreEvent( CORE_NOW_UPLOADING, 0, (uintptr_t)new std::wstring( m_pBaseFile->m_sPath ) );
	}
	
	return true;
}

bool CUploadTransferDC::RequestTigerTree(CLibraryFile* pFile, uint64_t nOffset, uint64_t nLength)
{
	m_pXML.Clear();

	if ( ! RequestComplete( pFile ) )
	{
		assert( false );
		return false;
	}

	const CTigerTree* pTigerTree = pFile->GetTigerTree();
	if ( ! pTigerTree )
	{
		return false;
	}

	uint8_t* pSerialTree = nullptr;
	uint32_t nSerialTree = 0;
	if ( ! pTigerTree->ToBytesLevel1( &pSerialTree, &nSerialTree ) )
	{
		delete pTigerTree;
		return false;
	}

	if ( nOffset >= nSerialTree )
		nLength = SIZE_UNKNOWN;
	else
		nLength = std::min( ( ( nLength == SIZE_UNKNOWN ) ? nSerialTree : nLength ), nSerialTree - nOffset );

	if ( nLength > nSerialTree || nOffset + nLength > nSerialTree )
	{
		std::free( pSerialTree );
		delete pTigerTree;
		return false;
	}

	std::wstring sAnswer;
	sAnswer = std::format( L"$ADCSND tthl TTH/{} {} {}|", 
		m_oFile.m_oTiger.toString().c_str(),  nOffset,  nLength  );

	m_pClient->SendCommand( sAnswer );
	
	m_pClient->Write( pSerialTree + nOffset, (size_t)nLength );

	// Start uploading
	m_nOffset = nOffset;
	m_nLength = nLength;
	m_nPosition = 0;

	StartSending( upsTigerTree );

	std::free( pSerialTree );
	delete pTigerTree;

	return true;
}

bool CUploadTransferDC::RequestFileList(bool bFile, bool bZip, const std::string& strFilename, uint64_t nOffset, uint64_t nLength)
{
	m_pXML.Clear();

	bool bBZip = bFile && ( strFilename == "files.xml.bz2" );
	m_oFile.m_sName = ( bFile ? std::wstring( L"/" ) : AnsiDecode(strFilename.c_str()).c_str() );

	// Create library file list
	CXMLElement* pXML = LibraryFolders.CreateXML( m_oFile.m_sName.c_str(), true, xmlDC );
	if ( ! pXML )
		// Out of memory
		return false;

	m_pXML.Print( pXML->ToString( true, true, true, TRI_TRUE ), RazaEncodingUtf8 );
	delete pXML;

	// TODO: Implement partial request of file list
	nOffset = 0;
	nLength = m_pXML.m_nLength;

	if ( bBZip )
	{
		// BZip it
		if ( ! RazaCompression::BZip( m_pXML ) )
			// Out of memory
			return false;

		bZip = false;
		nLength = m_pXML.m_nLength;
	}

	if ( bZip )
	{
		// Zip it
		if ( ! RazaCompression::Deflate( m_pXML ) )
			// Out of memory
			return false;
	}

	m_nOffset = nOffset;
	m_nLength = m_pXML.m_nLength;
	m_nPosition = 0;

	if ( m_bGet )
	{
		std::wstring sAnswer;
		sAnswer = std::format( L"$FileLength {}|",  nLength  );

		m_pClient->SendCommand( sAnswer );

		return true;
	}

	std::wstring sAnswer;
	sAnswer = std::format( L"$ADCSND {} {} {} {}{}|", 
		( bFile ? L"file" : L"list" ),  AnsiDecode(strFilename.c_str()).c_str(), 
		nOffset,  nLength,  ( bZip ? L" ZL1" : L"")  );

	m_pClient->SendCommand( sAnswer );

	StartSending( upsBrowse );

	m_pClient->Write( &m_pXML );

	m_pXML.Clear();

	return true;
}
