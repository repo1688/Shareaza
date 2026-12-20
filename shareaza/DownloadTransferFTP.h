#pragma once

#include "Handshakes.h"

// Note: ftp active mode code was commented out

#define FTP_RETRY_DELAY		30	// 30s

class CDownloadTransferFTP : public CDownloadTransfer
{
public:
	CDownloadTransferFTP(CDownloadSource* pSource);
	virtual ~CDownloadTransferFTP() {}
	virtual BOOL	Initiate();
	virtual void	Close(TRISTATE bKeepSource = TRI_TRUE, uint32_t nRetryAfter = FTP_RETRY_DELAY);
	virtual void	Boost();
	virtual uint32_t	GetMeasuredSpeed();
	virtual BOOL	SubtractRequested(Fragments::List& ppFragments) const;
	virtual BOOL	OnRun();
	virtual BOOL	OnRead();
	virtual BOOL	OnConnected();
	virtual void	OnDropped();
	virtual BOOL	OnHeaderLine(CString& strHeader, CString& strValue);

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

		virtual BOOL ConnectTo(const SOCKADDR_IN* pHost)
		{
			m_sData.Empty ();
			return CConnection::ConnectTo( pHost );
		}

/*		virtual void AttachTo(CConnection* pConnection)
		{
			m_sData.Empty ();
			CTransfer::AttachTo( pConnection );
		}*/

		virtual BOOL OnRead()
		{
			if ( CTransfer::OnRead() )
			{
				CLockedBuffer pInput( GetInput() );
				if ( pInput->m_nLength > 0 )
				{
					m_sData.Append( CString( (char*) pInput->m_pBuffer ),
						pInput->m_nLength );
					pInput->Clear();
				}
				return TRUE;
			}
			Close();
			return FALSE;
		}

		virtual QWORD ExtractFileSize() const
		{
			TRACE( "Extracting file size from:\n%ls\n", (LPCSTR)CT2A( m_sData ) );
			CString in( m_sData ), out;
			for ( int32_t n = 0; Split( in, _T(' '), out ); ++n )
			{
                int32_t i = 0;
				for ( ; i < out.GetLength(); ++i )
					if ( !isdigit( out [i] ) )
						break;
				if ( i == out.GetLength() && out [0] != _T('0') && n != 2 )
				{
					QWORD size = _tstoi64( out );
					TRACE( _T("File size: %ld bytes\n"), size );
					return size;
				}
			}
			TRACE( _T("Unknown file size.\n") );
			return SIZE_UNKNOWN;
		}

	protected:
		CString m_sData;	// Received file listing data

		inline bool Split(CString& in, TCHAR token, CString& out) const
		{
			in = in.Trim( _T(" \t\r\n") );
			if ( !in.GetLength() )
			{
				out.Empty();
				return false;
			}
			int32_t p = in.ReverseFind( token );
			if ( p != -1)
			{
				out = in.Mid( p + 1 );
				in = in.Mid( 0, p );
			} else
			{
				out = in;
				in.Empty();
			}
			return true;
		}
	};

	// FTP "RETR" helper class
	class CFTPRETR : public CTransfer
	{
	public:
		CFTPRETR() : m_pOwner( NULL ), m_tContent( 0 ), m_nTotal( 0 ) {}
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

		virtual BOOL ConnectTo(const SOCKADDR_IN* pHost)
		{
			m_tContent = GetTickCount();
			m_nTotal = 0;
			return CConnection::ConnectTo( pHost );
		}

/*		virtual void AttachTo(CConnection* pConnection)
		{
			m_tContent = GetTickCount();
			m_nTotal = 0;
			CTransfer::AttachTo( pConnection );
		}*/

		virtual BOOL OnRead()
		{
			if ( CTransfer::OnRead() )
			{
				CLockedBuffer pInput( GetInput() );

				if ( m_pOwner && pInput->m_nLength > 0 )
				{
					QWORD nLength = min( (QWORD)pInput->m_nLength,
						m_pOwner->m_nLength - m_pOwner->m_nPosition );
					m_pOwner->m_pDownload->SubmitData(
						m_pOwner->m_nOffset + m_pOwner->m_nPosition,
						pInput->m_pBuffer, nLength );
					m_pOwner->m_nPosition += nLength;
					m_pOwner->m_nDownloaded += nLength;
					// Measuring speed
					uint32_t nCurrent = GetTickCount();
					if ( nCurrent - m_tContent != 0) {
						m_pOwner->GetSource()->m_nSpeed =
							(uint32_t) ( ( ( pInput->m_nLength + m_nTotal ) /
							( nCurrent - m_tContent ) ) * 1000 );
						m_tContent = nCurrent;
						m_nTotal = 0;
					} else
						m_nTotal += pInput->m_nLength;
					pInput->Clear();
					if ( m_pOwner->m_nPosition >= m_pOwner->m_nLength )
					{
						m_pOwner->GetSource()->AddFragment( m_pOwner->m_nOffset,
							m_pOwner->m_nLength );
						Close();
					}
				}
				return TRUE;
			}
			Close();
			return FALSE;
		}

	protected:
		CDownloadTransferFTP*	m_pOwner;	// Owner object
		uint32_t					m_tContent;	// Last Receive time
		QWORD					m_nTotal;	// Received bytes by m_tContent time
	};

	enum FTP_STATES {
		// Initial state
		ftpConnecting,
		// Authenticating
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
	BOOL			m_bPassive;		// Passive or Active FTP mode
	BOOL			m_bSizeChecked;	// File size flag
	BOOL			m_bMultiline;	// Processing multiline reply
	CString			m_sMultiNumber;	// Multiline number
	CString			m_sMultiReply;	// Multiline reply

	// Connecting or file size getting or download starting
	BOOL			StartNextFragment();
	// Sending command to FTP server
	BOOL			SendCommand(LPCTSTR args = NULL);
};
