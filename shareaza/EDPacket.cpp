#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "Buffer.h"
#include "EDClient.h"
#include "EDClients.h"
#include "EDNeighbour.h"
#include "EDPacket.h"
#include "Kademlia.h"
#include "Network.h"
#include "Schema.h"
#include "SharedFile.h"
#include "XML.h"
#include "ZLibWarp.h"

CEDPacket::CEDPacketPool CEDPacket::POOL;

// Packet Types

class CEDPacketTypes
{
public:
	inline CEDPacketTypes() throw()
	{
		static const struct
		{
			uint8_t	nType;
			uint8_t	nProtocol;							// ED2K_PROTOCOL_EDONKEY or ED2K_PROTOCOL_EMULE
			bool	bServer;							// TRUE : client <-> server, FALSE : client <-> client
			bool	bUDP;								// TRUE: UDP, FALSE: TCP
			const wchar_t*	pszName;
		}
		pszTypes[] =
		{
		// Client - Server, Local (TCP)
			{ ED2K_C2S_LOGINREQUEST,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"LoginRequest" },
			{ ED2K_C2S_GETSERVERLIST,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"GetServerList" },
			{ ED2K_C2S_OFFERFILES,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"ShareFiles" },
			{ ED2K_C2S_SEARCHREQUEST,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"SearchRequest" },
			{ ED2K_C2S_SEARCHUSER,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"Browse" },
			{ ED2K_C2S_GETSOURCES,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"FindSource" },
			{ ED2K_C2S_CALLBACKREQUEST,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"PushRequest" },
			{ ED2K_C2S_MORERESULTS,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"MoreResults" },
			{ ED2K_S2C_REJECTED,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"Rejected" },
			{ ED2K_S2C_SERVERMESSAGE,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"ServerMessage" },
			{ ED2K_S2C_IDCHANGE,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"IdChange" },
			{ ED2K_S2C_SERVERLIST,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"ServerList" },
			{ ED2K_S2C_SEARCHRESULTS,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"SearchResults" },
			{ ED2K_S2C_FOUNDSOURCES,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"FoundSources" },
			{ ED2K_S2C_SERVERSTATUS,		ED2K_PROTOCOL_EDONKEY,	true,	false,	L"ServerStatus" },
			{ ED2K_S2C_SERVERIDENT,			ED2K_PROTOCOL_EDONKEY,	true,	false,	L"ServerIdent" },
			{ ED2K_S2C_CALLBACKREQUESTED,	ED2K_PROTOCOL_EDONKEY,	true,	false,	L"PushAnswer" },

		// Client - Server, Global (UDP)
			{ ED2K_C2SG_SERVERSTATUSREQUEST,ED2K_PROTOCOL_EDONKEY,	true,	true,	L"StatusRequest" },
			{ ED2K_S2CG_SERVERSTATUS,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"ServerStatus" },
			{ ED2K_C2SG_SEARCHREQUEST,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"SearchRequest" },
			{ ED2K_C2SG_SEARCHREQUEST2,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"SearchRequest2" },
			{ ED2K_C2SG_SEARCHREQUEST3,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"SearchRequest3" },
			{ ED2K_S2CG_SEARCHRESULT,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"SearchResult" },
			{ ED2K_C2SG_GETSOURCES,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"FindSource" },
			{ ED2K_C2SG_GETSOURCES2,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"FindSource2" },
			{ ED2K_S2CG_FOUNDSOURCES,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"FoundSources" },
			{ ED2K_C2SG_CALLBACKREQUEST,	ED2K_PROTOCOL_EDONKEY,	true,	true,	L"PushRequest" },
			{ ED2K_S2CG_CALLBACKFAIL,		ED2K_PROTOCOL_EDONKEY,	true,	true,	L"PushFail" },
			{ ED2K_C2SG_LIST_REQ,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"ListRequest" },
			{ ED2K_S2CG_LIST_RES,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"ListAnswer" },
			{ ED2K_C2SG_DESC_REQ,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"InfoRequest" },
			{ ED2K_S2CG_DESC_RES,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"InfoAnswer" },
			{ ED2K_C2SG_LIST_REQ2,			ED2K_PROTOCOL_EDONKEY,	true,	true,	L"ListRequest2" },

		// Client - Client, TCP
			{ ED2K_C2C_HELLO,				ED2K_PROTOCOL_EDONKEY,	false,	false,	L"Hello" },
			{ ED2K_C2C_HELLOANSWER,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"HelloAnswer" },
			{ ED2K_C2C_FILEREQUEST,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"FileRequest" },
			{ ED2K_C2C_FILEREQANSWER,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"FileName" },
			{ ED2K_C2C_FILENOTFOUND,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"FileNotFound" },
			{ ED2K_C2C_FILESTATUS,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"FileStatus" },
			{ ED2K_C2C_QUEUEREQUEST,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"EnqueueMe" },
			{ ED2K_C2C_QUEUERELEASE,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"DequeueMe" },
			{ ED2K_C2C_QUEUERANK,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"QueueRank" },
			{ ED2K_C2C_STARTUPLOAD,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"StartUpload" },
			{ ED2K_C2C_FINISHUPLOAD,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"UploadFinished" },
			{ ED2K_C2C_REQUESTPARTS,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"RequestFrag" },
			{ ED2K_C2C_SENDINGPART,			ED2K_PROTOCOL_EDONKEY,	false,	false,	L"Fragment" },
			{ ED2K_C2C_FILESTATUSREQUEST,	ED2K_PROTOCOL_EDONKEY,	false,	false,	L"GetStatus" },
			{ ED2K_C2C_HASHSETREQUEST,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"GetHashset" },
			{ ED2K_C2C_HASHSETANSWER,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"Hashset" },
			{ ED2K_C2C_ASKSHAREDFILES,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"BrowseFiles" },
			{ ED2K_C2C_ASKSHAREDFILESANSWER,ED2K_PROTOCOL_EDONKEY,	false,	false,	L"BrowseFilesAnswer" },
			{ ED2K_C2C_MESSAGE,				ED2K_PROTOCOL_EDONKEY,	false,	false,	L"Message" },
			{ ED2K_C2C_ASKSHAREDDIRS,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"BrowseDirs" },
			{ ED2K_C2C_ASKSHAREDDIRSANSWER,	ED2K_PROTOCOL_EDONKEY,	false,	false,	L"BrowseDirsAnswer" },
			{ ED2K_C2C_ASKSHAREDDIRSDENIED,	ED2K_PROTOCOL_EDONKEY,	false,	false,	L"BrowseDirsDenied" },
			{ ED2K_C2C_VIEWSHAREDDIR,		ED2K_PROTOCOL_EDONKEY,	false,	false,	L"ViewDirs" },
			{ ED2K_C2C_VIEWSHAREDDIRANSWER,	ED2K_PROTOCOL_EDONKEY,	false,	false,	L"ViewDirsAnswer" },

		// eMule Client - Client, TCP
			{ ED2K_C2C_EMULEINFO,			ED2K_PROTOCOL_EMULE,	false,	false,	L"eMuleInfo" },
			{ ED2K_C2C_EMULEINFOANSWER,		ED2K_PROTOCOL_EMULE,	false,	false,	L"eMuleInfoAnswer" },
			{ ED2K_C2C_COMPRESSEDPART,		ED2K_PROTOCOL_EMULE,	false,	false,	L"CompFragment" },
			{ ED2K_C2C_QUEUERANKING,		ED2K_PROTOCOL_EMULE,	false,	false,	L"QueueRanking" },
			{ ED2K_C2C_FILEDESC,			ED2K_PROTOCOL_EMULE,	false,	false,	L"FileDescription" },
			{ ED2K_C2C_REQUESTSOURCES,		ED2K_PROTOCOL_EMULE,	false,	false,	L"RequestSources" },
			{ ED2K_C2C_ANSWERSOURCES,		ED2K_PROTOCOL_EMULE,	false,	false,	L"Sources" },
			{ ED2K_C2C_REQUESTPREVIEW,		ED2K_PROTOCOL_EMULE,	false,	false,	L"RequestPreview" },
			{ ED2K_C2C_PREVIEWANWSER,		ED2K_PROTOCOL_EMULE,	false,	false,	L"Preview" },
			{ ED2K_C2C_COMPRESSEDPART_I64,	ED2K_PROTOCOL_EMULE,	false,	false,	L"CompFragment64" },
			{ ED2K_C2C_REQUESTPARTS_I64,	ED2K_PROTOCOL_EMULE,	false,	false,	L"RequestFrag64" },
			{ ED2K_C2C_SENDINGPART_I64,		ED2K_PROTOCOL_EMULE,	false,	false,	L"Fragment64" },

		// Client - Client, UDP
			{ ED2K_C2C_UDP_REASKFILEPING,	ED2K_PROTOCOL_EMULE,	false,	true,	L"Re-AskFile" },
			{ ED2K_C2C_UDP_REASKACK,		ED2K_PROTOCOL_EMULE,	false,	true,	L"Re-AskAnswer" },
			{ ED2K_C2C_UDP_FILENOTFOUND,	ED2K_PROTOCOL_EMULE,	false,	true,	L"FileNotFound" },
			{ ED2K_C2C_UDP_QUEUEFULL,		ED2K_PROTOCOL_EMULE,	false,	true,	L"QueueFull" },
			{ ED2K_C2C_UDP_REASKCALLBACKUDP,  ED2K_PROTOCOL_EMULE,	false,	true,	L"Re-AskCallback" },
			{ ED2K_C2C_UDP_DIRECTCALLBACKREQ, ED2K_PROTOCOL_EMULE,	false,	true,	L"DirectCallback" },
			{ ED2K_C2C_UDP_PORTTEST,		ED2K_PROTOCOL_EMULE,	false,	true,	L"PortTest" }
		};

		// Phase 3: InitHashTable → reserve（unordered_map 支持）
		m_oTypes.reserve( std::size( pszTypes ) );

		for ( int32_t i = 0; i < std::size( pszTypes ); ++i )
		{
			m_oTypes[ static_cast< uint32_t >( pszTypes[ i ].nType | ( pszTypes[ i ].nProtocol << 8 ) )
				| ( static_cast< uint32_t >( pszTypes[ i ].bUDP | ( pszTypes[ i ].bServer << 8 ) ) << 16 ) ] = pszTypes[ i ].pszName;
		}
	}

	inline std::wstring GetAt(uint8_t nType, uint8_t nProtocol, bool bUDP, bool bServer) const throw()
	{
		// Phase 3: CMap Lookup → find/end（找不到才用默认值）
		const uint8_t nKeyProto = ( bServer && nProtocol == ED2K_PROTOCOL_EMULE ) ? ED2K_PROTOCOL_EDONKEY : nProtocol;
		const uint32_t nKey = static_cast< uint32_t >( nType | ( nKeyProto << 8 ) )
			| ( static_cast< uint32_t >( bUDP | ( bServer << 8 ) ) << 16 );
		auto it = m_oTypes.find( nKey );
		if ( it != m_oTypes.end() )
			return it->second;
		std::wstring sType;
		sType = std::format( L"0x{:02x}-0x{:02x}",  nType,  nProtocol  );
		return sType;
	}

private:
	// Phase 3: CMap<DWORD, CString> → std::unordered_map（DWORD 有默认 hash）
	std::unordered_map< uint32_t, std::wstring > m_oTypes;
};

static const CEDPacketTypes PacketTypes;

//////////////////////////////////////////////////////////////////////
// CEDPacket construction

CEDPacket::CEDPacket()
	: CPacket		( PROTOCOL_ED2K )
	, m_nEdProtocol	( 0 )
	, m_nType		( 0 )
	, m_bDeflate	( false )
{
}

CEDPacket::~CEDPacket()
{
}

void CEDPacket::Reset()
{
	CPacket::Reset();

	m_nEdProtocol	= 0;
	m_nType			= 0;
	m_bDeflate		= false;
}

//////////////////////////////////////////////////////////////////////
// CEDPacket length prefixed strings

std::wstring CEDPacket::ReadEDString(bool bUnicode)
{
	uint16_t nLen = ReadShortLE();
	if ( bUnicode )
		return ReadStringUTF8( nLen );
	else
		return ReadStringASCII( nLen );
}

void CEDPacket::WriteEDString(const wchar_t* psz, bool bUnicode)
{
	if ( bUnicode )
	{
		uint16_t nLen = (uint16_t)GetStringLenUTF8( psz );
		WriteShortLE( nLen );
		WriteStringUTF8( psz, false );
	}
	else
	{
		uint16_t nLen = (uint16_t)GetStringLen( psz );
		WriteShortLE( nLen );
		WriteString( psz, false );
	}
}

void CEDPacket::WriteLongEDString(const wchar_t* psz, bool bUnicode)
{
	if ( bUnicode )
	{
		uint32_t nLen = GetStringLenUTF8( psz );
		WriteLongLE( nLen );
		WriteStringUTF8( psz, false );
	}
	else
	{
		uint32_t nLen = GetStringLen( psz );
		WriteLongLE( nLen );
		WriteString( psz, false );
	}
}

void CEDPacket::WriteFile(const CShareazaFile* pShareazaFile, uint64_t nSize,
	const CEDClient* pClient, const CEDNeighbour* pServer, bool bPartial)
{
	assert( ( pClient && ! pServer ) || ( ! pClient && pServer ) );

	const CLibraryFile* pFile = bPartial ?
		nullptr : static_cast< const CLibraryFile* >( pShareazaFile );

	bool bDeflate = ( pServer && ( pServer->m_nTCPFlags & ED2K_SERVER_TCP_DEFLATE ) != 0 );
	bool bUnicode = ( pServer && ( pServer->m_nTCPFlags & ED2K_SERVER_TCP_UNICODE ) != 0 ) ||
		( pClient && pClient->m_bEmUnicode );
	bool bSmlTags = ( pServer && ( pServer->m_nTCPFlags & ED2K_SERVER_TCP_SMALLTAGS ) != 0 ) ||
		( pClient != nullptr );

	// Send the file hash
	Write( pShareazaFile->m_oED2K );

	// Send client ID + port
	uint32_t nClientID;
	uint16_t nClientPort;
	if ( pServer )
	{
		// If we have a 'new' ed2k server
		if ( bDeflate )
		{
			if ( bPartial )
			{
				// Partial file
				nClientID = 0xFCFCFCFC;
				nClientPort = 0xFCFC;
			}
			else
			{
				// Complete file
				nClientID = 0xFBFBFBFB;
				nClientPort = 0xFBFB;
			}
		}
		else
		{
			nClientID = pServer->GetID();
			nClientPort = ntohs( Network.m_pHost.sin_port );
		}
	}
	else
	{
		nClientID = pClient ? pClient->GetID() : 0;
		nClientPort = ntohs( Network.m_pHost.sin_port );
	}
	WriteLongLE( nClientID );
	WriteShortLE( nClientPort );

	// Load metadata
	std::wstring strType, strTitle, strArtist, strAlbum, strCodec;
	uint32_t nBitrate = 0, nLength = 0;
	uint8_t nRating = 0;
	if ( bSmlTags && pFile )
	{
		if ( pFile->m_pSchema && pFile->m_pSchema->m_sDonkeyType.length() )
		{
			// File type
			strType = pFile->m_pSchema->m_sDonkeyType;

			if ( pFile->m_pMetadata )
			{
				// Title
				if ( pFile->m_pMetadata->GetAttributeValue( L"title" ).length() )
					strTitle = pFile->m_pMetadata->GetAttributeValue( L"title" );

				if ( pFile->IsSchemaURI( CSchema::uriAudio ) )
				{
					// Artist
					if ( pFile->m_pMetadata->GetAttributeValue( L"artist" ).length() )
						strArtist = pFile->m_pMetadata->GetAttributeValue( L"artist" );

					// Album
					if ( pFile->m_pMetadata->GetAttributeValue( L"album" ).length() )
						strAlbum = pFile->m_pMetadata->GetAttributeValue( L"album" );

					// Bitrate
					if ( pFile->m_pMetadata->GetAttributeValue( L"bitrate" ).length() )
						std::swscanf( pFile->m_pMetadata->GetAttributeValue( L"bitrate" ).c_str(), L"%lu", &nBitrate );

					// Length
					if ( pFile->m_pMetadata->GetAttributeValue( L"seconds" ).length() )
						std::swscanf( pFile->m_pMetadata->GetAttributeValue( L"seconds" ).c_str(), L"%lu", &nLength );
				}
				else if ( pFile->IsSchemaURI( CSchema::uriVideo ) )
				{
					// Codec
					if ( pFile->m_pMetadata->GetAttributeValue( L"codec" ).length() )
						strCodec = pFile->m_pMetadata->GetAttributeValue( L"codec" );

					// Length
					if ( pFile->m_pMetadata->GetAttributeValue( L"minutes" ).length() )
					{
						double nMins = 0.0;
						std::swscanf( pFile->m_pMetadata->GetAttributeValue( L"minutes" ).c_str(), L"%lf", &nMins );
						nLength = (uint32_t)( nMins * (double)60 );	// Convert to seconds
					}
				}
			}
		}

		// File rating
		if ( pFile->m_nRating )
			nRating = (uint8_t)std::min( pFile->m_nRating, 5 );
	}

	// Set the number of tags present
	uint32_t nTags = 2; // File name and size are always present
	if ( nSize > MAX_SIZE_32BIT ) nTags++;
	if ( pClient ) nTags += 2; //3;
	if ( strType.length() ) nTags++;
	if ( strTitle.length() ) nTags++;
	if ( strArtist.length() ) nTags++;
	if ( strAlbum.length() ) nTags++;
	if ( nBitrate )	 nTags++;
	if ( nLength ) nTags++;
	if ( strCodec.length() )  nTags++;
	if ( nRating )  nTags++;
	WriteLongLE( nTags );

	// Filename
	CEDTag( ED2K_FT_FILENAME, pShareazaFile->m_sName.c_str() ).Write( this, bUnicode, bSmlTags );

	// File size
	CEDTag( ED2K_FT_FILESIZE, (uint32_t)nSize ).Write( this, bUnicode, bSmlTags );
	if ( nSize > MAX_SIZE_32BIT )
		CEDTag( ED2K_FT_FILESIZE_HI,(uint32_t)( nSize >> 32 ) ).Write( this, bUnicode, bSmlTags );

	// Sources

	// Complete sources
	if ( pClient )
		CEDTag( ED2K_FT_COMPLETE_SOURCES, 1ull ).Write( this, bUnicode, bSmlTags );

	// Last seen
	if ( pClient )
	{
		const uint64_t nLastSeenComplete = 0;
		CEDTag( ED2K_FT_LASTSEENCOMPLETE, nLastSeenComplete ).Write( this, bUnicode, bSmlTags );
	}

	// File type
	if ( strType.length() )
		CEDTag( ED2K_FT_FILETYPE, strType.c_str() ).Write( this, bUnicode, bSmlTags );

	// Title
	if ( strTitle.length() )
		CEDTag( ED2K_FT_TITLE, strTitle.c_str() ).Write( this, bUnicode, bSmlTags );

	// Artist
	if ( strArtist.length() )
		CEDTag( ED2K_FT_ARTIST, strArtist.c_str() ).Write( this, bUnicode, bSmlTags );

	// Album
	if ( strAlbum.length() )
		CEDTag( ED2K_FT_ALBUM, strAlbum.c_str() ).Write( this, bUnicode, bSmlTags );

	// Bitrate
	if ( nBitrate )
		CEDTag( ED2K_FT_BITRATE, nBitrate ).Write( this, bUnicode, bSmlTags );

	// Length
	if ( nLength )
		CEDTag( ED2K_FT_LENGTH, nLength ).Write( this, bUnicode, bSmlTags );

	// Codec
	if ( strCodec.length() )
		CEDTag( ED2K_FT_CODEC, strCodec.c_str() ).Write( this, bUnicode, bSmlTags );

	// File rating
	if ( nRating )
		CEDTag( ED2K_FT_FILERATING, nRating ).Write( this, bUnicode, bSmlTags );
}

//////////////////////////////////////////////////////////////////////
// CEDPacket buffers

void CEDPacket::ToBuffer(CBuffer* pBuffer, bool bTCP)
{
	// ZLIB compress if available
	if ( m_bDeflate )
	{
		m_bDeflate = false;
		Deflate();
	}

	if ( bTCP )
	{
		ED2K_TCP_HEADER pHeader = { m_nEdProtocol, m_nLength + 1, m_nType };
		pBuffer->Add( &pHeader, sizeof(pHeader) );
		pBuffer->Add( m_pBuffer, m_nLength );
	}
	else
	{
		ED2K_UDP_HEADER pHeader = { m_nEdProtocol, m_nType };
		pBuffer->Add( &pHeader, sizeof(pHeader) );
		pBuffer->Add( m_pBuffer, m_nLength );
	}
}

CEDPacket* CEDPacket::ReadBuffer(CBuffer* pBuffer)
{
	if ( pBuffer->m_nLength < sizeof( ED2K_TCP_HEADER ) ) return nullptr;
	ED2K_TCP_HEADER* pHeader = reinterpret_cast<ED2K_TCP_HEADER*>(pBuffer->m_pBuffer);
	if ( pHeader->nProtocol != ED2K_PROTOCOL_EDONKEY &&
		 pHeader->nProtocol != ED2K_PROTOCOL_EMULE &&
		 pHeader->nProtocol != ED2K_PROTOCOL_EMULE_PACKED ) return nullptr;
	if ( pBuffer->m_nLength - sizeof(*pHeader) + 1 < pHeader->nLength ) return nullptr;
	CEDPacket* pPacket = CEDPacket::New( pHeader );
	pBuffer->Remove( sizeof(*pHeader) + pHeader->nLength - 1 );
	if ( pPacket->Inflate() )
		return pPacket;
	pPacket->Release();
	return nullptr;
}

//////////////////////////////////////////////////////////////////////
// CEDPacket compression

bool CEDPacket::Deflate()
{
	if ( m_nEdProtocol != ED2K_PROTOCOL_EDONKEY &&
		 m_nEdProtocol != ED2K_PROTOCOL_EMULE )
		 return false;

	uint32_t nOutput = 0;
	uint8_t* pOutput = CZLib::Compress( m_pBuffer, m_nLength, &nOutput );
	if ( ! pOutput )
		return false;

	if ( nOutput >= m_nLength )
	{
		delete [] pOutput;
		return false;
	}

	m_nEdProtocol = ED2K_PROTOCOL_EMULE_PACKED;

	delete [] m_pBuffer;
	m_pBuffer = pOutput;
	m_nLength = nOutput;
	m_nBuffer = nOutput;
	m_nPosition = 0;

	return true;
}

bool CEDPacket::Inflate()
{
	if ( m_nEdProtocol != ED2K_PROTOCOL_EMULE_PACKED &&
		 m_nEdProtocol != ED2K_PROTOCOL_KAD_PACKED &&
		 m_nEdProtocol != ED2K_PROTOCOL_REVCONNECT_PACKED )
		return true;

	uint32_t nOutput = 0;
	uint8_t* pOutput = CZLib::Decompress( m_pBuffer, m_nLength, &nOutput );
	if ( ! pOutput )
		return false;

	switch ( m_nEdProtocol )
	{
	case ED2K_PROTOCOL_EMULE_PACKED:
		m_nEdProtocol = ED2K_PROTOCOL_EMULE;
		break;
	case ED2K_PROTOCOL_KAD_PACKED:
		m_nEdProtocol = ED2K_PROTOCOL_KAD;
		break;
	case ED2K_PROTOCOL_REVCONNECT_PACKED:
		m_nEdProtocol = ED2K_PROTOCOL_REVCONNECT;
		break;
	}

	delete [] m_pBuffer;
	m_pBuffer = pOutput;
	m_nLength = nOutput;
	m_nBuffer = nOutput;
	m_nPosition = 0;

	return true;
}

//////////////////////////////////////////////////////////////////////
// CEDPacket debug tools

std::wstring CEDPacket::GetType() const
{
	const bool bServer = ( m_nNeighbourUnique != 0 ) || ( m_bUDP && m_nEdProtocol == ED2K_PROTOCOL_EDONKEY );
	return PacketTypes.GetAt( m_nType, m_nEdProtocol, m_bUDP, bServer );
}

std::wstring CEDPacket::ToASCII() const
{
	std::wstring strOutput;

	const bool bServer = ( m_nNeighbourUnique != 0 ) || ( m_bUDP && m_nEdProtocol == ED2K_PROTOCOL_EDONKEY );
	if ( bServer )
	{
		if ( m_bUDP )
		{
			switch ( m_nType )
			{
			case ED2K_C2SG_SERVERSTATUSREQUEST:
				if ( m_nLength >= 4 )
				{
					const uint32_t& nChallenge = *(const uint32_t*)( m_pBuffer );
					strOutput = std::format( L"id: 0x{:08x}",  nChallenge  );
				}
				break;

			case ED2K_S2CG_SERVERSTATUS:
				if ( m_nLength >= 4 )
				{
					const uint32_t& nChallenge = *(const uint32_t*)( m_pBuffer );
					strOutput = std::format( L"id: 0x{:08x}",  nChallenge  );
					if ( m_nLength >= 12 )
					{
						const uint32_t& nUsers = *(const uint32_t*)( m_pBuffer + 4 );
						const uint32_t& nFiles = *(const uint32_t*)( m_pBuffer + 8 );
						strOutput += std::format( L", users: {}, files: {}", nUsers, nFiles );
						if ( m_nLength >= 16 )
						{
							const uint32_t& nMaxUsers = *(const uint32_t*)( m_pBuffer + 12 );
							strOutput += std::format( L", max users: {}", nMaxUsers );
							if ( m_nLength >= 24 )
							{
								const uint32_t& nSoftLimit = *(const uint32_t*)( m_pBuffer + 16 );
								const uint32_t& nHardLimit = *(const uint32_t*)( m_pBuffer + 20 );
								strOutput += std::format( L", soft limit: {}, hard limit: {}", nSoftLimit, nHardLimit );
								if ( m_nLength >= 28 )
								{
									const uint32_t& nUDPFlags = *(const uint32_t*)( m_pBuffer + 24 );
									strOutput += std::format( L", udp flags: {}", GetED2KServerUDPFlags( nUDPFlags ).c_str() );
									if ( m_nLength >= 32 )
									{
										const uint32_t& nLowID = *(const uint32_t*)( m_pBuffer + 28 );
										strOutput += std::format( L", low id: {}", nLowID );
										if ( m_nLength >= 40 )
										{
											const uint16_t& nUDPPort = *(const uint16_t*)( m_pBuffer + 32 );
											const uint16_t& nTCPPort = *(const uint16_t*)( m_pBuffer + 34 );
											const uint32_t& nKey = *(const uint32_t*)( m_pBuffer + 36 );
											strOutput += std::format( L", udp obf.port: {}, tcp obf.port: {}, server key: 0x{:08x}", nUDPPort, nTCPPort, nKey );
										}
									}
								}
							}
						}
					}
				}
				break;

			case ED2K_S2CG_SEARCHRESULT:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount + 4 + 2 + 4 )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)( m_pBuffer ));
					const in_addr& nID = *(const in_addr*)( m_pBuffer+ Hashes::Ed2kHash::byteCount );
					const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 4 );
					strOutput += std::format( L"hash: {}, id: {}, port: {}, tags: {}", oMD4.toString().c_str(), nID.s_addr, nPort,
						CEDTag::ToString( m_pBuffer + Hashes::Ed2kHash::byteCount + 4 + 2, m_nLength - ( Hashes::Ed2kHash::byteCount + 4 + 2 ) ) );
				}
				break;

			case ED2K_C2SG_GETSOURCES2:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount + 4 )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					const uint32_t& nSize = *(const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
					if ( nSize == 0 && m_nLength >= Hashes::Ed2kHash::byteCount + 4 + 8 )
					{
						const uint64_t& nSize64 = *(const uint64_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 4 );
						strOutput = std::format( L"hash: {}, size: {}",  oMD4.toString().c_str(),  nSize64  );
					}
					else
						strOutput = std::format( L"hash: {}, size: {}",  oMD4.toString().c_str(),  nSize  );
				}
				break;

			case ED2K_C2SG_GETSOURCES:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					strOutput = std::format( L"hash: {}",  oMD4.toString().c_str()  );
				}
				break;

			case ED2K_S2CG_FOUNDSOURCES:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount + 1 )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					const uint8_t& nCount = *(const uint8_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
					strOutput = std::format( L"hash: {}, number: {}",  oMD4.toString().c_str(),  nCount  );
					if ( nCount && m_nLength >= Hashes::Ed2kHash::byteCount + 1 + 4 + 2 )
					{
						const in_addr& nID = *(const in_addr*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 1 );
						const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 1 + 4 );
						strOutput += std::format( L" -> id: {}, port: {}", nID.s_addr, nPort );
					}
				}
				break;
			}
		}
		else
		{
			switch ( m_nType )
			{
			case ED2K_C2S_LOGINREQUEST:
				if ( m_nLength >= Hashes::Guid::byteCount + 4 + 2 + 4 )
				{
					const Hashes::Guid oGUID( *(const Hashes::Guid::RawStorage*)( m_pBuffer ));
					const uint32_t& nClientID = *(const uint32_t*)( m_pBuffer + Hashes::Guid::byteCount );
					const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Guid::byteCount + 4 );
					strOutput = std::format( L"guid: {}, id: {}, port: {}, tags: {}",  oGUID.toString().c_str(),  nClientID,  nPort, 
						CEDTag::ToString( m_pBuffer + Hashes::Guid::byteCount + 4 + 2, m_nLength - ( Hashes::Guid::byteCount + 4 + 2 ) )  );
				}
				break;

			case ED2K_S2C_SERVERIDENT:
				if ( m_nLength >= Hashes::Guid::byteCount + 4 + 2 + 4 )
				{
					const Hashes::Guid oGUID( *(const Hashes::Guid::RawStorage*)( m_pBuffer ));
					const in_addr& nIP = *(const in_addr*)( m_pBuffer + Hashes::Guid::byteCount );
					const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Guid::byteCount + 4 );
					strOutput = std::format( L"guid: {}, address: {}:{}, tags: {}",  oGUID.toString().c_str(),  WideFromAscii( inet_ntoa( nIP  ) ).c_str(),  nPort, 
						CEDTag::ToString( m_pBuffer + Hashes::Guid::byteCount + 4 + 2, m_nLength - ( Hashes::Guid::byteCount + 4 + 2 ) )  );
				}
				break;

			case ED2K_C2S_CALLBACKREQUEST:
				if ( m_nLength >= 4 )
				{
					const uint32_t& nID = *(const uint32_t*)( m_pBuffer );
					strOutput = std::format( L"id: {}",  nID  );
				}
				break;

			case ED2K_S2C_CALLBACKREQUESTED:
				if ( m_nLength >= 4 + 2 )
				{
					const in_addr& nIP = *(const in_addr*)( m_pBuffer );
					const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + 4 );
					strOutput = std::format( L"address: {}:{}",  WideFromAscii( inet_ntoa( nIP  ) ).c_str(),  nPort  );
				}
				break;

			case ED2K_C2S_GETSOURCES:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					strOutput = std::format( L"hash: {}",  oMD4.toString().c_str()  );
				}
				break;

			case ED2K_S2C_FOUNDSOURCES:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount + 1 )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					const uint8_t& nCount = *(const uint8_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
					strOutput = std::format( L"hash: {}, number: {}",  oMD4.toString().c_str(),  nCount  );
					if ( nCount && m_nLength >= Hashes::Ed2kHash::byteCount + 1 + 4 + 2 )
					{
						const in_addr& nID = *(const in_addr*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 1 );
						const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 1 + 4 );
						strOutput += std::format( L" -> id: {}, port: {}", nID.s_addr, nPort );
					}
				}
				break;

			case ED2K_S2C_IDCHANGE:
				if ( m_nLength >= 4 )
				{
					const uint32_t& nClientID = *(const uint32_t*)( m_pBuffer );
					strOutput = std::format( L"new id: {}",  nClientID  );
					if ( m_nLength >= 8 )
					{
						const uint32_t& nFlags = *(const uint32_t*)( m_pBuffer + 4 );
						strOutput += std::format( L", tcp flags: {}", GetED2KServerTCPFlags( nFlags ).c_str() );
						if ( m_nLength >= 12 )
						{
							const uint32_t& nTCPPort = *(const uint32_t*)( m_pBuffer + 8 );
							strOutput += std::format( L", tcp port: {}", nTCPPort );
							if ( m_nLength >= 16 )
							{
								const uint32_t& nIP = *(const uint32_t*)( m_pBuffer + 12 );
								strOutput += std::format( L", client ip: {}", nIP );
							}
						}
					}
				}
				break;

			case ED2K_S2C_SERVERLIST:
				if ( m_nLength >= 1 )
				{
					const uint8_t& nCount = *(const uint8_t*)( m_pBuffer );
					strOutput = std::format( L"count: {}",  nCount  );
				}
				break;

			case ED2K_S2C_SERVERMESSAGE:
				if ( m_nLength >= 4 )
				{
					const uint16_t& nLen = *(const uint16_t*)( m_pBuffer );
					strOutput = std::format( L"\"{}\" ({} bytes)",  UTF8Decode( (char*)m_pBuffer + 2, nLen ).c_str(),  nLen  );
				}
				break;

			case ED2K_S2C_SEARCHRESULTS:
			case ED2K_C2S_OFFERFILES:
				if ( m_nLength >= 4 )
				{
					const uint32_t& nCount = *(uint32_t*)( m_pBuffer );
					strOutput = std::format( L"number: {}",  nCount  );
					if ( nCount && m_nLength >= 4 + Hashes::Ed2kHash::byteCount + 4 + 2 + 4 )
					{
						// First hit only
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)( m_pBuffer + 4 ));
						const in_addr& nID = *(const in_addr*)( m_pBuffer + 4 + Hashes::Ed2kHash::byteCount );
						const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + 4 + Hashes::Ed2kHash::byteCount + 4 );
						strOutput += std::format( L" -> hash: {}, id: {}, port: {}, tags: {}{}", oMD4.toString().c_str(), nID.s_addr, nPort,
							CEDTag::ToString( m_pBuffer + 4 + Hashes::Ed2kHash::byteCount + 4 + 2, m_nLength - ( 4 + Hashes::Ed2kHash::byteCount + 4 + 2 ) ),
							( nCount > 1 ) ? L"..." : L"" );
					}
				}
				break;

			case ED2K_S2C_SERVERSTATUS:
				if ( m_nLength >= 4 + 4 )
				{
					const uint32_t& nUsers = *(const uint32_t*)( m_pBuffer );
					const uint32_t& nFiles = *(const uint32_t*)( m_pBuffer + 4 );
					strOutput = std::format( L"users: {}, files: {}",  nUsers,  nFiles  );
				}
				break;
			}
		}
	}
	else
	{
		if ( m_bUDP )
		{
			switch ( m_nType )
			{
			case ED2K_C2C_UDP_REASKFILEPING:
				if ( m_nLength >= Hashes::Ed2kHash::byteCount )
				{
					const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
					strOutput = std::format( L"hash: {}",  oMD4.toString().c_str()  );
				}
				break;

			case ED2K_C2C_UDP_REASKACK:
				if ( m_nLength >= 2 + 2 )
				{
					const uint16_t& position = *(const uint16_t*)( m_pBuffer );
					const uint16_t& length = *(const uint16_t*)( m_pBuffer + 2 );
					strOutput = std::format( L"position: {}, length: {}",  position,  length  );
				}
				break;
			}
		}
		else
		{
			if ( m_nEdProtocol == ED2K_PROTOCOL_EDONKEY )
			{
				switch ( m_nType )
				{
				case ED2K_C2C_HELLO:
					if ( m_nLength >= 1 + Hashes::Guid::byteCount + 4 + 2 + 4 )
					{
						const Hashes::Guid oGUID( *(const Hashes::Guid::RawStorage*)(m_pBuffer + 1) );
						const uint32_t& nClientID = *(const uint32_t*)( m_pBuffer + 1 + Hashes::Guid::byteCount );
						const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + 1 + Hashes::Guid::byteCount + 4 );
						strOutput = std::format( L"guid: {}, id: {}, port: {}, tags: {}",  oGUID.toString().c_str(),  nClientID,  nPort, 
							CEDTag::ToString( m_pBuffer + 1 + Hashes::Guid::byteCount + 4 + 2, m_nLength - ( 1 + Hashes::Guid::byteCount + 4 + 2 ) )  );
					}
					break;

				case ED2K_C2C_HELLOANSWER:
					if ( m_nLength >= Hashes::Guid::byteCount + 4 + 2 + 4 + 2 + 4 )
					{
						const Hashes::Guid oGUID( *(const Hashes::Guid::RawStorage*)(m_pBuffer) );
						const uint32_t& nClientID = *(const uint32_t*)( m_pBuffer + Hashes::Guid::byteCount );
						const uint16_t& nPort = *(const uint16_t*)( m_pBuffer + Hashes::Guid::byteCount + 4 );
						const in_addr& nServerIP = *(const in_addr*)( m_pBuffer + m_nLength - 2 - 4 );
						const uint16_t& nServerPort = *(const uint16_t*)( m_pBuffer + m_nLength - 2 );
						strOutput = std::format( L"guid: {}, id: {}, port: {}, tags: {}, server: {}:{}",  oGUID.toString().c_str(),  nClientID,  nPort, 
							CEDTag::ToString( m_pBuffer + Hashes::Guid::byteCount + 4 + 2, m_nLength - ( Hashes::Guid::byteCount + 4 + 2 ) ), 
							WideFromAscii( inet_ntoa( nServerIP  ) ).c_str(),  nServerPort  );
					}
					break;

				case ED2K_C2C_MESSAGE:
				case ED2K_C2C_VIEWSHAREDDIR:
				case ED2K_C2C_VIEWSHAREDDIRANSWER:
					if ( m_nLength >= 2 )
					{
						const uint16_t& nLen = *(const uint16_t*)( m_pBuffer );
						if ( m_nLength >= 2u + nLen )
						{
							strOutput = std::format( L"\"{}\" ({} bytes)",  UTF8Decode( (char*)m_pBuffer + 2, nLen ).c_str(),  nLen  );
						}
					}
					break;

				case ED2K_C2C_FILEREQANSWER:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 2 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint16_t& nLen = *(const uint16_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						if ( m_nLength >= Hashes::Ed2kHash::byteCount + 2u + nLen )
						{
							strOutput = std::format( L"hash: {}, name: \"{}\" ({} bytes)",  oMD4.toString().c_str(),  UTF8Decode( (char*)m_pBuffer + Hashes::Ed2kHash::byteCount + 2, nLen ).c_str(),  nLen  );
						}
					}
					break;

				case ED2K_C2C_FILENOTFOUND:
				case ED2K_C2C_FILEREQUEST:
				case ED2K_C2C_QUEUEREQUEST:
				case ED2K_C2C_FILESTATUSREQUEST:
				case ED2K_C2C_HASHSETREQUEST:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						strOutput = std::format( L"hash: {}",  oMD4.toString().c_str()  );
					}
					break;

				case ED2K_C2C_FILESTATUS:
				case ED2K_C2C_HASHSETANSWER:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 2 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint16_t& nBlocks = *(const uint16_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						strOutput = std::format( L"hash: {}, blocks: {}",  oMD4.toString().c_str(),  nBlocks  );
					}
					break;

				case ED2K_C2C_ASKSHAREDFILESANSWER:
				case ED2K_C2C_ASKSHAREDDIRSANSWER:
				case ED2K_C2C_QUEUERANK:
					if ( m_nLength >= 4 )
					{
						const uint32_t& nCount = *(const uint32_t*)( m_pBuffer );
						strOutput = std::format( L"number: {}",  nCount  );
					}
					break;

				case ED2K_C2C_REQUESTPARTS:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 4 * 6 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint32_t* offset = (const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						strOutput = std::format( L"hash: {}, offsets: {}-{}, {}-{}, {}-{}",  oMD4.toString().c_str(),  offset[0],  offset[3],  offset[1],  offset[4],  offset[2],  offset[5]  );
					}
					break;

				case ED2K_C2C_SENDINGPART:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 4 * 2 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint32_t* offset = (const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						strOutput = std::format( L"hash: {}, offsets: {}, length: {} bytes",  oMD4.toString().c_str(),  offset[0],  offset[1] - offset[0]  );
					}
					break;
				}
			}
			else if ( m_nEdProtocol == ED2K_PROTOCOL_EMULE )
			{
				switch ( m_nType )
				{
				case ED2K_C2C_EMULEINFO:
				case ED2K_C2C_EMULEINFOANSWER:
					if ( m_nLength >= 1 + 1 + 4 )
					{
						const uint8_t& nVers = *(const uint8_t*)( m_pBuffer );
						const uint8_t& nProto = *(const uint8_t*)( m_pBuffer + 1 );
						strOutput = std::format( L"version: {}, protocol: {}, tags: {}",  nVers,  nProto, 
							CEDTag::ToString( m_pBuffer + 1 + 1, m_nLength - ( 1 + 1 ) )  );
					}
					break;

				case ED2K_C2C_QUEUERANKING:
					if ( m_nLength >= 2 + 2 )
					{
						const uint16_t& position = *(const uint16_t*)( m_pBuffer );
						const uint16_t& length = *(const uint16_t*)( m_pBuffer + 2 );
						strOutput = std::format( L"position: {}, length: {}",  position,  length  );
					}
					break;

				case ED2K_C2C_FILEDESC:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 2 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint16_t& nLen = *(const uint16_t*)( m_pBuffer + 16 );
						if ( m_nLength >= Hashes::Ed2kHash::byteCount + 2 + nLen )
						{
							strOutput = std::format( L"hash: {}, desc: \"{}\" ({} bytes)",  oMD4.toString().c_str(),  UTF8Decode( (char*)m_pBuffer + 16 + 2, nLen ).c_str(),  nLen  );
						}
					}
					break;

				case ED2K_C2C_REQUESTSOURCES:
				case ED2K_C2C_REQUESTPREVIEW:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						strOutput = std::format( L"hash: {}",  oMD4.toString().c_str()  );
					}
					break;

				case ED2K_C2C_REQUESTPARTS_I64:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 8 * 6 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint64_t* offset = (const uint64_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						strOutput = std::format( L"hash: {}, offsets: {}-{}, {}-{}, {}-{}",  oMD4.toString().c_str(),  offset[0],  offset[3],  offset[1],  offset[4],  offset[2],  offset[5]  );
					}
					break;

				case ED2K_C2C_COMPRESSEDPART:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 4 + 4 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint32_t& offset = *(const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						const uint32_t& length = *(const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 4 );
						strOutput = std::format( L"hash: {}, offset: {}, length: {} bytes",  oMD4.toString().c_str(),  offset,  length  );
					}
					break;

				case ED2K_C2C_COMPRESSEDPART_I64:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 8 + 4 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint64_t& offset = *(const uint64_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						const uint32_t& length = *(const uint32_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount + 8 );
						strOutput = std::format( L"hash: {}, offset: {}, length: {} bytes",  oMD4.toString().c_str(),  offset,  length  );
					}
					break;

				case ED2K_C2C_SENDINGPART_I64:
					if ( m_nLength >= Hashes::Ed2kHash::byteCount + 8 * 2 )
					{
						const Hashes::Ed2kHash oMD4( *(const Hashes::Ed2kHash::RawStorage*)m_pBuffer );
						const uint64_t* offset = (const uint64_t*)( m_pBuffer + Hashes::Ed2kHash::byteCount );
						strOutput = std::format( L"hash: {}, offsets: {}, length: {} bytes",  oMD4.toString().c_str(),  offset[0],  offset[1] - offset[0]  );
					}
					break;
				}
			}
		}
	}

	return strOutput.empty() ? CPacket::ToASCII() :strOutput;
}

#ifdef _DEBUG

void CEDPacket::Debug(const wchar_t* pszReason) const
{
	if ( m_nType == ED2K_C2C_SENDINGPART ) return;
	if ( m_nType == ED2K_C2C_HASHSETANSWER ) return;
	if ( m_nType == ED2K_C2C_COMPRESSEDPART ) return;

	std::wstring strOutput;
	strOutput = std::format( L"[ED2K] {} Proto: 0x{:x} Type: {}",  pszReason,  int32_t( m_nEdProtocol ),  GetType().c_str()  );
	CPacket::Debug( strOutput.c_str() );
}

#endif // _DEBUG

//////////////////////////////////////////////////////////////////////
// CEDTag construction

CEDTag::CEDTag()
	: m_nType	( ED2K_TAG_NULL )
	, m_nKey	( 0 )
	, m_nValue	( 0 )
{
}

CEDTag::CEDTag(const CEDTag& t)
	: m_nType	( t.m_nType )
	, m_sKey	( t.m_sKey )
	, m_nKey	( t.m_nKey )
	, m_sValue	( t.m_sValue )
	, m_nValue	( t.m_nValue )
	, m_oValue	( t.m_oValue )
{
}

CEDTag::CEDTag(uint8_t nKey, const Hashes::Ed2kHash& oHash)
	: m_nType	( ED2K_TAG_HASH )
	, m_nKey	( nKey )
	, m_nValue	( 0 )
	, m_oValue	( oHash )
{
}

CEDTag::CEDTag(uint8_t nKey, uint64_t nValue)
	: m_nType	( ED2K_TAG_INT )
	, m_nKey	( nKey )
	, m_nValue	( nValue )
{
}

CEDTag::CEDTag(uint8_t nKey, const wchar_t* pszValue)
	: m_nType	( ED2K_TAG_STRING )
	, m_nKey	( nKey )
	, m_nValue	( 0 )
	, m_sValue	( pszValue )
{
}

CEDTag::CEDTag(const wchar_t* pszKey, uint64_t nValue)
	: m_nType	( ED2K_TAG_INT )
	, m_sKey	( pszKey )
	, m_nKey	( 0 )
	, m_nValue	( nValue )
{
}

CEDTag::CEDTag(const wchar_t* pszKey, const wchar_t* pszValue)
	: m_nType	( ED2K_TAG_STRING )
	, m_sKey	( pszKey )
	, m_nKey	( 0 )
	, m_nValue	( 0 )
	, m_sValue	( pszValue )
{
}

CEDTag& CEDTag::Assign(const CEDTag& t)
{
	m_nType = t.m_nType;
	m_sKey = t.m_sKey;
	m_nKey = t.m_nKey;
	m_sValue = t.m_sValue;
	m_nValue = t.m_nValue;
	m_oValue = t.m_oValue;
	return *this;
}

//////////////////////////////////////////////////////////////////////
// CEDTag operations

void CEDTag::Clear()
{
	m_nType		= ED2K_TAG_NULL;
	m_nKey		= 0;
	m_nValue	= 0;
	m_sKey.clear();
	m_sValue.clear();
	m_oValue.clear();
}

std::wstring CEDTag::ToString() const
{
	std::wstring strOutput;

	strOutput = std::format( L"[0x{:02x}]{{",  m_nType  );

	if ( m_sKey.empty() )
	{
		switch ( m_nKey )
		{
		case ED2K_CT_NAME:
			strOutput += L"name";
			break;

		case ED2K_FT_FILESIZE:
			strOutput += L"size";

		case ED2K_FT_DESCRIPTION:
			strOutput += L"info";
			break;

		case ED2K_FT_SOURCES:
			strOutput += L"sources";
			break;

		case ED2K_FT_COMPLETE_SOURCES:
			strOutput += L"complete";
			break;

		case ED2K_CT_VERSION:
			strOutput += L"version";
			break;

		case ED2K_CT_UDPPORTS:
			strOutput += L"ports";
			break;

		case ED2K_CT_FEATUREVERSIONS:
			strOutput += L"features1";
			break;

		case ED2K_CT_MOREFEATUREVERSIONS:
			strOutput += L"features2";
			break;

		case ED2K_CT_SOFTWAREVERSION:
			strOutput += L"client";
			break;

		case ED2K_CT_SERVER_FLAGS:
			strOutput += L"flags";
			break;

		default:
			strOutput += std::format( L"0x{:02x}", m_nKey );
		}
	}
	else
		strOutput +=  m_sKey;

	strOutput += L'=';

	switch ( m_nType )
	{
	case ED2K_TAG_HASH:
		strOutput += m_oValue.toString();
		break;

	case ED2K_TAG_STRING:
		strOutput += L'\"' + m_sValue + L'\"';
		break;

	case ED2K_TAG_INT:
		if ( m_nKey == 0xFB )
			strOutput += std::format( L"{}.{}.{}.{}",
				(uint8_t)( ( m_nValue >> 17 ) & 0x7f ),
				(uint8_t)( ( m_nValue >> 10 ) & 0x7f ),
				(uint8_t)( ( m_nValue >> 7  ) & 0x07 ),
				(uint8_t)(   m_nValue         & 0x7f ) );
		else
			strOutput += std::to_wstring( m_nValue );
		break;
	}

	strOutput += L"} ";

	return strOutput;
}

std::wstring CEDTag::ToString(const uint8_t* pData, uint32_t nLength)
{
	std::wstring strOutput;
	if ( pData && nLength )
	{
		if ( CEDPacket* pTempPacket = CEDPacket::New( (uint8_t)0 ) )
		{
			pTempPacket->Write( pData, nLength );
			for ( uint32_t nTags = pTempPacket->ReadLongLE(); nTags > 0 && pTempPacket->GetRemaining() > 1; --nTags )
			{
				CEDTag pTag;
				if ( ! pTag.Read( pTempPacket, true ) )
					break;
				strOutput += pTag.ToString();
			}
			pTempPacket->Release();
		}
	}
	return strOutput;
}

//////////////////////////////////////////////////////////////////////
// CEDTag write to packet

void CEDTag::Write(CEDPacket* pPacket, bool bUnicode, bool bSmallTags)
{
	uint32_t nPos = pPacket->m_nLength;

	pPacket->WriteByte( m_nType );

	if ( ! m_sKey.empty() )
	{
		pPacket->WriteEDString( m_sKey.c_str(), bUnicode );
	}
	else
	{
		if ( ! bSmallTags ) pPacket->WriteShortLE( 1 );
		pPacket->WriteByte( m_nKey );
	}

	if ( m_nType == ED2K_TAG_STRING )
	{
		if ( bSmallTags )// If we're supporting small tags
		{
			int32_t nLength;
			if ( bUnicode )
				nLength = pPacket->GetStringLenUTF8( m_sValue.c_str() );
			else
				nLength = pPacket->GetStringLen( m_sValue.c_str() );

			if ( ( nLength <= 16 ) )
			{
				// We should use a 'short' string tag
				// Correct the packet type
				pPacket->m_pBuffer[nPos] = uint8_t( 0x80 | ( ( ED2K_TAG_SHORTSTRING - 1 ) + nLength ) );

				// Write the string
				if ( bUnicode )
					pPacket->WriteStringUTF8( m_sValue.c_str(), false );
				else
					pPacket->WriteString( m_sValue.c_str(), false );
			}
			else
			{	// We should use a normal string tag
				// Correct the packet type
				pPacket->m_pBuffer[nPos] = 0x80 | ED2K_TAG_STRING ;

				// Write the string
				pPacket->WriteEDString( m_sValue.c_str(), bUnicode );
			}
		}
		else
		{
			// Write the string
			pPacket->WriteEDString( m_sValue.c_str(), bUnicode );
		}
	}
	else if ( m_nType == ED2K_TAG_INT )
	{
		if ( bSmallTags )// If we're supporting small tags
		{	// Use a short tag
			if ( m_nValue <= 0xFF )
			{	// Use a 8 bit int
				pPacket->m_pBuffer[nPos] = 0x80 | ED2K_TAG_UINT8;
				// Write a byte
				pPacket->WriteByte( (uint8_t)m_nValue );
			}
			else if ( m_nValue <= 0xFFFF )
			{	// Use a 16 bit int
				pPacket->m_pBuffer[nPos] = 0x80 | ED2K_TAG_UINT16;
				// Write a word
				pPacket->WriteShortLE( (uint16_t)m_nValue );
			}
			else if ( m_nValue <= 0xFFFFFFFF )
			{	// Use a 32 bit int
				pPacket->m_pBuffer[nPos] = 0x80 | ED2K_TAG_INT;
				// Write a DWORD
				pPacket->WriteLongLE( (uint32_t)m_nValue );
			}
			else
			{	// Use a 64 bit int
				pPacket->m_pBuffer[nPos] = 0x80 | ED2K_TAG_UINT64;
				// Write a QWORD
				pPacket->WriteInt64( m_nValue );
			}
		}
		else
		{	// Use a normal int
			assert( m_nValue <= 0xFFFFFFFF );
			// Write a DWORD
			pPacket->WriteLongLE( (uint32_t)m_nValue );
		}
	}
	else
	{
		assert( false ); // Unsupported tag
	}
}

//////////////////////////////////////////////////////////////////////
// CEDTag read from packet

bool CEDTag::Read(CEDPacket* pPacket, bool bUnicode)
{
	uint16_t nLen;

	Clear();

	if ( pPacket->GetRemaining() < 3 ) return false;

	m_nType = pPacket->ReadByte();

	if ( m_nType & 0x80 )
	{
		m_nType &= 0x7F;
		nLen = 1;
	}
	else
	{
		nLen = pPacket->ReadShortLE();
	}

	if ( pPacket->GetRemaining() < nLen ) return false;

	if ( nLen == 1 )
	{
		m_nKey = pPacket->ReadByte();
	}
	else if ( nLen > 1 )
	{
		if ( bUnicode )
			m_sKey = pPacket->ReadStringUTF8( nLen );
		else
			m_sKey = pPacket->ReadStringASCII( nLen );
	}

	switch ( m_nType )
	{
	case ED2K_TAG_HASH:
		if ( pPacket->GetRemaining() < 16 ) return false;
		pPacket->Read( &m_oValue[ 0 ], Hashes::Ed2kHash::byteCount );
		m_oValue.validate();
		break;

	case ED2K_TAG_STRING:
		if ( pPacket->GetRemaining() < 2 ) return false;
		nLen = pPacket->ReadShortLE();
		if ( pPacket->GetRemaining() < nLen ) return false;
		if ( bUnicode )
			m_sValue = pPacket->ReadStringUTF8( nLen );
		else
			m_sValue = pPacket->ReadStringASCII( nLen );
		break;

	case ED2K_TAG_BLOB:
		if ( pPacket->GetRemaining() < 4 ) return false;
		{
			uint32_t nLenBlob = pPacket->ReadLongLE();
			if ( pPacket->GetRemaining() < nLenBlob ) return false;
			m_sValue = pPacket->ReadStringASCII( nLenBlob );
		}
		break;

	case ED2K_TAG_INT:
		if ( pPacket->GetRemaining() < 4 ) return false;
		m_nValue = pPacket->ReadLongLE();
		break;

	case ED2K_TAG_FLOAT:
		if ( pPacket->GetRemaining() < 4 ) return false;
		m_nValue = pPacket->ReadLongLE();
		break;

	case ED2K_TAG_UINT16:
		if ( pPacket->GetRemaining() < 2 ) return false;
		m_nValue = pPacket->ReadShortLE();
		m_nType = ED2K_TAG_INT;
		break;

	case ED2K_TAG_UINT8:
		if ( pPacket->GetRemaining() < 1 ) return false;
		m_nValue = pPacket->ReadByte();
		m_nType = ED2K_TAG_INT;
		break;

	case ED2K_TAG_UINT64:
		if ( pPacket->GetRemaining() < 1 ) return false;
		m_nValue = pPacket->ReadInt64();
		m_nType = ED2K_TAG_INT;
		break;

	default:
		if ( m_nType >= ED2K_TAG_SHORTSTRING && m_nType <= ED2K_TAG_SHORTSTRING + 15 )
		{
			nLen = m_nType - ( ED2K_TAG_SHORTSTRING - 1 );
			m_nType = ED2K_TAG_STRING;
			if ( pPacket->GetRemaining() < nLen ) return false;
			if ( bUnicode )
				m_sValue = pPacket->ReadStringUTF8( nLen );
			else
				m_sValue = pPacket->ReadStringASCII( nLen );
		}
		else
		{
			return false;
		}
	}

	return true;
}

//////////////////////////////////////////////////////////////////////
// CEDTag read from file

static uint32_t ReadNativeFile(uv_file hFile, void* pBuffer, uint32_t nCount)
{
	int64_t nRead;
	{ uv_fs_t oFs35 = {}; uv_buf_t oBuf35 = uv_buf_init( reinterpret_cast< char* >( pBuffer ), static_cast< unsigned int >( nCount ) ); nRead = ( (hFile) < 0 || (nCount) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs35, hFile, &oBuf35, 1, -1, nullptr ); uv_fs_req_cleanup( &oFs35 ); }
	return nRead > 0 ? static_cast< uint32_t >( nRead ) : 0;
}

bool CEDTag::Read(uv_file hFile)
{
	uint16_t nLen;

	Clear();

	if ( ReadNativeFile( hFile, &m_nType, sizeof(m_nType) ) != sizeof(m_nType) )
		return false;

	if ( m_nType & 0x80 )
	{
		m_nType &= 0x7F;
		nLen = 1;
	}
	else
	{
		if ( ReadNativeFile( hFile, &nLen, sizeof(nLen) ) != sizeof(nLen) )
			return false;
	}

	if ( nLen == 1 )
	{
		if ( ReadNativeFile( hFile, &m_nKey, sizeof(m_nKey) ) != sizeof(m_nKey) )
			return false;
	}
	else if ( nLen > 1 )
	{
		std::vector< char > psz( nLen + 1 );
		if ( ! psz.data() )
			return false;
		if ( ReadNativeFile( hFile, psz.data(), nLen ) != nLen )
			return false;
		psz[ nLen ] = 0;
		m_sKey = WideFromAscii( psz.data() );
	}

	switch ( m_nType )
	{
	case ED2K_TAG_HASH:
		if ( ReadNativeFile( hFile, &m_oValue[ 0 ], Hashes::Ed2kHash::byteCount ) != Hashes::Ed2kHash::byteCount )
			return false;
		m_oValue.validate();
		break;

	case ED2K_TAG_STRING:
		if ( ReadNativeFile( hFile, &nLen, sizeof(nLen) ) != sizeof(nLen) )
			return false;
		{
			std::vector< char > psz( nLen );
			if ( ! psz.data() )
				return false;
			if ( ReadNativeFile( hFile, psz.data(), nLen ) != nLen )
				return false;
			m_sValue = UTF8Decode( psz.data(), nLen );
		}
		break;

	case ED2K_TAG_BLOB:
		{
			uint32_t nBlolbLen;
			if ( ReadNativeFile( hFile, &nBlolbLen, sizeof(nBlolbLen) ) != sizeof(nBlolbLen) )
				return false;
			std::vector< char > psz( nBlolbLen );
			if ( ! psz.data() )
				return false;
			if ( ReadNativeFile( hFile, psz.data(), nBlolbLen ) != nBlolbLen )
				return false;
			std::memcpy( ( m_sValue.resize( std::max( size_t( ( nBlolbLen + 1 ) / sizeof( wchar_t ) ), m_sValue.size() ) ), &m_sValue[0] ), psz.data(), nBlolbLen );
			m_sValue.resize( ( nBlolbLen + 1 ) / sizeof( wchar_t ) );
		}
		break;

	case ED2K_TAG_INT:
	case ED2K_TAG_FLOAT:
		{
			uint32_t nValue;
			if ( ReadNativeFile( hFile, &nValue, sizeof(nValue) ) != sizeof(nValue) )
				return false;
			m_nValue = nValue;
		}
		break;

	case ED2K_TAG_UINT16:
		{
			uint16_t nValue;
			if ( ReadNativeFile( hFile, &nValue, sizeof(nValue) ) != sizeof(nValue) )
				return false;
			m_nValue = nValue;
			m_nType = ED2K_TAG_INT;
		}
		break;

	case ED2K_TAG_UINT8:
		{
			uint8_t nValue;
			if ( ReadNativeFile( hFile, &nValue, sizeof(nValue) ) != sizeof(nValue) )
				return false;
			m_nValue = nValue;
			m_nType = ED2K_TAG_INT;
		}
		break;

	case ED2K_TAG_UINT64:
		if ( ReadNativeFile( hFile, &m_nValue, sizeof(m_nValue) ) != sizeof(m_nValue) )
			return false;
		m_nType = ED2K_TAG_INT;
		break;

	default:
		if ( m_nType >= ED2K_TAG_SHORTSTRING && m_nType <= ED2K_TAG_SHORTSTRING + 15 )
		{
			// Calculate length of short string
			nLen = m_nType - ( ED2K_TAG_SHORTSTRING - 1 );
			m_nType = ED2K_TAG_STRING;
			std::vector< char > psz( nLen );
			if ( ! psz.data() )
				return false;
			if ( ReadNativeFile( hFile, psz.data(), nLen ) != nLen )
				return false;
			m_sValue = UTF8Decode( psz.data(), nLen );
		}
		else
		{
			return false;
		}
	}

	return true;
}

bool CEDPacket::OnPacket(const sockaddr_in* pHost)
{

	switch ( m_nEdProtocol )
	{
	case ED2K_PROTOCOL_EDONKEY:
	case ED2K_PROTOCOL_EMULE:
		return EDClients.OnPacket( pHost, this );

	case ED2K_PROTOCOL_KAD:
		return Kademlia.OnPacket( pHost, this );

	case ED2K_PROTOCOL_REVCONNECT:
		// TODO: Implement RevConnect KAD
		#ifdef _DEBUG
			 Debug( L"RevConnect KAD not implemented." );
		#endif
		break;

	default:
		;
	}

	return false;
}
