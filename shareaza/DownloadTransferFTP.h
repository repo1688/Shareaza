#pragma once

#include "Handshakes.h"

// Note: ftp active mode code was commented out

#define FTP_RETRY_DELAY		30	// 30s

class CDownloadTransferFTP : public CDownloadTransfer
{
public:
	CDownloadTransferFTP(CDownloadSource* pSource, bool bFTPS = false);
	virtual ~CDownloadTransferFTP() {}
	virtual bool	Initiate();
	virtual void	Close(TRISTATE bKeepSource = TRI_TRUE, uint32_t nRetryAfter = FTP_RETRY_DELAY);
	virtual void	Boost();
	virtual uint32_t	GetMeasuredSpeed();
	virtual bool	SubtractRequested(Fragments::List& ppFragments) const;
	virtual bool	OnRun();
	virtual bool	OnRead();
	virtual bool	OnConnected();
	virtual void	OnDropped();
	virtual bool	OnHeaderLine(std::wstring& strHeader, std::wstring& strValue);

protected:
	// FTP "LIST" helper class
	class CFTPLIST : public CTransfer
	{
	public:
		CFTPLIST() {}
		virtual ~CFTPLIST() {}

/*		virtual void Close()
		{
			Handshakes.Remove( this );
			CTransfer::Close();
		}*/

		virtual bool ConnectTo(const sockaddr_in* pHost)
		{
			m_sData.clear();
			return CConnection::ConnectTo( pHost );
		}

/*		virtual void AttachTo(CConnection* pConnection)
		{
			m_sData.Empty ();
			CTransfer::AttachTo( pConnection );
		}*/

		virtual bool OnRead()
		{
			if ( CTransfer::OnRead() )
			{
				std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
				CBuffer* pInput = GetInput();
				if ( pInput->m_nLength > 0 )
				{
					const char* pszData = (const char*)pInput->m_pBuffer;
					m_sData.append( pszData, pszData + pInput->m_nLength );
					pInput->Clear();
				}
				return true;
			}
			Close();
			return false;
		}

		virtual uint64_t ExtractFileSize() const
		{
			#ifndef NDEBUG
			fprintf( stderr, "Extracting file size from:\n%ls\n", m_sData.c_str() );
			#else
			;
			#endif
			std::wstring in( m_sData ), out;
			for ( int32_t n = 0; Split( in, L' ', out ); ++n )
			{
                int32_t i = 0;
				for ( ; i < out.length(); ++i )
					if ( !isdigit( out [i] ) )
						break;
				if ( i == out.length() && out [0] != L'0' && n != 2 )
				{
					uint64_t size = RazaStrToInt64( out.c_str() );
					#ifndef NDEBUG
					fprintf( stderr, "File size: %ld bytes\n", size );
					#else
					;
					#endif
					return size;
				}
			}
			#ifndef NDEBUG
			fprintf( stderr, "Unknown file size.\n" );
			#else
			;
			#endif
			return SIZE_UNKNOWN;
		}

	protected:
		std::wstring m_sData;	// Received file listing data

		inline bool Split(std::wstring& in, wchar_t token, std::wstring& out) const
		{
			in = in.erase( 0, in.find_first_not_of( L" \t\r\n" ) ), in.erase( in.find_last_not_of( L" \t\r\n" ) + 1 );
			if ( !in.length() )
			{
				out.clear();
				return false;
			}
			int32_t p = in.rfind(  token  );
			if ( p != -1)
			{
				out = in.substr( std::min( size_t(  p + 1  ), in.size() ) );
				in = in.substr( std::min( size_t(  0 ), in.size() ),  p  );
			} else
			{
				out = in;
				in.clear();
			}
			return true;
		}
	};

	// FTP "RETR" helper class
	class CFTPRETR : public CTransfer
	{
	public:
		CFTPRETR() : m_pOwner( nullptr ), m_tContent( 0 ), m_nTotal( 0 ), m_bComplete( false ) {}
		virtual ~CFTPRETR() {}

		inline void SetOwner(CDownloadTransferFTP* pOwner)
		{
			m_pOwner = pOwner;
		}

/*		virtual void Close()
		{
			Handshakes.Remove( this );
			CTransfer::Close();
		}*/

		virtual bool ConnectTo(const sockaddr_in* pHost)
		{
			m_tContent = uv_hrtime();
			m_nTotal = 0;
			m_bComplete = false;
			return CConnection::ConnectTo( pHost );
		}

		bool PrepareTLS()
		{
			return CConnection::PrepareTLS();
		}

/*		virtual void AttachTo(CConnection* pConnection)
		{
			m_tContent = uv_hrtime();
			m_nTotal = 0;
			CTransfer::AttachTo( pConnection );
		}*/

		virtual bool OnRead()
		{
			if ( CTransfer::OnRead() )
			{
				std::lock_guard< std::recursive_mutex > pInputSectionLock( *InputSection() );
				CBuffer* pInput = GetInput();

				if ( m_pOwner && pInput->m_nLength > 0 )
				{
					uint64_t nRemaining = ( m_pOwner->m_nPosition < m_pOwner->m_nLength )
						? m_pOwner->m_nLength - m_pOwner->m_nPosition : 0;
					uint64_t nLength = std::min( (uint64_t)pInput->m_nLength, nRemaining );
					if ( nLength > 0 )
					{
						m_pOwner->m_pDownload->SubmitData(
							m_pOwner->m_nOffset + m_pOwner->m_nPosition,
							pInput->m_pBuffer, nLength );
						m_pOwner->m_nPosition += nLength;
						m_pOwner->m_nDownloaded += nLength;
					}
					// Measuring speed
					uint64_t nCurrent = uv_hrtime();
					if ( nCurrent - m_tContent != 0) {
						m_pOwner->GetSource()->m_nSpeed =
							(uint32_t)( ( (uint64_t)( pInput->m_nLength + m_nTotal ) * 1000000000ull ) /
							( nCurrent - m_tContent ) );
						m_tContent = nCurrent;
						m_nTotal = 0;
					} else
						m_nTotal += pInput->m_nLength;
					pInput->Clear();
					// Drain the rest of the server's response instead of closing the
					// data channel early: an abrupt close can reset the connection
					// before the control channel sends 226 (and breaks FTPS TLS).
					if ( ! m_bComplete && m_pOwner->m_nPosition >= m_pOwner->m_nLength )
					{
						m_bComplete = true;
						m_pOwner->GetSource()->AddFragment( m_pOwner->m_nOffset,
							m_pOwner->m_nLength );
					}
				}
				return true;
			}
			Close();
			return false;
		}

	protected:
		CDownloadTransferFTP*	m_pOwner;	// Owner object
		uint64_t					m_tContent;	// Last Receive time
		uint64_t					m_nTotal;	// Received bytes by m_tContent time
		bool					m_bComplete;	// Requested fragment committed
	};

	enum FTP_STATES {
		// Initial state
		ftpConnecting,
		// Authenticating (explicit FTPS: AUTH TLS -> PBSZ -> PROT P)
		ftpAUTH_TLS, ftpPBSZ, ftpPROT,
		ftpUSER, ftpPASS,
		// File size getting via SIZE: TYPE I -> SIZE
		ftpSIZE_TYPE, ftpSIZE,
		// File size getting via LIST: TYPE A -> PASV or PORT -> LIST
		ftpLIST_TYPE, ftpLIST_PASVPORT, ftpLIST,
		// Intermediate state
		ftpDownloading,
		// Downloading: TYPE I -> PASV or PORT -> REST -> RETR
		ftpRETR_TYPE, ftpRETR_PASVPORT, ftpRETR_REST, ftpRETR,
		// Aborting after each transfer (for some strange FTP servers)
		ftpABOR
	};

	FTP_STATES		m_FtpState;		// FTP Control chanell state
	CFTPLIST		m_LIST;			// FTP "LIST" helper object
	CFTPRETR		m_RETR;			// FTP "RETR" helper object
	bool			m_bFTPS;		// FTP over TLS (explicit AUTH TLS or implicit port 990)
	bool			m_bImplicitTLS;	// Implicit TLS on port 990
	bool			m_bPassive;		// Passive or Active FTP mode
	bool			m_bSizeChecked;	// File size flag
	bool			m_bMultiline;	// Processing multiline reply
	std::wstring			m_sMultiNumber;	// Multiline number
	std::wstring			m_sMultiReply;	// Multiline reply

	// Connecting or file size getting or download starting
	bool			StartNextFragment();
	// Sending command to FTP server
	bool			SendCommand(const wchar_t* args = nullptr);
};
