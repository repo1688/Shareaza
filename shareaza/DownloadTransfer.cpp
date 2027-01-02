#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Download.h"
#include "Downloads.h"
#include "DownloadSource.h"
#include "DownloadTransfer.h"
#include "FragmentedFile.h"
#include "Network.h"
#include "Buffer.h"
#include "XML.h"
#include "DownloadTransferBT.h"
#include "Transfers.h"

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer construction

CDownloadTransfer::CDownloadTransfer(CDownloadSource* pSource, PROTOCOLID nProtocol)
	: CTransfer			( nProtocol )
	, m_pDlPrev			( nullptr )
	, m_pDlNext			( nullptr )
	, m_nQueuePos		( 0ul )
	, m_nQueueLen		( 0ul )
	, m_nDownloaded		( 0ull )
	, m_bWantBackwards	( false )
	, m_bRecvBackwards	( false )
	, m_pDownload		( pSource->m_pDownload )
	, m_pSource			( pSource )
	, m_tSourceRequest	( 0ul )
{
	m_pDownload->AddTransfer( this );
}

CDownloadTransfer::~CDownloadTransfer()
{
	assert( m_pSource == nullptr );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer close
// bKeepSource parameter:
// TRI_FALSE   - the source will be added to m_pFailedSources in CDownloadWithSources,
//			    removed from the sources and can be distributed in the Source Mesh as X-Nalt
// TRI_TRUE    - keeps the source and will be distributed as X-Alt
// TRI_UNKNOWN - keeps the source and will be dropped after several retries, will be
//            - added to m_pFailedSources when removed

void CDownloadTransfer::Close(TRISTATE bKeepSource, uint32_t nRetryAfter)
{
	if ( bKeepSource == TRI_TRUE )
		SetState( dtsKeepSource );
	else
		SetState( dtsNull );

	CTransfer::Close();

	if ( CDownloadSource* pSource = m_pSource )
	{
		m_pSource = nullptr;

		switch ( bKeepSource )
		{
		case TRI_TRUE:
			if ( pSource->m_bCloseConn && pSource->m_nGnutella )
			{
				pSource->OnResumeClosed();
			}
			else
			{
				pSource->OnFailure( true, nRetryAfter );
			}
			break;

		case TRI_UNKNOWN:
			pSource->OnFailure( false );
			break;

		case TRI_FALSE:
			pSource->Remove( false, true );
			break;
		}
	}

	if ( m_pDownload )
		m_pDownload->RemoveTransfer( this );
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer speed controls

void CDownloadTransfer::Boost()
{
	m_mInput.pLimit = m_mOutput.pLimit = nullptr;
}

uint32_t CDownloadTransfer::GetAverageSpeed()
{
	return m_AverageSpeed( m_pSource->m_nSpeed = GetMeasuredSpeed() );
}

uint32_t CDownloadTransfer::GetMeasuredSpeed()
{
	// Calculate Input
	MeasureIn();

	// Return calculated speed
	return m_mInput.nMeasure;
}

CDownload* CDownloadTransfer::GetDownload() const
{
	assert( Downloads.Check( m_pDownload ) );
	return m_pDownload;
}

CDownloadSource* CDownloadTransfer::GetSource() const
{
	assert( ! m_pSource || GetDownload()->CheckSource( m_pSource ) );
	return m_pSource;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer state

std::wstring CDownloadTransfer::GetStateText(bool bLong)
{
	std::wstring str, strQ, strQueued, strOf;

	switch ( m_nState )
	{
	case dtsConnecting:
		str = L"Connecting";
		break;
	case dtsRequesting:
		str = L"Requesting";
		break;
	case dtsHeaders:
	case dtsFlushing:
		str = L"Response";
		break;
	case dtsDownloading:
		str = L"Downloading";
		break;
	case dtsTiger:
		str = L"TigerTree";
		break;
	case dtsHashset:
		str = L"Hashset";
		break;
	case dtsMetadata:
		str = L"Metadata";
		break;
	case dtsBusy:
		str = L"Busy";
		break;
	case dtsEnqueue:
		str = L"Enqueue";
		break;
	case dtsQueued:
		strQ = L"Q";
		strQueued = L"Queued";
		strOf = L"of";
		if ( ! bLong )
		{
			if ( m_nQueueLen )
				str = std::format( L"{} {} {} {}",
					strQ.c_str(), m_nQueuePos, strOf.c_str(), m_nQueueLen );
			else
				str = std::format( L"{} #{}",
					strQ.c_str(), m_nQueuePos );
		}
		else if ( m_sQueueName.length() )
		{
			if ( m_nQueueLen )
				str = std::format( L"{} {} {} {} {}",
					strQueued.c_str(), m_sQueueName.c_str(), m_nQueuePos, strOf.c_str(), m_nQueueLen );
			else
				str = std::format( L"{} {} #{}",
					strQueued.c_str(), m_sQueueName.c_str(), m_nQueuePos );
		}
		else
		{
			if ( m_nQueueLen )
				str = std::format( L"{} {} {} {}",
					strQueued.c_str(), m_nQueuePos, strOf.c_str(), m_nQueueLen );
			else
				str = std::format( L"{} #{}",
					strQueued.c_str(), m_nQueuePos );
		}
		break;
	default:
		str = L"Unknown";
		break;
	}

	return str;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer run handler

bool CDownloadTransfer::OnRun()
{
	return CTransfer::OnRun();
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer state management

void CDownloadTransfer::SetState(int32_t nState)
{
	if ( m_pSource->m_nSortOrder < ~0u )
	{
		switch (nState)
		{
		case dtsHeaders:
		case dtsRequesting:
		case dtsFlushing:
			m_nState = nState;
			return;
		}
	}

	if ( m_pDownload && m_pDownload->CheckSource( m_pSource ) )
	{
		if ( Settings.Downloads.SortSources )
		{	//Proper sort

			static uint8_t StateSortOrder[14]={ 
				14  //dtsNull
				,13 //dtsKeepSource
				,12 //dtsConnecting
				,10 //dtsRequesting
				,4  //dtsHeaders
				,0  //dtsDownloading
				,4  //dtsFlushing
				,1  //dtsTiger
				,2  //dtsHashset
				,3  //dtsMetadata
				,12 //dtsBusy
				,8  //dtsEnqueue
				,6  //dtsQueued
				,9  //dtsTorrent
			};

			uint32_t nOldSortOrder = m_pSource->m_nSortOrder;

			//Assemble the sort order DWORD
			m_pSource->m_nSortOrder = StateSortOrder[ std::max( std::min( nState, 14 ), 0 ) ];          //Get state sort order

			if ( m_pSource->m_nSortOrder >= 14 )
			{	//Don't bother wasting CPU sorting 'dead' sources- Simply send to bottom.
				m_pDownload->SortSource( m_pSource, false );
				m_pSource->m_nSortOrder = ~0u;
			}
			else
			{
				// All other sources should be properly sorted
				if ( nState == dtsTorrent && m_nProtocol == PROTOCOL_BT )    // Torrent states
				{
					// Choked torrents after queued, requesting = requesting, uninterested near end
					const CDownloadTransferBT* pBT =
						static_cast< const CDownloadTransferBT* >( this );
					if ( ! pBT->m_bInterested )
						m_pSource->m_nSortOrder = 11;
					else if ( pBT->m_bChoked )
						m_pSource->m_nSortOrder = 7;
					else
						m_pSource->m_nSortOrder = 10;
				}
				m_pSource->m_nSortOrder <<=  8;									//Sort by state

				if ( m_nProtocol != PROTOCOL_HTTP && m_nProtocol != PROTOCOL_SSL )
					m_pSource->m_nSortOrder += ( m_nProtocol & 0xFF );
				m_pSource->m_nSortOrder <<=  16;								//Then protocol

				if ( nState == dtsQueued )										//Then queue postion
					m_pSource->m_nSortOrder += std::min( m_nQueuePos, uint32_t( 10000 ) ) & 0xFFFFlu;
				else															// or IP
					m_pSource->m_nSortOrder += ( ( RazaIpv4Octet( m_pSource->m_pAddress, 1 ) << 8 ) |
												 ( RazaIpv4Octet( m_pSource->m_pAddress, 2 )      ) );

				if ( nOldSortOrder != m_pSource->m_nSortOrder )
					//Do the sort
					m_pDownload->SortSource( m_pSource );
			}
		}
		else
		{	//Simple sort.
			if ( nState == dtsDownloading && m_nState != dtsDownloading )
			{	 //Downloading sources go to the top
				m_pDownload->SortSource( m_pSource, true );
			}
			else if ( nState != dtsDownloading && m_nState == dtsDownloading )
			{	//Sources that have stopped downloading go to the bottom.
				m_pDownload->SortSource( m_pSource, false );
			}
		}
	}

	m_nState = nState;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer fragment size management

bool CDownloadTransfer::ChunkifyRequest(uint64_t* pnOffset, uint64_t* pnLength, uint32_t nChunk, bool bVerifyLock) const
{
	assert( pnOffset != nullptr && pnLength != nullptr );

	if ( m_pSource->m_bCloseConn ) return m_bWantBackwards;

	nChunk = std::min( nChunk, Settings.Downloads.ChunkSize );

	if ( bVerifyLock )
	{
		if ( uint32_t nVerify = m_pDownload->GetVerifyLength() )
		{
			nVerify = nVerify * 3 / 2;
			nChunk = std::max( nChunk, nVerify );
		}

		if ( Settings.Downloads.ChunkStrap > 0 && m_nDownloaded == 0 )
		{
			nChunk = Settings.Downloads.ChunkStrap;
		}
	}

	if ( nChunk == 0 || *pnLength <= nChunk ) return m_bWantBackwards;

	if ( m_pDownload->GetVolumeComplete() == 0 || *pnOffset == 0 )
	{
		*pnLength = nChunk;
	}
	else if ( m_bWantBackwards )
	{
		*pnOffset = *pnOffset + *pnLength - nChunk;
		*pnLength = nChunk;
	}
	else
	{
		uint64_t nCount = *pnLength / nChunk;
		if ( *pnLength % nChunk ) nCount++;

		uint64_t nNonRandomEnd = this->m_pDownload->GetNonRandomEnd();
		uint64_t nStartFrom = this->m_pDownload->m_nStartFrom;
		uint64_t nIndex = 0;
		uint64_t nLength = *pnLength;
		uint64_t nOffset = *pnOffset;

		if ( *pnOffset < nNonRandomEnd && nStartFrom < *pnOffset + *pnLength )
		{
			uint64_t nStart = std::max( nStartFrom, *pnOffset );
			*pnLength -= nStart - *pnOffset;
			*pnOffset = nStart;
		}
		else
			nIndex = GetRandomNum( 0ULL, nCount - 1 );

		uint64_t nStart = *pnOffset + nChunk * nIndex;
		*pnLength = std::min( (uint64_t)nChunk, *pnOffset + *pnLength - nStart );
		*pnOffset = nStart;

		if ( *pnOffset - nOffset > nOffset + nLength - *pnOffset - *pnLength )
			return true;
	}
	return m_bWantBackwards;
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer fragment selection
//
// Selects an available block, either unaligned blocks or if none is available
// a random aligned block

blockPair CDownloadTransfer::SelectBlock(const Fragments::List& oPossible, const std::vector< bool >& pAvailable, bool bEndGame) const
{
	if ( oPossible.empty() )
		return std::make_pair( 0ull, 0ull );

	Fragments::List::const_iterator pItr = oPossible.begin();
	const Fragments::List::const_iterator pEnd = oPossible.end();

	if ( bEndGame )
	{
		std::vector< blockPair > oPartials;
		for ( ; pItr != pEnd && oPartials.size() < oPartials.max_size()
			; ++pItr )
		{
			oPartials.push_back(
				std::make_pair( pItr->begin(), pItr->end() - pItr->begin() ) );
		}

		return oPartials[ (size_t)GetRandomNum( 0u, oPartials.size() - 1u ) ];
	}

	if ( pItr->begin() < Settings.Downloads.ChunkStrap )
	{
		return std::make_pair( pItr->begin(),
			std::min( pItr->end() - pItr->begin(), (uint64_t)Settings.Downloads.ChunkStrap ) );
	}

	uint32_t nBlockSize = m_pDownload->GetVerifyLength( m_nProtocol );
	if ( !nBlockSize )
		return std::make_pair( pItr->begin(), pItr->end() - pItr->begin() );

	uint64_t nNonRandomEnd = this->m_pDownload->GetNonRandomEnd();
	uint64_t nStartFrom = this->m_pDownload->m_nStartFrom;

	uint64_t nRangeBlock = 0ull;
	uint64_t nRange[3] = { 0ull, 0ull, 0ull };
	uint64_t nBestRange[3] = { 0ull, 0ull, 0ull };

	Fragments::Fragment oBiggest( 0, 0 );

	for ( ; pItr != pEnd ; ++pItr )
	{
		uint64_t nPart[2] = { pItr->begin(), 0ull };
		uint64_t nBlockBegin = nPart[0] / nBlockSize;
		uint64_t nBlockEnd = ( pItr->end() - 1ull ) / nBlockSize;

		if ( pItr->begin() < nNonRandomEnd && pItr->end() > nStartFrom )
		{
			
			for ( uint64_t nBlock = nBlockBegin;
				  nBlock <= nBlockEnd && ( ( nBlock * nBlockSize ) < nNonRandomEnd );
				  ++nBlock )
			{
				uint64_t nPos = std::max( pItr->begin(), nBlockSize * nBlock );

				if ( nPos >= nStartFrom && ( pAvailable.empty() || pAvailable[ nBlock ] ) )
				{
					uint64_t nLength = std::min< uint64_t >( pItr->end(), nBlockSize * ( nBlock + 1ull ) );
					nLength -=  nPos;
					return std::make_pair( nPos , nLength );
				}
			}
		}

		// The start of a block is complete, but part is missing
		if ( nPart[0] % nBlockSize
			&& ( nBlockBegin >= pAvailable.size() || pAvailable[ (uint32_t)nBlockBegin ] ) )
		{
			nPart[1] = std::min< uint64_t >( pItr->end(), nBlockSize * ( nBlockBegin + 1ull ) );
			nPart[1] -= nPart[0];
			CheckPart( nPart, nBlockBegin, nRange, nRangeBlock, nBestRange );
		}

		// The end of a block is complete, but part is missing
		if ( ( !nPart[1] || nBlockBegin != nBlockEnd )
			&& pItr->end() % nBlockSize
			&& ( nBlockEnd >= pAvailable.size() || pAvailable[ (uint32_t)nBlockEnd ] ) )
		{
			nPart[0] = nBlockEnd * nBlockSize;
			nPart[1] = pItr->end() - nPart[0];
			CheckPart( nPart, nBlockEnd, nRange, nRangeBlock, nBestRange );
		}

		// This fragment contains one or more aligned empty blocks
		if ( oBiggest.size() < (*pItr).size() )
			oBiggest = (*pItr);
	}

	CheckRange( nRange, nBestRange );

	if ( !nBestRange[2] )
	{
		if ( oBiggest.size() )
		{
			uint64_t nPartStart = oBiggest.begin();
			uint64_t nPartEnd = oBiggest.end();

			uint64_t nBlockBegin = nPartStart / nBlockSize;
			uint64_t nBlockEnd = ( nPartEnd - 1ull ) / nBlockSize;
			uint64_t nBlockCount = nBlockEnd - nBlockBegin + 1;
			
			for ( uint64_t  nCount = 0 ; nCount < nBlockCount; nCount++ )
			{
				uint64_t nBlock = (size_t)GetRandomNum( nBlockBegin, nBlockEnd );

				if ( nBlock >= pAvailable.size() || pAvailable[ (uint32_t)nBlock ] )
				{
					nPartStart = std::max( nPartStart, nBlock * nBlockSize );

					return std::make_pair( nPartStart , std::min<uint64_t>( nPartEnd - nPartStart, nBlockSize ) );
				}
			}
		}

		Fragments::List::const_iterator pItr = oPossible.random_range();

		for ( ; pItr != pEnd ; ++pItr )
		{
			uint64_t nPartStart = pItr->begin();
			uint64_t nPartEnd = pItr->end();

			uint64_t nBlockBegin = nPartStart / nBlockSize;
			uint64_t nBlockEnd = ( nPartEnd - 1ull ) / nBlockSize;
			uint64_t nBlockCount = nBlockEnd - nBlockBegin + 1;
			
			for ( uint64_t  nCount = 0 ; nCount < nBlockCount; nCount++ )
			{
				uint64_t nBlock = (size_t)GetRandomNum( nBlockBegin, nBlockEnd );

				if ( nBlock >= pAvailable.size() || pAvailable[ (uint32_t)nBlock ] )
				{
					nPartStart = std::max( nPartStart, nBlock * nBlockSize );

					return std::make_pair( nPartStart , std::min<uint64_t>( nPartEnd - nPartStart, nBlockSize ) );
				}
			}
		}

		return std::make_pair( 0ull, 0ull );
	}

	return std::make_pair( nBestRange[0], nBestRange[1] );
}

void CDownloadTransfer::CheckPart(uint64_t* nPart, uint64_t nPartBlock,
	uint64_t* nRange, uint64_t& nRangeBlock, uint64_t* nBestRange) const
{
	if ( nPartBlock == nRangeBlock )
	{
		if ( nPart[1] < nRange[1] || !nRange[1] )
		{
			nRange[0] = nPart[0];
			nRange[1] = nPart[1];
		}
		nRange[2] += nPart[1];
	}
	else
	{
		CheckRange( nRange, nBestRange );
		nRange[2] = nRange[1] = nPart[1];
		nRange[0] = nPart[0];
		nRangeBlock = nPartBlock;
	}
}

void CDownloadTransfer::CheckRange(uint64_t* nRange, uint64_t* nBestRange) const
{
	if ( nRange[2] < nBestRange[2]
		|| ( nRange[2] && !nBestRange[2] ) )
	{
		nBestRange[0] = nRange[0];
		nBestRange[1] = nRange[1];
		nBestRange[2] = nRange[2];
	}
}

//////////////////////////////////////////////////////////////////////
// CDownloadTransfer fragment selector

bool CDownloadTransfer::SelectFragment(const Fragments::List& oPossible,
	uint64_t& nOffset, uint64_t& nLength, bool bEndGame) const
{
	blockPair oSelection( SelectBlock( oPossible, m_pAvailable, bEndGame ) );

	nOffset = oSelection.first;
	nLength = oSelection.second;

	return nLength > 0ull;
}

bool CDownloadTransfer::UnrequestRange(uint64_t /*nOffset*/, uint64_t /*nLength*/, bool /* bSendCancel */)
{
	return false;
}
