#include "StdAfx.h"
#include "HeadlessIPC.h"
#include "Shareaza.h"
#include <algorithm>
#include <deque>
#include <mutex>
#include <thread>
#include <vector>

namespace
{
#pragma pack(push, 1)
	struct IPCMessageHeader
	{
		char		m_szMagic[4];		// "SIPC"
		uint32_t	m_nCmd;
		char		m_szToken[64];		// 64 hex chars
		uint32_t	m_nPayloadBytes;
	};
#pragma pack(pop)

	const uint32_t IPC_MAX_PAYLOAD = 65536;

	std::mutex				g_oQueueLock;
	std::deque< std::pair< uint32_t, std::wstring > > g_oQueue;
	std::atomic< bool >		g_bRunning( false );
	bool					g_bServerStarted = false;
	std::thread				g_oServerThread;
	std::atomic< uv_async_t* >	g_pStopAsync = nullptr;
	std::string				g_sToken;
	std::wstring			g_sPipeName;

	bool GetHexRandom(std::string& sToken)
	{
		uint8_t oBytes[32] = {};
		if ( RAND_bytes( oBytes, sizeof( oBytes ) ) != 1 )
			return false;
		static const char szHex[] = "0123456789abcdef";
		sToken.resize( sizeof( oBytes ) * 2 );
		for ( size_t i = 0; i < sizeof( oBytes ); ++i )
		{
			sToken[ i * 2 ]		= szHex[ oBytes[ i ] >> 4 ];
			sToken[ i * 2 + 1 ]	= szHex[ oBytes[ i ] & 0xf ];
		}
		return true;
	}

	std::wstring GetTokenFilePath()
	{
		return GetShareazaAppDataPath() + L"\\Data\\Shareaza.ipc.token";
	}

	std::string TrimLine(const std::string& sLine)
	{
		const size_t nEnd = sLine.find_last_not_of( "\r\n" );
		return nEnd == std::string::npos ? std::string() : sLine.substr( 0, nEnd + 1 );
	}

	void LoadClientToken(std::wstring& sPipeName, std::string& sToken)
	{
		uv_file hFile;
		{ uv_fs_t oFs46 = {}; hFile = uv_fs_open( nullptr, &oFs46, RazaUtf16ToUtf8( GetTokenFilePath().c_str() ).c_str(), UV_FS_O_RDONLY, 0, nullptr ); uv_fs_req_cleanup( &oFs46 ); }
		if ( hFile == -1 )
			return;
		int64_t nSize;
		{ uv_fs_t oFs47 = {}; const int nRes47 = uv_fs_fstat( nullptr, &oFs47, hFile, nullptr ); nSize = nRes47 < 0 ? -1 : static_cast< int64_t >( oFs47.statbuf.st_size ); uv_fs_req_cleanup( &oFs47 ); }
		if ( nSize > 0 && nSize <= 4096 )
		{
			std::vector< char > oBuf( static_cast< size_t >( nSize ) );
			int64_t nRead;
			{ uv_fs_t oFs48 = {}; uv_buf_t oBuf48 = uv_buf_init( reinterpret_cast< char* >( oBuf.data() ), static_cast< unsigned int >( oBuf.size() ) ); nRead = ( (hFile) < 0 || (oBuf.size()) == 0 ) ? -1 : uv_fs_read( nullptr, &oFs48, hFile, &oBuf48, 1, 0, nullptr ); uv_fs_req_cleanup( &oFs48 ); }
			if ( nRead > 0 )
			{
				const std::string sAll( oBuf.data(), static_cast< size_t >( nRead ) );
				const size_t nFirst = sAll.find( '\n' );
				if ( nFirst != std::string::npos )
				{
					const std::string sLine1 = TrimLine( sAll.substr( 0, nFirst ) );
					const std::string sLine2 = TrimLine( sAll.substr( nFirst + 1 ) );
					sToken = sLine1;
					sPipeName = RazaUtf8ToUtf16( sLine2.c_str() );
				}
			}
		}
		{ uv_fs_t oFs49 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs49, hFile, nullptr ); uv_fs_req_cleanup( &oFs49 ); } }
	}

	void HandleIncomingMessage(const uint8_t* pData, uint32_t nBytes)
	{
		if ( pData == nullptr || nBytes < sizeof( IPCMessageHeader ) )
			return;

		IPCMessageHeader header = {};
		memcpy( &header, pData, sizeof( header ) );
		if ( memcmp( header.m_szMagic, "SIPC", 4 ) != 0 )
			return;

		uint8_t nDiff = 0;
		for ( size_t i = 0; i < sizeof( header.m_szToken ) && i < g_sToken.size(); ++i )
			nDiff |= (uint8_t)( header.m_szToken[ i ] ^ g_sToken[ i ] );
		if ( nDiff != 0 || g_sToken.size() != sizeof( header.m_szToken ) )
			return;

		if ( header.m_nPayloadBytes > IPC_MAX_PAYLOAD ||
			 nBytes - sizeof( header ) < header.m_nPayloadBytes )
			return;

		std::wstring sPayload;
		if ( header.m_nPayloadBytes >= sizeof( wchar_t ) )
		{
			sPayload.resize( header.m_nPayloadBytes / sizeof( wchar_t ) );
			memcpy( &sPayload[0], pData + sizeof( header ), header.m_nPayloadBytes );
		}

		if ( header.m_nCmd == IPC_SHUTDOWN )
		{
			theApp.RequestShutdown();
			return;
		}

		{
			std::lock_guard< std::mutex > oLock( g_oQueueLock );
			g_oQueue.emplace_back( header.m_nCmd, std::move( sPayload ) );
		}
		theApp.SignalMainThread();
	}

	void OnAlloc(uv_handle_t* /*handle*/, size_t nSuggested, uv_buf_t* pBuf)
	{
		pBuf->base = new char[ nSuggested ];
		pBuf->len = nSuggested;
	}
	void OnClientClosed(uv_handle_t* handle) { delete reinterpret_cast< uv_pipe_t* >( handle ); }
	void OnRead(uv_stream_t* pStream, ssize_t nRead, const uv_buf_t* pBuf)
	{
		if ( nRead > 0 )
			HandleIncomingMessage( reinterpret_cast< const uint8_t* >( pBuf->base ),
				static_cast< uint32_t >( nRead ) );
		delete[] pBuf->base;
		if ( nRead <= 0 ) uv_close( reinterpret_cast< uv_handle_t* >( pStream ), OnClientClosed );
	}
	void OnConnection(uv_stream_t* pServer, int nStatus)
	{
		if ( nStatus < 0 ) return;
		uv_pipe_t* pClient = new uv_pipe_t();
		uv_pipe_init( pServer->loop, pClient, 0 );
		if ( uv_accept( pServer, reinterpret_cast< uv_stream_t* >( pClient ) ) == 0 )
			uv_read_start( reinterpret_cast< uv_stream_t* >( pClient ), OnAlloc, OnRead );
		else
			uv_close( reinterpret_cast< uv_handle_t* >( pClient ), OnClientClosed );
	}
	void OnStop(uv_async_t* handle)
	{
		uv_loop_t* pLoop = handle->loop;
		uv_close( reinterpret_cast< uv_handle_t* >( handle ), nullptr );
		uv_walk( pLoop, []( uv_handle_t* h, void* ) {
			if ( ! uv_is_closing( h ) ) uv_close( h, nullptr );
		}, nullptr );
	}

	void ServerThread(void* /*pParam*/)
	{
		uv_loop_t oLoop = {};
		if ( uv_loop_init( &oLoop ) != 0 ) return;
		uv_pipe_t oServer = {};
		uv_async_t oStop = {};
		g_pStopAsync = &oStop;

		const std::string sUtf8Path = RazaUtf16ToUtf8( g_sPipeName.c_str() );
		uv_fs_t oReq = {};
		uv_fs_unlink( nullptr, &oReq, sUtf8Path.c_str(), nullptr );
		uv_fs_req_cleanup( &oReq );

		int nResult = uv_pipe_init( &oLoop, &oServer, 0 );
		if ( nResult == 0 )
			nResult = uv_pipe_bind( &oServer, sUtf8Path.c_str() );
		if ( nResult == 0 )
			nResult = uv_listen( reinterpret_cast< uv_stream_t* >( &oServer ), 16, OnConnection );
		if ( nResult == 0 )
			nResult = uv_async_init( &oLoop, &oStop, OnStop );

		if ( nResult == 0 )
			uv_run( &oLoop, UV_RUN_DEFAULT );
		else
		{
			uv_close( reinterpret_cast< uv_handle_t* >( &oServer ), nullptr );
			uv_run( &oLoop, UV_RUN_DEFAULT );
		}
		uv_loop_close( &oLoop );
		g_pStopAsync = nullptr;

		uv_fs_t oCleanup = {};
		uv_fs_unlink( nullptr, &oCleanup, sUtf8Path.c_str(), nullptr );
		uv_fs_req_cleanup( &oCleanup );
	}
}

bool HeadlessIPCStartServer()
{
	if ( g_bRunning.load() )
		return true;

	if ( ! GetHexRandom( g_sToken ) )
		return false;

	// 管道名使用令牌派生的不可预测后缀，消息体内再校验完整令牌。
	g_sPipeName = RazaIpcEndpointName( g_sToken );

	const std::wstring sPath = GetTokenFilePath();
	const std::string sContent = g_sToken + "\n" + RazaUtf16ToUtf8( g_sPipeName.c_str() ) + "\n";
	uv_file hFile;
	{ uv_fs_t oFs50 = {}; hFile = uv_fs_open( nullptr, &oFs50, RazaUtf16ToUtf8( sPath.c_str() ).c_str(), UV_FS_O_WRONLY | UV_FS_O_CREAT | UV_FS_O_TRUNC, 0644, nullptr ); uv_fs_req_cleanup( &oFs50 ); }
	if ( hFile == -1 )
		return false;
	int64_t nWritten;
	{ uv_fs_t oFs51 = {}; uv_buf_t oBuf51 = uv_buf_init( reinterpret_cast< char* >( const_cast< void* >( static_cast< const void* >( sContent.data() ) ) ), static_cast< unsigned int >( sContent.size() ) ); nWritten = ( (hFile) < 0 || (sContent.size()) == 0 ) ? -1 : uv_fs_write( nullptr, &oFs51, hFile, &oBuf51, 1, 0, nullptr ); uv_fs_req_cleanup( &oFs51 ); }
	{ uv_fs_t oFs52 = {}; if ( (hFile) >= 0 ) { uv_fs_close( nullptr, &oFs52, hFile, nullptr ); uv_fs_req_cleanup( &oFs52 ); } }
	if ( nWritten != static_cast< int64_t >( sContent.size() ) )
	{
		{ uv_fs_t oFs53 = {}; if ( sPath.c_str() ) { uv_fs_unlink( nullptr, &oFs53, RazaUtf16ToUtf8( sPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs53 ); } }
		return false;
	}

	g_bRunning.store( true );
	try
	{
		g_oServerThread = std::thread( ServerThread, nullptr );
	}
	catch ( ... )
	{
		g_bRunning.store( false );
		{ uv_fs_t oFs54 = {}; if ( sPath.c_str() ) { uv_fs_unlink( nullptr, &oFs54, RazaUtf16ToUtf8( sPath.c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs54 ); } }
		return false;
	}
	g_bServerStarted = true;
	return true;
}

void HeadlessIPCStopServer()
{
	if ( ! g_bServerStarted )
		return;
	g_bServerStarted = false;
	g_bRunning.store( false );
	for ( int i = 0; i < 20 && ! g_pStopAsync.load(); ++i )
		RazaSleep( 10 );
	if ( uv_async_t* pStop = g_pStopAsync.load() )
		uv_async_send( pStop );
	if ( g_oServerThread.joinable() )
		g_oServerThread.join();
	{ uv_fs_t oFs55 = {}; if ( GetTokenFilePath().c_str() ) { uv_fs_unlink( nullptr, &oFs55, RazaUtf16ToUtf8( GetTokenFilePath().c_str() ).c_str(), nullptr ); uv_fs_req_cleanup( &oFs55 ); } }
	{
		std::lock_guard< std::mutex > oLock( g_oQueueLock );
		g_oQueue.clear();
	}
}

struct RazaIpcSendState
{
	uv_loop_t oLoop = {};
	uv_pipe_t oPipe = {};
	uv_write_t oWrite = {};
	uv_buf_t oBuf = {};
	std::vector< uint8_t > oData;
	bool bDone = false;
	bool bOk = false;
};
static void OnIpcWrite(uv_write_t* pReq, int nStatus)
{
	RazaIpcSendState* pState = reinterpret_cast< RazaIpcSendState* >( pReq->data );
	pState->bOk = ( nStatus == 0 );
	uv_close( reinterpret_cast< uv_handle_t* >( &pState->oPipe ),
		[]( uv_handle_t* h ) { reinterpret_cast< RazaIpcSendState* >( h->data )->bDone = true; } );
}
static void OnIpcConnect(uv_connect_t* pReq, int nStatus)
{
	RazaIpcSendState* pState = reinterpret_cast< RazaIpcSendState* >( pReq->data );
	if ( nStatus != 0 )
	{
		pState->bOk = false;
		uv_close( reinterpret_cast< uv_handle_t* >( &pState->oPipe ),
			[]( uv_handle_t* h ) { reinterpret_cast< RazaIpcSendState* >( h->data )->bDone = true; } );
		return;
	}
	pState->oWrite.data = pState;
	uv_write( &pState->oWrite, reinterpret_cast< uv_stream_t* >( &pState->oPipe ),
		&pState->oBuf, 1, OnIpcWrite );
}

bool HeadlessIPCSend(uint32_t nCmd, const std::wstring& sPayload)
{
	std::wstring sPipeName;
	std::string sToken;
	LoadClientToken( sPipeName, sToken );
	if ( sPipeName.empty() || sToken.size() != 64 )
		return false;

	if ( sPayload.size() * sizeof( wchar_t ) > IPC_MAX_PAYLOAD )
		return false;

	std::vector< uint8_t > oMessage( sizeof( IPCMessageHeader ) + sPayload.size() * sizeof( wchar_t ) );
	IPCMessageHeader header = {};
	memcpy( header.m_szMagic, "SIPC", 4 );
	header.m_nCmd = nCmd;
	memcpy( header.m_szToken, sToken.c_str(), 64 );
	header.m_nPayloadBytes = (uint32_t)( sPayload.size() * sizeof( wchar_t ) );
	memcpy( oMessage.data(), &header, sizeof( header ) );
	if ( ! sPayload.empty() )
		memcpy( oMessage.data() + sizeof( header ), sPayload.data(), header.m_nPayloadBytes );

	RazaIpcSendState oState;
	oState.oData = std::move( oMessage );
	oState.oBuf = uv_buf_init( reinterpret_cast< char* >( oState.oData.data() ),
		static_cast< unsigned int >( oState.oData.size() ) );
	if ( uv_loop_init( &oState.oLoop ) != 0 ||
		 uv_pipe_init( &oState.oLoop, &oState.oPipe, 0 ) != 0 )
		return false;
	oState.oPipe.data = &oState;
	uv_connect_t oConnect = {};
	oConnect.data = &oState;
	uv_pipe_connect( &oConnect, &oState.oPipe,
		RazaUtf16ToUtf8( sPipeName.c_str() ).c_str(), OnIpcConnect );
	uv_run( &oState.oLoop, UV_RUN_DEFAULT );
	const bool bOk = oState.bOk;
	uv_loop_close( &oState.oLoop );
	return bOk;
}

bool HeadlessIPCPop(uint32_t& nCmd, std::wstring& sPayload)
{
	std::lock_guard< std::mutex > oLock( g_oQueueLock );
	if ( g_oQueue.empty() )
		return false;
	nCmd = g_oQueue.front().first;
	sPayload = std::move( g_oQueue.front().second );
	g_oQueue.pop_front();
	return true;
}
