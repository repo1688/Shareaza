#include "StdAfx.h"
#include "HeadlessIPC.h"
#include "Shareaza.h"

#include <bcrypt.h>
#include <sddl.h>
#include <algorithm>
#include <deque>
#include <mutex>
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
	HANDLE					g_hStopEvent = NULL;
	HANDLE					g_hServerThread = NULL;
	std::string				g_sToken;
	std::wstring			g_sPipeName;

	bool GetHexRandom(std::string& sToken)
	{
		uint8_t oBytes[32] = {};
		if ( ! BCRYPT_SUCCESS( BCryptGenRandom( NULL, oBytes, sizeof( oBytes ), BCRYPT_USE_SYSTEM_PREFERRED_RNG ) ) )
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

	std::wstring GetCurrentUserSidString()
	{
		HANDLE hToken = NULL;
		if ( ! OpenProcessToken( GetCurrentProcess(), TOKEN_QUERY, &hToken ) )
			return std::wstring();

		DWORD nSize = 0;
		GetTokenInformation( hToken, TokenUser, NULL, 0, &nSize );
		std::vector< uint8_t > oBuf( nSize );
		BOOL bOk = GetTokenInformation( hToken, TokenUser, oBuf.data(), nSize, &nSize );
		CloseHandle( hToken );
		if ( ! bOk )
			return std::wstring();

		TOKEN_USER* pUser = reinterpret_cast< TOKEN_USER* >( oBuf.data() );
		LPWSTR pszSid = NULL;
		if ( ! ConvertSidToStringSidW( pUser->User.Sid, &pszSid ) )
			return std::wstring();
		std::wstring sResult( pszSid );
		LocalFree( pszSid );
		return sResult;
	}

	PSECURITY_DESCRIPTOR CreateCurrentUserSDDL()
	{
		const std::wstring sSid = GetCurrentUserSidString();
		if ( sSid.empty() )
			return NULL;

		const std::wstring sSddl = L"D:P(A;;GA;;;" + sSid + L")";
		PSECURITY_DESCRIPTOR pSD = NULL;
		ULONG nSize = 0;
		if ( ! ConvertStringSecurityDescriptorToSecurityDescriptorW(
				sSddl.c_str(), SDDL_REVISION_1, &pSD, &nSize ) )
			return NULL;
		return pSD;
	}

	std::wstring GetTokenFilePath()
	{
		return GetShareazaAppDataPath() + L"\\Data\\Shareaza.ipc.token";
	}

	void LoadClientToken(std::wstring& sPipeName, std::string& sToken)
	{
#if ! defined(_WIN32)
		// POSIX UTF-8 path/fopen; token file stores plain UTF-8 lines.
		FILE* pFile = fopen( RazaUtf16ToUtf8( GetTokenFilePath().c_str() ).c_str(), "r" );
		if ( pFile == NULL )
			return;
		char szToken[ 128 ] = {};
		char szPipe[ 512 ] = {};
		if ( fgets( szToken, std::size( szToken ), pFile ) &&
			 fgets( szPipe, std::size( szPipe ), pFile ) )
		{
			std::wstring sLine1 = RazaUtf8ToUtf16( szToken );
			while ( ! sLine1.empty() && ( sLine1.back() == L'\n' || sLine1.back() == L'\r' ) )
				sLine1.pop_back();
			sToken.assign( sLine1.begin(), sLine1.end() );
			std::wstring sLine2 = RazaUtf8ToUtf16( szPipe );
			while ( ! sLine2.empty() && ( sLine2.back() == L'\n' || sLine2.back() == L'\r' ) )
				sLine2.pop_back();
			sPipeName = sLine2;
		}
		fclose( pFile );
		return;
#endif
		FILE* pFile = _wfopen( GetTokenFilePath().c_str(), L"r, ccs=UTF-8" );
		if ( pFile == NULL )
			return;
		wchar_t szToken[ 128 ] = {};
		wchar_t szPipe[ 512 ] = {};
		if ( fgetws( szToken, std::size( szToken ), pFile ) &&
			 fgetws( szPipe, std::size( szPipe ), pFile ) )
		{
			std::wstring sLine1( szToken );
			while ( ! sLine1.empty() && ( sLine1.back() == L'\n' || sLine1.back() == L'\r' ) )
				sLine1.pop_back();
			sToken.assign( sLine1.begin(), sLine1.end() );
			std::wstring sLine2( szPipe );
			while ( ! sLine2.empty() && ( sLine2.back() == L'\n' || sLine2.back() == L'\r' ) )
				sLine2.pop_back();
			sPipeName = sLine2;
		}
		fclose( pFile );
	}

	BOOL WaitOverlappedWithStop(HANDLE hEvent, HANDLE hPipe, uint32_t dwTimeoutMs)
	{
		// 轮询停止事件，避免停止时无限期阻塞在内核等待上。
		const uint32_t nStep = 100;
		for ( uint32_t nElapsed = 0; nElapsed < dwTimeoutMs; nElapsed += nStep )
		{
			if ( ! g_bRunning.load() )
			{
				CancelIoEx( hPipe, NULL );
				return FALSE;
			}
			DWORD nRes = WaitForSingleObject( hEvent, std::min( nStep, dwTimeoutMs - nElapsed ) );
			if ( nRes == WAIT_OBJECT_0 )
				return TRUE;
		}
		CancelIoEx( hPipe, NULL );
		return FALSE;
	}

	void HandleIncomingMessage(const uint8_t* pData, uint32_t nBytes)
	{
		if ( pData == NULL || nBytes < sizeof( IPCMessageHeader ) )
			return;

		IPCMessageHeader header = {};
		memcpy( &header, pData, sizeof( header ) );
		if ( memcmp( header.m_szMagic, "SIPC", 4 ) != 0 )
			return;

		uint8_t nDiff = 0;
		for ( size_t i = 0; i < sizeof( header.m_szToken ) && i < g_sToken.size(); ++i )
			nDiff |= (uint8_t)( header.m_szToken[ i ] ^ g_sToken[ i ] );
		if ( nDiff != 0 || g_sToken.size() != sizeof( header.m_szToken ) )
		{
			return;
		}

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

	static HANDLE CreatePipeInstance(PSECURITY_DESCRIPTOR pSD, LPSECURITY_ATTRIBUTES pSA)
	{
		return CreateNamedPipeW( g_sPipeName.c_str(),
			PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED,
			PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
			PIPE_UNLIMITED_INSTANCES,
			sizeof( IPCMessageHeader ) + IPC_MAX_PAYLOAD,
			sizeof( IPCMessageHeader ) + IPC_MAX_PAYLOAD,
			0, pSD ? pSA : NULL );
	}

	unsigned __stdcall ServerThread(void* /*pParam*/)
	{
		SECURITY_ATTRIBUTES sa = {};
		PSECURITY_DESCRIPTOR pSD = CreateCurrentUserSDDL();
		sa.nLength = sizeof( sa );
		sa.lpSecurityDescriptor = pSD;
		sa.bInheritHandle = FALSE;

		std::vector< uint8_t > oBuffer( sizeof( IPCMessageHeader ) + IPC_MAX_PAYLOAD );

		HANDLE hPipe = CreatePipeInstance( pSD, &sa );
		while ( g_bRunning.load() )
		{
			if ( hPipe == INVALID_HANDLE_VALUE )
			{
				Sleep( 100 );
				hPipe = CreatePipeInstance( pSD, &sa );
				continue;
			}

			OVERLAPPED ovConn = {};
			ovConn.hEvent = CreateEvent( NULL, TRUE, FALSE, NULL );
			BOOL bConnected = ConnectNamedPipe( hPipe, &ovConn );
			if ( ! bConnected && GetLastError() == ERROR_IO_PENDING )
			{
				if ( WaitOverlappedWithStop( ovConn.hEvent, hPipe, INFINITE ) )
				{
					DWORD nDummy = 0;
					bConnected = GetOverlappedResult( hPipe, &ovConn, &nDummy, FALSE );
				}
			}
			else if ( ! bConnected && GetLastError() == ERROR_PIPE_CONNECTED )
			{
				bConnected = TRUE;
			}

			if ( bConnected && g_bRunning.load() )
			{
				OVERLAPPED ovRead = {};
				ovRead.hEvent = CreateEvent( NULL, TRUE, FALSE, NULL );
				DWORD nRead = 0;
				BOOL bPending = ReadFile( hPipe, oBuffer.data(), (DWORD)oBuffer.size(), &nRead, &ovRead );
				if ( ! bPending && GetLastError() == ERROR_IO_PENDING )
				{
					if ( WaitOverlappedWithStop( ovRead.hEvent, hPipe, 3000 ) )
						GetOverlappedResult( hPipe, &ovRead, &nRead, FALSE );
				}
				if ( nRead > 0 )
					HandleIncomingMessage( oBuffer.data(), nRead );
				if ( ovRead.hEvent ) CloseHandle( ovRead.hEvent );
			}

			// 先建立下一个监听实例再关闭当前实例，消除两次连接之间的窗口期
			HANDLE hNext = g_bRunning.load() ? CreatePipeInstance( pSD, &sa ) : INVALID_HANDLE_VALUE;
			DisconnectNamedPipe( hPipe );
			if ( ovConn.hEvent ) CloseHandle( ovConn.hEvent );
			CloseHandle( hPipe );
			hPipe = hNext;
		}
		if ( hPipe != INVALID_HANDLE_VALUE )
			CloseHandle( hPipe );

		if ( pSD ) LocalFree( pSD );
		return 0;
	}
}

bool HeadlessIPCStartServer()
{
	if ( g_bRunning.load() )
		return true;

	g_hStopEvent = CreateEvent( NULL, TRUE, FALSE, NULL );
	if ( g_hStopEvent == NULL )
		return false;

	if ( ! GetHexRandom( g_sToken ) )
	{
		CloseHandle( g_hStopEvent );
		g_hStopEvent = NULL;
		return false;
	}

	// 管道名使用令牌派生的不可预测后缀，消息体内再校验完整令牌。
	g_sPipeName = std::wstring( L"\\\\.\\pipe\\ShareazaIpc_" ) +
		WideFromAscii( g_sToken.substr( 0, 24 ).c_str() );

	const std::wstring sPath = GetTokenFilePath();
#if defined(_WIN32)
	FILE* pFile = _wfopen( sPath.c_str(), L"w, ccs=UTF-8" );
#else
	FILE* pFile = fopen( RazaUtf16ToUtf8( sPath.c_str() ).c_str(), "w" );
#endif
	if ( pFile == NULL )
	{
		CloseHandle( g_hStopEvent );
		g_hStopEvent = NULL;
		return false;
	}
#if defined(_WIN32)
	fwprintf( pFile, L"%hs\n%s\n", g_sToken.c_str(), g_sPipeName.c_str() );
#else
	fprintf( pFile, "%s\n%s\n", g_sToken.c_str(),
		RazaUtf16ToUtf8( g_sPipeName.c_str() ).c_str() );
#endif
	fclose( pFile );

	PSECURITY_DESCRIPTOR pSD = CreateCurrentUserSDDL();
	if ( pSD != NULL )
	{
		SetFileSecurityW( sPath.c_str(), DACL_SECURITY_INFORMATION, pSD );
		LocalFree( pSD );
	}

	g_bRunning.store( true );
	uint32_t nThreadID = 0;
	g_hServerThread = (HANDLE)_beginthreadex( NULL, 0, ServerThread, NULL, 0, &nThreadID );
	if ( g_hServerThread == NULL )
	{
		g_bRunning.store( false );
		DeleteFileW( sPath.c_str() );
		CloseHandle( g_hStopEvent );
		g_hStopEvent = NULL;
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
	if ( g_hStopEvent != NULL )
		SetEvent( g_hStopEvent );
	if ( g_hServerThread != NULL )
	{
		WaitForSingleObject( g_hServerThread, 3000 );
		CloseHandle( g_hServerThread );
		g_hServerThread = NULL;
	}
	if ( g_hStopEvent != NULL )
	{
		CloseHandle( g_hStopEvent );
		g_hStopEvent = NULL;
	}
	DeleteFileW( GetTokenFilePath().c_str() );
	{
		std::lock_guard< std::mutex > oLock( g_oQueueLock );
		g_oQueue.clear();
	}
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

	HANDLE hPipe = INVALID_HANDLE_VALUE;
	for ( int32_t i = 0; i < 20; ++i )
	{
		hPipe = CreateFileW( sPipeName.c_str(), GENERIC_WRITE, 0, NULL, OPEN_EXISTING, 0, NULL );
		if ( hPipe != INVALID_HANDLE_VALUE )
			break;
		Sleep( 50 );
	}
	if ( hPipe == INVALID_HANDLE_VALUE )
		return false;

	DWORD nWritten = 0;
	BOOL bOk = WriteFile( hPipe, oMessage.data(), (DWORD)oMessage.size(), &nWritten, NULL );
	CloseHandle( hPipe );
	return bOk && nWritten == oMessage.size();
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
