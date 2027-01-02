#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "BTClients.h"
#include "Buffer.h"
#include "DCNeighbour.h"
#include "DCPacket.h"
#include "Datagrams.h"
#include "Download.h"
#include "Downloads.h"
#include "G1Packet.h"
#include "G2Packet.h"
#include "GGEP.h"
#include "GProfile.h"
#include "Library.h"
#include "LibraryFolders.h"
#include "LocalSearch.h"
#include "Neighbour.h"
#include "Neighbours.h"
#include "Network.h"
#include "QueryHit.h"
#include "QuerySearch.h"
#include "Schema.h"
#include "SchemaCache.h"
#include "ShareazaURL.h"
#include "SharedFile.h"
#include "SharedFolder.h"
#include "Transfers.h"
#include "UploadQueue.h"
#include "UploadQueues.h"
#include "Uploads.h"
#include "XML.h"
#include "ZLibWarp.h"

//////////////////////////////////////////////////////////////////////
// CLocalSearch construction

CLocalSearch::CLocalSearch(CQuerySearch* pSearch, const CNeighbour* pNeighbour) :
	m_pSearch		( pSearch ),
	m_pEndpoint		( pNeighbour->m_pHost ),
	m_pEndpointIPv6	( pNeighbour->m_pHostIPv6 ),
	m_pBuffer		( nullptr ),
	m_bUDP			( false ),
	m_nProtocol		( pNeighbour->m_nProtocol )
{
}

CLocalSearch::CLocalSearch(CQuerySearch* pSearch, PROTOCOLID nProtocol) :
	m_pSearch		( pSearch ),
	m_pEndpoint		( pSearch->m_pEndpoint ),
	m_pEndpointIPv6	( pSearch->m_pEndpointIPv6 ),
	m_pBuffer		( nullptr ),
	m_bUDP			( true ),
	m_nProtocol		( nProtocol )
{
}

CLocalSearch::CLocalSearch(CBuffer* pBuffer, PROTOCOLID nProtocol) :
	m_pSearch		( nullptr ),
	m_pEndpoint		(),
	m_pEndpointIPv6	(),
	m_pBuffer		( pBuffer ),
	m_bUDP			( false ),
	m_nProtocol		( nProtocol )
{
}

bool CLocalSearch::IsValidForDownloadHit(const CDownload* pDownload) const
{
	return
		// If download shareable and ...
		pDownload->IsShared() &&
		// download active and ...
		( pDownload->IsTorrent() || pDownload->IsStarted() ) &&
		// download matches
		m_pSearch->Match( pDownload->GetSearchName().c_str(), nullptr, nullptr, pDownload );
}

bool CLocalSearch::IsValidForLibraryHit(const CLibraryFile* pFile) const
{
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		return Settings.Gnutella1.EnableToday &&
			// Browse request, or real file
			( ! m_pSearch || pFile->IsAvailable() );
	case PROTOCOL_G2:
		return Settings.Gnutella2.EnableToday &&
			// Browse request, or comments request, or real file
			( ! m_pSearch || m_pSearch->m_bWantCOM || pFile->IsAvailable() );
	case PROTOCOL_DC:
		return Settings.DC.EnableToday &&
			// Real file
			pFile->IsAvailable();
	default:
		assert( false );
	}
	return false;
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch execute

bool CLocalSearch::Execute(intptr_t nMaximum, bool bPartial, bool bShared)
{
	assert( bPartial || bShared );

	if ( nMaximum < 0 )
		nMaximum = Settings.Gnutella.MaxHits;

	if ( m_pSearch )
	{
		m_oGUID = m_pSearch->m_oGUID;
	}
	else
	{
		Network.CreateID( m_oGUID );
	}

	intptr_t nHits = 0;
	if ( bPartial )
	{
		if ( ! ExecutePartialFiles( nMaximum, nHits ) )
			return false;
	}

	if ( ! nMaximum || nHits < nMaximum )
	{
		if ( bShared )
		{
			if ( ! ExecuteSharedFiles( nMaximum, nHits ) )
				return false;
		}
	}

	assert( ! nMaximum || nHits <= nMaximum );

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch execute partial files

bool CLocalSearch::ExecutePartialFiles(intptr_t nMaximum, intptr_t& nHits)
{
	std::unique_lock< decltype(Transfers.m_pSection) > pLock( Transfers.m_pSection, std::defer_lock );
	if ( ! pLock.try_lock_for( std::chrono::milliseconds(100) ) )
		return false;

	if ( ! m_pSearch || ! m_pSearch->m_bWantPFS || m_nProtocol != PROTOCOL_G2 )
		// Browse request, or no partials requested, or non Gnutella 2 request
		return true;

	std::list< CDownload* > oFilesInPacket;

	for ( auto pos = Downloads.GetList().begin();
		pos != Downloads.GetList().end() && ( ! nMaximum || ( nHits + oFilesInPacket.size() < nMaximum ) ); )
	{
		CDownload* pDownload = *pos++;

		if ( IsValidForDownloadHit( pDownload ) )
		{
			oFilesInPacket.push_back( pDownload );
		}
	}

	SendDownloadHits( oFilesInPacket );

	nHits += oFilesInPacket.size();

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch execute shared files

bool CLocalSearch::ExecuteSharedFiles(intptr_t nMaximum, intptr_t& nHits)
{
	std::unique_lock< decltype(Library.m_pSection) > oLock( Library.m_pSection, std::defer_lock );
	if ( ! oLock.try_lock_for( std::chrono::milliseconds(250) ) )
		return false;

	// Is it a browser request?
	if ( ! m_pSearch && m_nProtocol == PROTOCOL_G2 && Settings.Gnutella2.EnableToday )
	{
		// Send physical tree
		DispatchPacket( FoldersToPacket() );
	}

	CFileList* pFiles = Library.Search(
		m_pSearch, (int32_t)nMaximum, false,
		// Ghost files only for G2
		m_nProtocol != PROTOCOL_G2 );

	if ( pFiles )
	{
		CFileList oFilesInPacket;

		for ( CLibraryFile* pFile : *pFiles )
		{
			if ( nMaximum && ( nHits + oFilesInPacket.size() >= nMaximum ) )
				break;

			if ( IsValidForLibraryHit( pFile ) )
			{
				oFilesInPacket.push_back( pFile );
			}
		}

		SendLibraryHits( oFilesInPacket );

		nHits += oFilesInPacket.size();
		delete pFiles;
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch send library hits

bool CLocalSearch::IsHitPacketFull(CPacket* pPacket, uint8_t nHits) const
{
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
	case PROTOCOL_G2:
		return nHits >= Settings.Gnutella.HitsPerPacket ||
			pPacket->m_nLength >= MAX_QUERY_PACKET_SIZE;
	case PROTOCOL_DC:
		// One hit per packet in DC++ protocol
		return true;
	default:
		assert( false );
		return false;
	}
}

void CLocalSearch::SendLibraryHits(const std::list< CLibraryFile* >& oFiles)
{
	CPacket* pPacket = nullptr;
	CSchemaMap pSchemas;

	uint8_t nHits = 0;
	for ( auto pFile : oFiles )
	{
		if ( ! pPacket )
			pPacket = CreatePacket();

		AddLibraryHit( pPacket, pSchemas, pFile, nHits ++ );

		// Send full packet
		if ( IsHitPacketFull( pPacket, nHits ) )
		{
			WriteTrailer( pPacket, pSchemas, nHits );
			DispatchPacket( pPacket );
			pPacket = nullptr;
			nHits = 0;
		}
	}

	if ( nHits )
	{
		WriteTrailer( pPacket, pSchemas, nHits );
		DispatchPacket( pPacket );
		pPacket = nullptr;
	}

	assert( pPacket == nullptr );
	assert( pSchemas.empty() );
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch send download hits

void CLocalSearch::SendDownloadHits(const std::list< CDownload* >& oFiles)
{
	CPacket* pPacket = nullptr;
	CSchemaMap pSchemas;

	uint8_t nHits = 0;
	for ( auto pFile : oFiles )
	{
		if ( ! pPacket )
			pPacket = CreatePacket();

		AddDownloadHit( pPacket, pSchemas, pFile, nHits ++ );

		// Send full packet
		if ( IsHitPacketFull( pPacket, nHits ) )
		{
			WriteTrailer( pPacket, pSchemas, nHits );
			DispatchPacket( pPacket );
			pPacket = nullptr;
			nHits = 0;
		}
	}

	if ( nHits )
	{
		WriteTrailer( pPacket, pSchemas, nHits );
		DispatchPacket( pPacket );
		pPacket = nullptr;
	}

	assert( pPacket == nullptr );
	assert( pSchemas.empty() );
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch add file hit

void CLocalSearch::AddLibraryHit(CPacket* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex)
{
	assert( pPacket != nullptr );

	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		AddHitG1( static_cast< CG1Packet* >( pPacket ), pSchemas, pFile, nIndex );
		break;
	case PROTOCOL_G2:
		AddHitG2( static_cast< CG2Packet* >( pPacket ), pSchemas, pFile, nIndex );
		break;
	case PROTOCOL_DC:
		AddHitDC( static_cast< CDCPacket* >( pPacket ), pSchemas, pFile, nIndex );
		break;
	default:
		assert( false );
	}
}

void CLocalSearch::AddHitG1(CG1Packet* pPacket, CSchemaMap& pSchemas, CLibraryFile* pFile, int32_t nIndex)
{
	uint64_t nFileSize = pFile->GetSize();

	pPacket->WriteLongLE( pFile->m_nIndex );
	pPacket->WriteLongLE( (uint32_t)std::min( nFileSize, (uint64_t)0xFFFFFFFF ) );

	if ( Settings.Gnutella1.QueryHitUTF8 ) //Support UTF-8 Query
	{
		pPacket->WriteStringUTF8( pFile->m_sName.c_str() );
	}
	else
	{
		pPacket->WriteString( pFile->m_sName.c_str() );
	}

	if ( pFile->m_oSHA1 && pFile->m_oTiger )
	{
		pPacket->WriteString( ( L"urn:bitprint:" + pFile->m_oSHA1.toString() + L'.' + pFile->m_oTiger.toString() ).c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}
	else if ( pFile->m_oSHA1 )
	{
		pPacket->WriteString( ( L"urn:sha1:" + pFile->m_oSHA1.toString() ).c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}
	else if ( pFile->m_oTiger )
	{
		pPacket->WriteString( ( L"urn:ttroot:" + pFile->m_oTiger.toString() ).c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}
	if ( pFile->m_oED2K )
	{
		pPacket->WriteString( pFile->m_oED2K.toUrn().c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}
	if ( pFile->m_oMD5 )
	{
		pPacket->WriteString( pFile->m_oMD5.toUrn().c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}
	if ( pFile->m_oBTH )
	{
		pPacket->WriteString( pFile->m_oBTH.toUrn().c_str(), false );
		pPacket->WriteByte( G1_PACKET_HIT_SEP );
	}

	if ( Settings.Gnutella1.EnableGGEP )
	{
		CGGEPBlock pBlock;

		if ( nFileSize >= 0xFFFFFFFF )
		{
			if ( CGGEPItem* pItem = pBlock.Add( GGEP_HEADER_LARGE_FILE ) )
			{
				pItem->WriteInt64( nFileSize );
			}
		}

		if ( pFile->m_pSources.size() )
		{
			if ( CGGEPItem* pItem = pBlock.Add( GGEP_HEADER_ALTS ) )
			{
				for ( CSharedSource* pSource : pFile->m_pSources )
				{
					CShareazaURL oURL( pSource->m_sURL.c_str() );
					if ( oURL.m_pAddress.s_addr && oURL.m_nPort &&
						! Network.IsSelfIP( oURL.m_pAddress ) )
					{
						pItem->WriteLong( oURL.m_pAddress.s_addr );
						pItem->WriteShort( oURL.m_nPort );
					}
				}
			}
		}

		// Network wide file creation time (seconds)
		if ( uint32_t nCreationTime = pFile->GetCreationTime() )
		{
			if ( CGGEPItem* pItem = pBlock.Add( GGEP_HEADER_CREATE_TIME ) )
			{
				pItem->Write( &nCreationTime, 4 );
			}
		}

		pBlock.Write( pPacket );
	}

	// End of file
	pPacket->WriteByte( 0 );

	// Prepare XML
	if ( pFile->m_pSchema && pFile->m_pMetadata &&
		( ! m_pSearch || m_pSearch->m_bWantXML ) )
	{
		CXMLElement* pGroup = nullptr;
 		// Phase 3: !Lookup(k) → find(k) == end()（找不到才创建新条目）
 		if ( pSchemas.find( pFile->m_pSchema ) == pSchemas.end() )
		{
			pGroup = pFile->m_pSchema->Instantiate();
			if ( ! pGroup )
				return;
			pSchemas[ pFile->m_pSchema ] = pGroup;
		}
		if ( CXMLElement* pXML = pFile->m_pMetadata->Clone() )
		{
			std::wstring strIndex;
			strIndex = std::to_wstring( nIndex );
			pXML->AddAttribute( L"index", strIndex.c_str() );
			pGroup->AddElement( pXML );
		}
	}
}

void CLocalSearch::AddHitG2(CG2Packet* pPacket, CSchemaMap& /*pSchemas*/, CLibraryFile* pFile, int32_t /*nIndex*/)
{
	// Pass 1: Calculate child group size
	// Pass 2: Write the child packet
	uint32_t nGroup = 0;
	bool bCalculate = false;
	do
	{
		bCalculate = ! bCalculate;

		if ( ! bCalculate )
		{
			pPacket->WritePacket( G2_PACKET_HIT_DESCRIPTOR, nGroup, true );
		}

		if ( pFile->m_oTiger && pFile->m_oSHA1 )
		{
			const char prefix[] = "bp";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount + Hashes::TigerHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount + Hashes::TigerHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oSHA1 );
				pPacket->Write( pFile->m_oTiger );
			}
		}
		else if ( pFile->m_oTiger )
		{
			const char prefix[] = "ttr";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::TigerHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::TigerHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oTiger );
			}
		}
		else if ( pFile->m_oSHA1 )
		{
			const char prefix[] = "sha1";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oSHA1 );
			}
		}

		if ( pFile->m_oED2K )
		{
			const char prefix[] = "ed2k";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Ed2kHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Ed2kHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oED2K );
			}
		}

		if ( pFile->m_oBTH )
		{
			const char prefix[] = "btih";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::BtHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::BtHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oBTH );
			}
		}

		if ( pFile->m_oMD5 )
		{
			const char prefix[] = "md5";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Md5Hash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Md5Hash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pFile->m_oMD5 );
			}
		}

		if ( ! m_pSearch || m_pSearch->m_bWantDN )
		{
			if ( pFile->GetSize() <= 0xFFFFFFFF )
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_DESCRIPTIVE_NAME, sizeof( uint32_t ) + pPacket->GetStringLen( pFile->m_sName.c_str() ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_DESCRIPTIVE_NAME, sizeof( uint32_t ) + pPacket->GetStringLen( pFile->m_sName.c_str() ) );
					pPacket->WriteLongBE( (uint32_t)pFile->GetSize() );
					pPacket->WriteString( pFile->m_sName.c_str(), false );
				}
			}
			else
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_SIZE, sizeof( uint64_t ) ) +
						G2PacketLen( G2_PACKET_DESCRIPTIVE_NAME, pPacket->GetStringLen( pFile->m_sName.c_str() ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_SIZE, sizeof( uint64_t ) );
					pPacket->WriteInt64( pFile->GetSize() );
					pPacket->WritePacket( G2_PACKET_DESCRIPTIVE_NAME, pPacket->GetStringLen( pFile->m_sName.c_str() ) );
					pPacket->WriteString( pFile->m_sName.c_str(), false );
				}
			}

			if ( const wchar_t* pszType = wcsrchr( pFile->m_sName.c_str(), L'.' ) )
			{
				if ( RazaStrICmp( pszType, L".co" ) == 0 ||
					 RazaStrICmp( pszType, L".collection" ) == 0 ||
					 RazaStrICmp( pszType, L".emulecollection" ) == 0 )
				{
					if ( ! pFile->m_bBogus )
					{
						if ( bCalculate )
							nGroup += G2PacketLen( G2_PACKET_COLLECTION, 0 );
						else
							pPacket->WritePacket( G2_PACKET_COLLECTION, 0 );
					}
				}
			}
		}

		if ( ! m_pSearch || m_pSearch->m_bWantURL )
		{
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URL, 0 );
			else
				pPacket->WritePacket( G2_PACKET_URL, 0 );

			if ( intptr_t nCount = pFile->m_pSources.size() )
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_CACHED_SOURCES, sizeof( uint16_t ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_CACHED_SOURCES, sizeof( uint16_t ) );
					pPacket->WriteShortBE( (uint16_t)nCount );
				}
			}
		}

		if ( pFile->m_pMetadata != nullptr && ( ! m_pSearch || m_pSearch->m_bWantXML ) )
		{
			std::wstring strMetadata = pFile->m_pMetadata->ToString();
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_METADATA, pPacket->GetStringLen( strMetadata.c_str() ) );
			else
			{
				pPacket->WritePacket( G2_PACKET_METADATA, pPacket->GetStringLen( strMetadata.c_str() ) );
				pPacket->WriteString( strMetadata.c_str(), false );
			}
		}

		{
			std::lock_guard< decltype(UploadQueues.m_pSection) > pQueueLock( UploadQueues.m_pSection );
			CUploadQueue* pQueue = UploadQueues.SelectQueue( PROTOCOL_HTTP, pFile );
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_GROUP_ID, sizeof( uint8_t ) );
			else
			{
				pPacket->WritePacket( G2_PACKET_GROUP_ID, sizeof( uint8_t ) );
				pPacket->WriteByte( uint8_t( pQueue ? pQueue->m_nIndex + 1 : 0 ) );
			}
		}

		if ( ! m_pSearch || m_pSearch->m_bWantCOM )
		{
			if ( pFile->IsRated() )
			{
				std::wstring strComment;
				if ( pFile->m_nRating > 0 )
					strComment = std::format( L"<comment rating=\"{}\">",  pFile->m_nRating - 1  );
				else
					strComment = L"<comment>";
				strComment += Escape( pFile->m_sComments );
				if ( strComment.length() > 2048 ) strComment = strComment.substr( 0,  2048  );
				strComment += L"</comment>";
				/* Replace */ for ( size_t rpos = 0; ( rpos = strComment.find(  L"\r\n", rpos ) ) != std::wstring::npos; ) { strComment.replace( rpos, wcslen(  L"\r\n" ),  L"{n}"  ); rpos += wcslen(  L"{n}"  ); };
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_COMMENT, pPacket->GetStringLen( strComment.c_str() ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_COMMENT, pPacket->GetStringLen( strComment.c_str() ) );
					pPacket->WriteString( strComment.c_str(), false );
				}
			}

			if ( pFile->m_bBogus )
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_BOGUS, 0 );
				else
					pPacket->WritePacket( G2_PACKET_BOGUS, 0 );
			}
		}

		if ( ! m_pSearch )
		{
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_OBJECT_ID, sizeof( uint32_t ) );
			else
			{
				pPacket->WritePacket( G2_PACKET_OBJECT_ID, sizeof( uint32_t ) );
				pPacket->WriteLongBE( pFile->m_nIndex );
			}
		}
	}
	while( bCalculate );
}

void CLocalSearch::AddHitDC(CDCPacket* pPacket, CSchemaMap& /*pSchemas*/, CLibraryFile* pFile, int32_t /*nIndex*/)
{
	// Active user:
	// $SR Nick FileName<0x05>FileSize FreeSlots/TotalSlots<0x05>HubName (HubIP:HubPort)|
	// Passive user:
	// $SR Nick FileName<0x05>FileSize FreeSlots/TotalSlots<0x05>HubName (HubIP:HubPort)<0x05>User|
	
	if ( ! m_pSearch )
		return;

	CUploadQueue* pQueue = UploadQueues.SelectQueue(
		PROTOCOL_DC, nullptr, 0, CUploadQueue::ulqBoth, nullptr );
	int32_t nTotalSlots = pQueue ? pQueue->m_nMaxTransfers : 0;
	int32_t nActiveSlots = pQueue ? pQueue->GetActiveCount() : 0;
	int32_t nFreeSlots = nTotalSlots > nActiveSlots ? ( nTotalSlots - nActiveSlots ) : 0;

	std::wstring sHubName;
	if ( pFile->m_oTiger )
		// It's TTH search
		sHubName = L"TTH:" + pFile->m_oTiger.toString();
	else
		sHubName = m_pSearch->m_sMyHub;

	CBuffer pAnswer;
	pAnswer.Add( "$SR " );
	pAnswer.Print( m_pSearch->m_sMyNick );
	pAnswer.Add( " " );
	pAnswer.Print( pFile->m_sName );
	pAnswer.Add( "\x05" );
	std::wstring strSize;
	strSize = std::format( L"{} {}/{}",  pFile->m_nSize,  nFreeSlots,  nTotalSlots  );
	pAnswer.Print( strSize );
	pAnswer.Add( "\x05" );
	pAnswer.Print( sHubName );
	pAnswer.Add( " (" );
	pAnswer.Print( HostToString( &m_pSearch->m_pMyHub ) );
	pAnswer.Add( ")" );
	if ( ! m_pSearch->m_bUDP )
	{
		pAnswer.Add( "\x05" );
		pAnswer.Print( m_pSearch->m_sUserNick );
	}
	pAnswer.Add( "|" );

	pPacket->Write( pAnswer.m_pBuffer, pAnswer.m_nLength );
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch add download hit

void CLocalSearch::AddDownloadHit(CPacket* pPacket, CSchemaMap& pSchemas, CDownload* pDownload, int32_t nIndex)
{
	assert( pPacket != nullptr );

	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		AddHitG1( static_cast< CG1Packet* >( pPacket ), pSchemas, pDownload, nIndex );
		break;
	case PROTOCOL_G2:
		AddHitG2( static_cast< CG2Packet* >( pPacket ), pSchemas, pDownload, nIndex );
		break;
	case PROTOCOL_DC:
		AddHitDC( static_cast< CDCPacket* >( pPacket ), pSchemas, pDownload, nIndex );
		break;
	default:
		assert( false );
	}
}

void CLocalSearch::AddHitG1(CG1Packet* /*pPacket*/, CSchemaMap& /*pSchemas*/, CDownload* /*pDownload*/, int32_t /*nIndex*/)
{
	// TODO
}

void CLocalSearch::AddHitG2(CG2Packet* pPacket, CSchemaMap& /*pSchemas*/, CDownload* pDownload, int32_t /*nIndex*/)
{
	// Pass 1: Calculate child group size
	// Pass 2: Write the child packet
	uint32_t nGroup = 0;
	bool bCalculate = false;
	do
	{
		bCalculate = ! bCalculate;

		if ( ! bCalculate )
		{
			pPacket->WritePacket( G2_PACKET_HIT_DESCRIPTOR, nGroup, true );
		}

		if ( pDownload->m_oTiger && pDownload->m_oSHA1 )
		{
			const char prefix[] = "bp";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount + Hashes::TigerHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount + Hashes::TigerHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oSHA1 );
				pPacket->Write( pDownload->m_oTiger );
			}
		}
		else if ( pDownload->m_oTiger )
		{
			const char prefix[] = "ttr";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::TigerHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::TigerHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oTiger );
			}
		}
		else if ( pDownload->m_oSHA1 )
		{
			const char prefix[] = "sha1";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Sha1Hash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oSHA1 );
			}
		}

		if ( pDownload->m_oED2K )
		{
			const char prefix[] = "ed2k";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Ed2kHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Ed2kHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oED2K );
			}
		}

		if ( pDownload->m_oBTH )
		{
			const char prefix[] = "btih";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::BtHash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::BtHash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oBTH );
			}
		}

		if ( pDownload->m_oMD5 )
		{
			const char prefix[] = "md5";
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URN, sizeof( prefix ) + Hashes::Md5Hash::byteCount );
			else
			{
				pPacket->WritePacket( G2_PACKET_URN, sizeof( prefix ) + Hashes::Md5Hash::byteCount );
				pPacket->WriteString( prefix );
				pPacket->Write( pDownload->m_oMD5 );
			}
		}

		if ( m_pSearch->m_bWantDN )
		{
			if ( pDownload->m_nSize <= 0xFFFFFFFF )
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_DESCRIPTIVE_NAME, sizeof( uint32_t ) + pPacket->GetStringLen( pDownload->m_sName.c_str() ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_DESCRIPTIVE_NAME, sizeof( uint32_t ) + pPacket->GetStringLen( pDownload->m_sName.c_str() ) );
					pPacket->WriteLongBE( (uint32_t)pDownload->m_nSize );
					pPacket->WriteString( pDownload->m_sName.c_str(), false );
				}
			}
			else
			{
				if ( bCalculate )
					nGroup += G2PacketLen( G2_PACKET_SIZE, sizeof( uint64_t ) ) +
						G2PacketLen( G2_PACKET_DESCRIPTIVE_NAME, pPacket->GetStringLen( pDownload->m_sName.c_str() ) );
				else
				{
					pPacket->WritePacket( G2_PACKET_SIZE, sizeof( uint64_t ) );
					pPacket->WriteInt64( pDownload->m_nSize );
					pPacket->WritePacket( G2_PACKET_DESCRIPTIVE_NAME, pPacket->GetStringLen( pDownload->m_sName.c_str() ) );
					pPacket->WriteString( pDownload->m_sName.c_str(), false );
				}
			}
		}

		if ( m_pSearch->m_bWantURL )
		{
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_URL, 0 );
			else
				pPacket->WritePacket( G2_PACKET_URL, 0 );
		}

		uint64_t nComplete = pDownload->GetVolumeComplete();
		if ( nComplete <= 0xFFFFFFFF )
		{
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_PARTIAL, sizeof( uint32_t ) );
			else
			{
				pPacket->WritePacket( G2_PACKET_PARTIAL, sizeof( uint32_t ) );
				pPacket->WriteLongBE( (uint32_t)nComplete );
			}
		}
		else
		{
			if ( bCalculate )
				nGroup += G2PacketLen( G2_PACKET_PARTIAL, sizeof( uint64_t ) );
			else
			{
				pPacket->WritePacket( G2_PACKET_PARTIAL, sizeof( uint64_t ) );
				pPacket->WriteInt64( nComplete );
			}
		}
	}
	while( bCalculate );
}

void CLocalSearch::AddHitDC(CDCPacket* /*pPacket*/, CSchemaMap& /*pSchemas*/, CDownload* /*pDownload*/, int32_t /*nIndex*/)
{
	// TODO
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch create packet

CPacket* CLocalSearch::CreatePacket()
{
	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		return static_cast< CPacket* >( CreatePacketG1() );
	case PROTOCOL_G2:
		return static_cast< CPacket* >( CreatePacketG2() );
	case PROTOCOL_DC:
		return static_cast< CPacket* >( CreatePacketDC() );
	default:
		assert( false );
	}
	return nullptr;
}

CG1Packet* CLocalSearch::CreatePacketG1()
{
	uint32_t nTTL = m_bUDP ? 1 :
		( m_pSearch ? ( m_pSearch->m_nHops + 2 ) : Settings.Gnutella1.SearchTTL );

	CG1Packet* pPacket = CG1Packet::New( G1_PACKET_HIT, nTTL, m_oGUID );

	pPacket->WriteByte( 0 ); // Hit count will be set latter
	pPacket->WriteShortLE( htons( Network.m_pHost.sin_port ) );
	pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );

	if ( Uploads.m_bStable )
	{
		pPacket->WriteLongLE( Uploads.m_nBestSpeed * 8 / 1024 );
	}
	else
	{
		pPacket->WriteLongLE( Settings.Connection.OutSpeed );
	}

	return pPacket;
}

CG2Packet* CLocalSearch::CreatePacketG2()
{
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_HIT, true );

	pPacket->WritePacket( G2_PACKET_NODE_GUID, Hashes::Guid::byteCount );
	pPacket->Write( Hashes::Guid( MyProfile.oGUID ) );

	pPacket->WritePacket( G2_PACKET_NODE_ADDRESS, 24 );
	pPacket->WriteLongLE( Network.m_pHost.sin_addr.s_addr );
	pPacket->WriteShortBE( htons( Network.m_pHost.sin_port ) );
	pPacket->Write( &Network.m_pHostIPv6.sin6_addr, 16 );
	pPacket->WriteShortBE( htons( Network.m_pHostIPv6.sin6_port ) );

	pPacket->WritePacket( G2_PACKET_VENDOR, 4 );
	pPacket->WriteString( VENDOR_CODE, false );

	if ( Network.IsFirewalled() )
	{
		pPacket->WritePacket( G2_PACKET_PEER_FIREWALLED, 0 );
	}

	{
		std::unique_lock< decltype(Network.m_pSection) > pNetLock( Network.m_pSection, std::defer_lock );

		if ( pNetLock.try_lock_for( std::chrono::milliseconds(50) ) )
		{
			for ( const auto& entry : Neighbours.GetIndex() )
			{
				CNeighbour* pNeighbour = entry.second;

				if ( pNeighbour->m_nNodeType != ntLeaf &&
					 pNeighbour->m_nProtocol == PROTOCOL_G2 )
				{
					pPacket->WritePacket( G2_PACKET_NEIGHBOUR_HUB, 6 );
					pPacket->WriteLongLE( pNeighbour->m_pHost.sin_addr.s_addr );
					pPacket->WriteShortBE( htons( pNeighbour->m_pHost.sin_port ) );
				}
			}
		}
	}

	if ( ! Uploads.m_bStable ) pPacket->WritePacket( G2_PACKET_PEER_UNSTABLE, 0 );

	std::unique_lock< decltype(UploadQueues.m_pSection) > pQueueLock( UploadQueues.m_pSection, std::defer_lock );
	int32_t nQueue = 1;

	if ( pQueueLock.try_lock_for( std::chrono::milliseconds( 0xFFFFFFFFu ) ) )
	{
		for ( auto pos = UploadQueues.GetList().begin(); pos != UploadQueues.GetList().end(); )
		{
			CUploadQueue* pQueue = *pos++;
			pPacket->WritePacket( G2_PACKET_HIT_GROUP, ( 4 + 7 ) + 2, true );
			pPacket->WritePacket( G2_PACKET_PEER_STATUS, 7 );
			pPacket->WriteShortBE( uint16_t( pQueue->GetQueuedCount() + pQueue->GetTransferCount() ) );
			pPacket->WriteByte( uint8_t( pQueue->GetTransferCount( true ) ) );
			pPacket->WriteLongBE( pQueue->GetPredictedBandwidth() * 8 / 1024 );
			pPacket->WriteByte( 0 );
			pPacket->WriteByte( uint8_t( nQueue ) );
			++nQueue;
		}

		pQueueLock.unlock();
	}

	std::wstring strNick = MyProfile.GetNick();
	if ( strNick.length() > 32 ) strNick = strNick.substr( 0,  32  );

	if ( strNick.length() )
	{
		int32_t nNick = pPacket->GetStringLen( strNick.c_str() );
		pPacket->WritePacket( G2_PACKET_PROFILE, nNick + 6, true );
		pPacket->WritePacket( G2_PACKET_NICK, nNick );
		pPacket->WriteString( strNick.c_str(), false );
	}

	if ( Settings.Community.ServeProfile ) pPacket->WritePacket( G2_PACKET_BROWSE_PROFILE, 0 );
	if ( Settings.Community.ServeFiles ) pPacket->WritePacket( G2_PACKET_BROWSE_HOST, 0 );

	return pPacket;
}

CDCPacket* CLocalSearch::CreatePacketDC()
{
	return CDCPacket::New();
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch core trailer

void CLocalSearch::WriteTrailer(CPacket* pPacket, CSchemaMap& pSchemas, uint8_t nHits)
{
	assert( pPacket != nullptr );

	switch ( m_nProtocol )
	{
	case PROTOCOL_G1:
		WriteTrailerG1( static_cast< CG1Packet* >( pPacket ), pSchemas, nHits );
		break;
	case PROTOCOL_G2:
		WriteTrailerG2( static_cast< CG2Packet* >( pPacket ), pSchemas, nHits );
		break;
	case PROTOCOL_DC:
		WriteTrailerDC( static_cast< CDCPacket* >( pPacket ), pSchemas, nHits );
		break;
	default:
		assert( false );
	}
}

void CLocalSearch::WriteTrailerG1(CG1Packet* pPacket, CSchemaMap& pSchemas, uint8_t nHits)
{
	// Prepare XML
	std::string sXML;
	for ( auto& [pSchema, pGroup] : pSchemas )
	{
		sXML += UTF8Encode( pGroup->ToString( true, false ) );
		delete pGroup;
	}
	pSchemas.clear();

	// Compress XML
	uint32_t nXMLLength = sXML.length();
	uint32_t nCompressedXMLLength = 0;
	uint8_t* pCompressedXML = nullptr;
	if ( nXMLLength )
	{
		pCompressedXML = CZLib::Compress( sXML.c_str(), nXMLLength, &nCompressedXMLLength );
	}

	// Flags: 'I understand' first byte, 'Yes/No' - second byte
	// REMEMBER THAT THE PUSH BIT IS SET OPPOSITE THAN THE OTHERS
	uint8_t nFlags[ 2 ] =
	{
		G1_QHD_BUSY | G1_QHD_STABLE | G1_QHD_SPEED | G1_QHD_GGEP,
		G1_QHD_PUSH
	};
	if ( Network.IsFirewalled() )
		nFlags[ 0 ] |= G1_QHD_PUSH;
	if ( Uploads.m_bStable )
		nFlags[ 1 ] |= G1_QHD_STABLE;
	if ( Uploads.m_bStable )
		nFlags[ 1 ] |= G1_QHD_SPEED;
	if ( ! UploadQueues.IsTransferAvailable() )
		nFlags[ 1 ] |= G1_QHD_BUSY;
	if ( Settings.Gnutella1.EnableGGEP )
		nFlags[ 1 ] |= G1_QHD_GGEP;

	// Correct the number of files sent
	pPacket->m_pBuffer[ 0 ] = nHits;

	// Write client vendor code
	pPacket->WriteString( L"RAZI", false );

	// Write public info
	pPacket->WriteByte( 4 ); // Public size: flags (2 bytes) + xml size (2 bytes)
	pPacket->WriteByte( nFlags[ 0 ] );
	pPacket->WriteByte( nFlags[ 1 ] );
	if ( pCompressedXML && nCompressedXMLLength + 9 < nXMLLength + 2 )
	{
		// "{deflate}" (9 bytes) + NUL
		pPacket->WriteShortLE( (uint16_t)( nCompressedXMLLength + 9 + 1 ) );
	}
	else if ( nXMLLength )
	{
		// "{}" (2 bytes) + NUL
		pPacket->WriteShortLE( uint16_t( nXMLLength + 2 + 1 ) );

		delete [] pCompressedXML;
		pCompressedXML = nullptr;
		nCompressedXMLLength = 0;
	}
	else
	{
		// NUL
		pPacket->WriteShortLE( uint16_t( 1 ) );
	}

	// Write Chat flag
	pPacket->WriteByte( 0 );

	// Write GGEP block
	if ( Settings.Gnutella1.EnableGGEP )
	{
		CGGEPBlock pBlock;

		// Write Browse flag
		if ( Settings.Community.ServeFiles )
		{
			pBlock.Add( GGEP_HEADER_BROWSE_HOST );
		}
		if ( m_bUDP && m_pSearch->m_nHops == 0 )
		{
			pBlock.Add( GGEP_HEADER_MULTICAST_RESPONSE );
		}

		pBlock.Write( pPacket );
	}

	// Write XML
	if ( nCompressedXMLLength )
	{
		pPacket->Write( "{deflate}", 9 );
		pPacket->Write( pCompressedXML, nCompressedXMLLength );
		pPacket->WriteByte( 0 );
		delete [] pCompressedXML;
		pCompressedXML = nullptr;
	}
	else if ( nXMLLength )
	{
		pPacket->Write( "{}", 2 );
		pPacket->Write( sXML.c_str(), nXMLLength );
		pPacket->WriteByte( 0 );
	}
	else
	{
		pPacket->WriteByte( 0 );
	}

	// Client GUID
	pPacket->Write( Hashes::Guid( MyProfile.oGUID ) );

#ifdef _DEBUG
	// Test created hit
	if ( CQueryHit* pDebugHit = CQueryHit::FromG1Packet( pPacket ) )
	{
		pDebugHit->Delete();
		pPacket->m_nPosition = 0;
	}
	else
		wprintf( L"[G1] Shareaza produced search packet above but cannot parse it back!\n" );
#endif // _DEBUG
}

void CLocalSearch::WriteTrailerG2(CG2Packet* pPacket, CSchemaMap& /*pSchemas*/, uint8_t /*nHits*/)
{
	pPacket->WriteByte( 0 );	// End of packet
	pPacket->WriteByte( 0 );	// nHops
	pPacket->Write( m_oGUID );	// SearchID

#ifdef _DEBUG
	// Test created hit
	if ( CQueryHit* pDebugHit = CQueryHit::FromG2Packet( pPacket ) )
	{
		pDebugHit->Delete();
		pPacket->m_nPosition = 0;
	}
	else
		wprintf( L"[G2] Shareaza produced search packet above but cannot parse it back!\n" );
#endif // _DEBUG
}

void CLocalSearch::WriteTrailerDC(CDCPacket* /*pPacket*/, CSchemaMap& /*pSchemas*/, uint8_t /*nHits*/)
{
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch dispatch packet

void CLocalSearch::DispatchPacket(CPacket* pPacket)
{
	if ( ! pPacket )
		return;

	if ( m_pBuffer )
	{
		pPacket->ToBuffer( m_pBuffer );
	}
	else if ( m_bUDP )
	{
		Datagrams.Send( &m_pEndpoint, pPacket, false );
	}
	else
	{
		std::lock_guard< decltype(Network.m_pSection) > oLock( Network.m_pSection );
		if ( CNeighbour* pNeighbour = Neighbours.Get( m_pEndpoint.sin_addr ) )
		{
			if ( pNeighbour->m_nProtocol == m_nProtocol )
			{
				pNeighbour->Send( pPacket, false, true );
			}
		}
	}

	pPacket->Release();
}

//////////////////////////////////////////////////////////////////////
// CLocalSearch physical folder tree

CG2Packet* CLocalSearch::FoldersToPacket()
{
	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PHYSICAL_FOLDER, true );
	if ( ! pPacket ) return nullptr;

	for ( CLibraryFolder* pFolder : LibraryFolders.GetList() )
	{
		if ( CG2Packet* pChild = FolderToPacket( pFolder ) )
		{
			pPacket->WritePacket( pChild );
			pChild->Release();
		}
	}

	return pPacket;
}

CG2Packet* CLocalSearch::FolderToPacket(CLibraryFolder* pFolder)
{
	if ( pFolder == nullptr ) return nullptr;
	if ( pFolder->GetSharedCount( true ) == 0 ) return nullptr;

	CG2Packet* pPacket = CG2Packet::New( G2_PACKET_PHYSICAL_FOLDER, true );
	if ( ! pPacket ) return nullptr;

	pPacket->WritePacket( G2_PACKET_DESCRIPTIVE_NAME, pPacket->GetStringLen( pFolder->m_sName ) );
	pPacket->WriteString( pFolder->m_sName, false );

	for ( const auto& entry : pFolder->GetFolders() )
	{
		if ( CG2Packet* pChild = FolderToPacket( entry.second ) )
		{
			pPacket->WritePacket( pChild );
			pChild->Release();
		}
	}

	if ( uint32_t nFiles = pFolder->GetSharedCount( false ) )
	{
		pPacket->WritePacket( G2_PACKET_FILES, nFiles * 4u );

		for ( const auto& entry : pFolder->GetFiles() )
		{
			const CLibraryFile* pFile = entry.second;
			if ( pFile->IsShared() ) pPacket->WriteLongBE( pFile->m_nIndex );
		}
	}

	return pPacket;
}
