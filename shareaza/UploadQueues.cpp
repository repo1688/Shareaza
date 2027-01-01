#include "StdAfx.h"
#include "XML.h"
#include "Shareaza.h"
#include "Settings.h"
#include "UploadQueues.h"
#include "UploadQueue.h"
#include "UploadTransfer.h"
#include "SharedFile.h"
#include "Download.h"
#include "Network.h"
#include <tinyxml2.h>
#include "ValueConv.h"

CUploadQueues UploadQueues;

//////////////////////////////////////////////////////////////////////
// CUploadQueues construction

CUploadQueues::CUploadQueues()
	: m_pTorrentQueue	( new CUploadQueue() )
	, m_pHistoryQueue	( new CUploadQueue() )
	, m_bDonkeyLimited	( FALSE )
{
	m_pHistoryQueue->m_bExpanded = FALSE;
}

CUploadQueues::~CUploadQueues()
{
	Clear();
	delete m_pHistoryQueue;
	delete m_pTorrentQueue;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues enqueue and dequeue

BOOL CUploadQueues::Enqueue(CUploadTransfer* pUpload, BOOL bForce)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( pUpload != NULL );

	Dequeue( pUpload );

	assert( pUpload->m_pQueue == NULL );

	if ( pUpload->m_oFile.m_nSize == 0 ) return FALSE;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadQueue* pQueue = *it++;

		if ( pQueue->CanAccept(	pUpload->m_nProtocol,
								pUpload->m_oFile.m_sName.c_str(),
								pUpload->m_oFile.m_nSize,
								( pUpload->m_bFilePartial ? CUploadQueue::ulqPartial : CUploadQueue::ulqLibrary ),
								pUpload->m_sFileTags.c_str() ) )
		{
			if ( pQueue->Enqueue( pUpload, bForce, bForce ) ) return TRUE;
		}
	}

	return FALSE;
}

BOOL CUploadQueues::Dequeue(CUploadTransfer* pUpload)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( pUpload != NULL );

	if ( Check( pUpload->m_pQueue ) )
	{
		return pUpload->m_pQueue->Dequeue( pUpload );
	}
	else
	{
		pUpload->m_pQueue = NULL;
		return FALSE;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues position lookup and optional start

int32_t CUploadQueues::GetPosition(CUploadTransfer* pUpload, BOOL bStart)
{
	assert( pUpload != NULL );

	std::unique_lock< decltype(Network.m_pSection) > oLock1( Network.m_pSection, std::defer_lock );
	if ( oLock1.try_lock_for( std::chrono::milliseconds(250) ) )
	{
		std::unique_lock< decltype(m_pSection) > oLock2( m_pSection, std::defer_lock );
		if ( oLock2.try_lock_for( std::chrono::milliseconds(250) ) )
		{
			if ( Check( pUpload->m_pQueue ) )
			{
				return pUpload->m_pQueue->GetPosition( pUpload, bStart );
			}
			else
			{
				pUpload->m_pQueue = NULL;
			}
		}
	}

	return -1;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues position stealing

BOOL CUploadQueues::StealPosition(CUploadTransfer* pTarget, CUploadTransfer* pSource)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	assert( pTarget != NULL );
	assert( pSource != NULL );

	Dequeue( pTarget );

	if ( ! Check( pSource->m_pQueue ) ) return FALSE;

	return pSource->m_pQueue->StealPosition( pTarget, pSource );
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues create and delete queues

CUploadQueue* CUploadQueues::Create(const wchar_t* pszName, BOOL bTop)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	CUploadQueue* pQueue = new CUploadQueue();
	if ( pszName != NULL ) pQueue->m_sName = pszName;
	pQueue->m_bEnable = ! bTop;

	if ( bTop )
		m_pList.push_front( pQueue );
	else
		m_pList.push_back( pQueue );

	return pQueue;
}

void CUploadQueues::Delete(CUploadQueue* pQueue)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	if ( ! Check( pQueue ) )
		return;

	if ( auto it = std::find( m_pList.begin(), m_pList.end(), pQueue ); it != m_pList.end() )
		m_pList.erase( it );

	delete pQueue;
}

BOOL CUploadQueues::Reorder(CUploadQueue* pQueue, CUploadQueue* pBefore)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	auto it1 = std::find( m_pList.begin(), m_pList.end(), pQueue );
	if ( it1 == m_pList.end() ) return FALSE;

	if ( pBefore != NULL )
	{
		auto it2 = std::find( m_pList.begin(), m_pList.end(), pBefore );
		if ( it2 == m_pList.end() || it1 == it2 ) return FALSE;
		m_pList.erase( it1 );
		m_pList.insert( it2, pQueue );
	}
	else
	{
		m_pList.erase( it1 );
		m_pList.push_back( pQueue );
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues queue selection

CUploadQueue* CUploadQueues::SelectQueue(PROTOCOLID nProtocol, CLibraryFile const * const pFile)
{
	return SelectQueue( nProtocol, pFile->m_sName.c_str(), pFile->GetSize(), CUploadQueue::ulqLibrary, pFile->m_sShareTags.c_str() );
}

CUploadQueue* CUploadQueues::SelectQueue(PROTOCOLID nProtocol, CDownload const * const pFile)
{
	return SelectQueue( nProtocol, pFile->m_sName.c_str(), pFile->m_nSize, CUploadQueue::ulqPartial );
}

CUploadQueue* CUploadQueues::SelectQueue(PROTOCOLID nProtocol, const wchar_t* pszName, QWORD nSize, uint32_t nFileState, const wchar_t* pszShareTags)
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
	int32_t nIndex = 0;

	for ( CUploadQueue* pQueue : m_pList )
	{
		pQueue->m_nIndex = nIndex;
		if ( pQueue->CanAccept( nProtocol, pszName, nSize, nFileState, pszShareTags ) ) return pQueue;
		++nIndex;
	}

	return NULL;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues counting

BOOL CUploadQueues::IsTransferAvailable()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		if ( (*it++)->GetAvailableBandwidth() > 0 ) return TRUE;
	}

	return FALSE;
}

uint32_t CUploadQueues::GetMinimumDonkeyBandwidth()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	// Check ED2K ratio limiter
	uint32_t nTotal = (uint32_t)std::min( (uint64_t)Settings.Connection.OutSpeed * 128,
		(uint64_t)0xffffffffu );
	uint32_t nLimit = Settings.Bandwidth.Uploads;
	uint32_t nDonkeyPoints = 0;
	uint32_t nTotalPoints = 0;
	uint32_t nBandwidth = 0;

	if ( nLimit == 0 || nLimit > nTotal ) nLimit = nTotal;

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadQueue* pQueue = *it++;

		nTotalPoints += pQueue->m_nBandwidthPoints;

		if ( pQueue->m_nProtocols == 0 || ( pQueue->m_nProtocols & ( 1 << PROTOCOL_ED2K ) ) != 0 )
			nDonkeyPoints += pQueue->m_nBandwidthPoints;
	}

	if ( nTotalPoints < 1 ) nTotalPoints = 1;

	nBandwidth = (uint32_t)std::min( ( (uint64_t)nLimit * nDonkeyPoints ) / nTotalPoints,
		(uint64_t)0xffffffffu );

	return nBandwidth;
}

uint32_t CUploadQueues::GetCurrentDonkeyBandwidth()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	uint32_t nBandwidth = 0;
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadQueue* pQueue = *it++;

		if ( pQueue->m_nProtocols == 0 || ( pQueue->m_nProtocols & ( 1 << PROTOCOL_ED2K ) ) != 0 )
			nBandwidth += pQueue->GetBandwidthLimit( pQueue->m_nMaxTransfers );
	}

	return nBandwidth;
}

BOOL CUploadQueues::CanUpload(PROTOCOLID nProtocol, CLibraryFile const * const pFile, BOOL bCanQueue )
{ 	// Can the specified file be uploaded with the current queue setup?

	// Don't bother with 0 byte files
	if ( pFile->m_nSize == 0 ) return FALSE;

	// Detect Ghosts
	if ( ! pFile->IsAvailable() ) return FALSE;

	// G1 and G2 both use HTTP transfers, Sharaza doesn't consider them different.
	if ( ( nProtocol == PROTOCOL_G1 ) || ( nProtocol == PROTOCOL_G2 ) )
		nProtocol = PROTOCOL_HTTP;

	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	//Check each queue
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		CUploadQueue* pQueue = *it++;

		if ( pQueue->CanAccept(	nProtocol, pFile->m_sName.c_str(), pFile->m_nSize, CUploadQueue::ulqLibrary, pFile->m_sShareTags.c_str() ) )
		{	// If this queue will accept this file
			if ( ! bCanQueue || ! pQueue->IsFull() )
			{	// And we don't care if there is space now, or the queue isn't full)
				return TRUE; // Then this file can be uploaded
			}
		}
	}

	return FALSE;	//This file is not uploadable with the current queue setup
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues clear

void CUploadQueues::Clear()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	for ( auto it = m_pList.begin(); it != m_pList.end(); )
	{
		delete *it++;
	}

	m_pList.clear();
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues load and save

BOOL CUploadQueues::Load()
{
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		m_pTorrentQueue->m_sName = L"Torrent Uploads";
		m_pHistoryQueue->m_sName = L"Completed Uploads";
	}

	std::wstring strFile = Settings.General.UserPath + L"\\Data\\UploadQueues.dat";

	if ( RazaPathFileExists( strFile.c_str() ) )
	{
		tinyxml2::XMLDocument* pDoc = LoadXMLDocument( strFile );
		if ( pDoc != NULL )
		{
			try
			{
				std::lock_guard< decltype(m_pSection) > oLock( m_pSection );
				FromXML( pDoc->RootElement() );
			}
			catch ( const CRazaException& )
			{
			}
			delete pDoc;
		pDoc = NULL;
		}
	}

	if ( GetCount() == 0 ) CreateDefault();

	Validate();

	return TRUE;
}

BOOL CUploadQueues::Save()
{
	std::wstring strTemp = Settings.General.UserPath + L"\\Data\\UploadQueues.tmp";
	std::wstring strFile = Settings.General.UserPath + L"\\Data\\UploadQueues.dat";

	tinyxml2::XMLDocument oDoc;
	oDoc.Clear();
	oDoc.InsertEndChild( oDoc.NewDeclaration( "xml version=\"1.0\" encoding=\"utf-8\"" ) );
	tinyxml2::XMLElement* pRoot = oDoc.NewElement( "uploadQueues" );
	oDoc.InsertEndChild( pRoot );

	try
	{
		std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

		ToXML( pRoot );
	}
	catch ( const CRazaException& )
	{
		{ uv_fs_t oFs116 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs116, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs116 ); } }
		return FALSE;
	}

	if ( ! SaveXMLDocument( oDoc, strTemp ) )
	{
		{ uv_fs_t oFs117 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs117, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs117 ); } }
		return FALSE;
	}

	uv_fs_t oFsM24 = {}; const int nResM24 = uv_fs_rename( nullptr, &oFsM24, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), RazaUtf16ToUtf8( strFile.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFsM24 ); if ( nResM24 != 0 )
	{
		{ uv_fs_t oFs118 = {}; if ( strTemp.c_str() ) { uv_fs_unlink( nullptr, &oFs118, RazaUtf16ToUtf8( strTemp.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs118 ); } }
		return FALSE;
	}

	return TRUE;
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues create default

void CUploadQueues::CreateDefault()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	CUploadQueue* pQueue = NULL;

	Clear();
	std::wstring strQueueName;

#ifdef LAN_MODE
	{
		strQueueName = L"All Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 40;
		pQueue->m_nProtocols		= 0;
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqBoth;
		pQueue->m_nCapacity			= 1000;
		pQueue->m_nMinTransfers		= 4;
		pQueue->m_nMaxTransfers		= 6;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 2*60;
		pQueue->m_bRewardUploaders	= TRUE;
	}
#else // LAN_MODE
	if ( Settings.Connection.OutSpeed > 1200 )  // 1200 Kb/s (Massive connection)
	{
		strQueueName = L"eDonkey Partials";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 40;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 4;
		pQueue->m_nMaxTransfers		= 6;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Partial Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 50;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nMinTransfers		= 4;
		pQueue->m_nMaxTransfers		= 6;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 5*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Small Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMaxSize			= 1 * 1024 * 1024;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRewardUploaders	= FALSE;

		strQueueName = L"Medium Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinSize			= 1  * 1024 * 1024 + 1;
		pQueue->m_nMaxSize			= 10 * 1024 * 1024 - 1;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRewardUploaders	= FALSE;

		strQueueName = L"Large Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinSize			= 10 * 1024 * 1024;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 3;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 60*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
	else if ( Settings.Connection.OutSpeed > 800 )  // 800 Kb/s (Fast Broadband)
	{
		strQueueName = L"eDonkey Partials";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 40;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 3;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Partial Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 50;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nMinTransfers		= 3;
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 5*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Small Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMaxSize			= 1 * 1024 * 1024;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRewardUploaders	= FALSE;

		strQueueName = L"Medium Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinSize			= 1  * 1024 * 1024 + 1;
		pQueue->m_nMaxSize			= 10 * 1024 * 1024 - 1;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRewardUploaders	= FALSE;

		strQueueName = L"Large Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinSize			= 10 * 1024 * 1024;
		pQueue->m_nCapacity			= 10;
		pQueue->m_nMinTransfers		= 3;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 60*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
	else if ( Settings.Connection.OutSpeed > 250 )  // >250 Kb/s (Good Broadband)
	{
		strQueueName = L"eDonkey Partials";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Partial Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 5*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Small Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMaxSize			= 10 * 1024 * 1024;
		pQueue->m_nCapacity			= 8;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRewardUploaders	= FALSE;

		strQueueName = L"Large Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinSize			= 10 * 1024 * 1024;
		pQueue->m_nMinTransfers		= 3;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_nCapacity			= 10;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 60*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
	else if ( Settings.Connection.OutSpeed > 120 )  // >120 Kb/s (Average Broadband)
	{
		strQueueName = L"eDonkey Partials";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nCapacity			= 2000;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 10;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nCapacity			= 1000;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 10*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Partial Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 5*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"All Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 40;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 4;
		pQueue->m_nCapacity			= 10;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 60*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
	else if ( Settings.Connection.OutSpeed > 50 ) // >50 Kb/s (Slow Broadband/ISDN)
	{
		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqBoth;
		pQueue->m_nCapacity			= 500;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 3;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 30*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Partial Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqPartial;
		pQueue->m_nCapacity			= 8;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 3;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 20*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"All Files";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqLibrary;
		pQueue->m_nCapacity			= 8;
		pQueue->m_nMinTransfers		= 2;
		pQueue->m_nMaxTransfers		= 3;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 20*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
	else  // <50 Kb/s (Dial up modem)
	{
		strQueueName = L"eDonkey Core";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 20;
		pQueue->m_nProtocols		= (1<<PROTOCOL_ED2K);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqBoth;
		pQueue->m_nCapacity			= 500;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 2;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 30*60;
		pQueue->m_bRewardUploaders	= TRUE;

		strQueueName = L"Queue";
		pQueue						= Create( strQueueName.c_str() );
		pQueue->m_nBandwidthPoints	= 30;
		pQueue->m_nProtocols		= (1<<PROTOCOL_HTTP);
		pQueue->m_nFileStateFlag	= CUploadQueue::ulqBoth;
		pQueue->m_nCapacity			= 5;
		pQueue->m_nMinTransfers		= 1;
		pQueue->m_nMaxTransfers		= 2;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nRotateTime		= 20*60;
		pQueue->m_bRewardUploaders	= FALSE;
	}
#endif	// LAN_MODE

	Save();
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues validate

void CUploadQueues::Validate()
{
	std::lock_guard< decltype(m_pSection) > oLock( m_pSection );

	bool bED2K_NoPartial =
		SelectQueue( PROTOCOL_ED2K, L"Filename", 1, CUploadQueue::ulqPartial ) == NULL ||
		SelectQueue( PROTOCOL_ED2K, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqPartial ) == NULL;
	bool bED2K_NoLibrary =
		SelectQueue( PROTOCOL_ED2K, L"Filename", 1, CUploadQueue::ulqLibrary ) == NULL ||
		SelectQueue( PROTOCOL_ED2K, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqLibrary ) == NULL;

	bool bHTTP_NoPartial =
		SelectQueue( PROTOCOL_HTTP, L"Filename", 1, CUploadQueue::ulqPartial ) == NULL ||
		SelectQueue( PROTOCOL_HTTP, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqPartial ) == NULL;
	bool bHTTP_NoLibrary =
		SelectQueue( PROTOCOL_HTTP, L"Filename", 1, CUploadQueue::ulqLibrary ) == NULL ||
		SelectQueue( PROTOCOL_HTTP, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqLibrary ) == NULL;

	bool bDC_NoPartial =
		SelectQueue( PROTOCOL_DC, L"Filename", 1, CUploadQueue::ulqPartial ) == NULL ||
		SelectQueue( PROTOCOL_DC, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqPartial ) == NULL;
	bool bDC_NoLibrary =
		SelectQueue( PROTOCOL_DC, L"Filename", 1, CUploadQueue::ulqLibrary ) == NULL ||
		SelectQueue( PROTOCOL_DC, L"Filename", SIZE_UNKNOWN - 1, CUploadQueue::ulqLibrary ) == NULL;

	if ( bED2K_NoPartial || bED2K_NoLibrary )
	{
		CUploadQueue* pQueue		= Create( L"eDonkey Guard" );
		pQueue->m_nProtocols		= ( 1 << PROTOCOL_ED2K );
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nFileStateFlag	= ( bED2K_NoPartial && bED2K_NoLibrary ) ?
			CUploadQueue::ulqBoth :
			( bED2K_NoPartial ? CUploadQueue::ulqPartial : CUploadQueue::ulqLibrary );

		if ( Settings.Connection.OutSpeed > 100 )
		{
			pQueue->m_nMinTransfers		= 2;
			pQueue->m_nBandwidthPoints	= 30;
			pQueue->m_nCapacity			= 2000;
			pQueue->m_nRotateTime		= 10*60;
			pQueue->m_bRewardUploaders	= TRUE;
		}
		else
		{
			pQueue->m_nMinTransfers		= 1;
			pQueue->m_nBandwidthPoints	= 20;
			pQueue->m_nCapacity			= 500;
			pQueue->m_nRotateTime		= 30*60;
			pQueue->m_bRewardUploaders	= TRUE;
		}
	}

	if ( bHTTP_NoPartial || bHTTP_NoLibrary )
	{
		CUploadQueue* pQueue		= Create( L"HTTP Guard" );
		pQueue->m_nProtocols		= ( 1 << PROTOCOL_HTTP);
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nFileStateFlag	= ( bHTTP_NoPartial && bHTTP_NoLibrary ) ?
			CUploadQueue::ulqBoth :
			( bHTTP_NoPartial ? CUploadQueue::ulqPartial : CUploadQueue::ulqLibrary );

		if ( Settings.Connection.OutSpeed > 100 )
		{
			pQueue->m_nMinTransfers		= 2;
			pQueue->m_nBandwidthPoints	= 30;
			pQueue->m_nCapacity			= 10;
			pQueue->m_nRotateTime		= 10*60;
		}
		else
		{
			pQueue->m_nMinTransfers		= 1;
			pQueue->m_nBandwidthPoints	= 20;
			pQueue->m_nCapacity			= 5;
			pQueue->m_nRotateTime		= 30*60;
		}
	}

	if ( bDC_NoPartial || bDC_NoLibrary )
	{
		CUploadQueue* pQueue		= Create( L"DC++ Guard" );
		pQueue->m_nProtocols		= ( 1 << PROTOCOL_DC );
		pQueue->m_nMaxTransfers		= 5;
		pQueue->m_bRotate			= TRUE;
		pQueue->m_nFileStateFlag	= ( bDC_NoPartial && bDC_NoLibrary ) ?
			CUploadQueue::ulqBoth :
			( bDC_NoPartial ? CUploadQueue::ulqPartial : CUploadQueue::ulqLibrary );

		if ( Settings.Connection.OutSpeed > 100 )
		{
			pQueue->m_nMinTransfers		= 2;
			pQueue->m_nBandwidthPoints	= 30;
			pQueue->m_nCapacity			= 10;
			pQueue->m_nRotateTime		= 10*60;
		}
		else
		{
			pQueue->m_nMinTransfers		= 1;
			pQueue->m_nBandwidthPoints	= 20;
			pQueue->m_nCapacity			= 5;
			pQueue->m_nRotateTime		= 30*60;
		}
	}

	if ( GetMinimumDonkeyBandwidth() < 10240 )
	{
		m_bDonkeyLimited = TRUE;
	}
	else
	{
		m_bDonkeyLimited = FALSE;
	}
}

//////////////////////////////////////////////////////////////////////
// CUploadQueues XML persistence

void CUploadQueues::ToXML(tinyxml2::XMLElement* pNode)
{
	for ( auto it = m_pList.begin(); it != m_pList.end(); )
		(*it++)->ToXML( (pNode)->InsertNewChildElement( "queue" ) );
}

bool CUploadQueues::FromXML(const tinyxml2::XMLElement* pNode)
{
	if ( pNode == NULL || strcmp( pNode->Name(), "uploadQueues" ) != 0 )
		return false;
	Clear();

	for ( const tinyxml2::XMLElement* pQueueElem = pNode->FirstChildElement( "queue" ) ;
		pQueueElem != NULL ; pQueueElem = pQueueElem->NextSiblingElement( "queue" ) )
	{
		CUploadQueue* pQueue = Create();
		if ( pQueue != NULL )
			pQueue->FromXML( pQueueElem );
	}

	return true;
}
