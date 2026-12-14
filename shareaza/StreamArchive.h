#pragma once

class CStreamArchive : public CArchive
{
public:
	CStreamArchive(UINT nMode, int nBufSize = 4096, void* lpBuf = NULL) throw() :
		CArchive( ( ( m_pStreamFile = new COleStreamFile ),
			( m_pStreamFile ? m_pStreamFile->CreateMemoryStream() : NULL ), m_pStreamFile ),
			nMode, nBufSize, lpBuf )
	{
	}

	CStreamArchive(IStream* pIStream, UINT nMode, int nBufSize = 4096, void* lpBuf = NULL) throw() :
		CArchive( ( ( m_pStreamFile = new COleStreamFile ),
			( m_pStreamFile ? ( m_pStreamFile->Attach( pIStream ), 0 ) : NULL ), m_pStreamFile ),
			nMode, nBufSize, lpBuf )
	{
	}

	virtual ~CStreamArchive() throw()
	{
		if ( m_pFile )
		{
			Close();
		}

		delete m_pStreamFile;
	}

	inline operator LPSTREAM() throw()
	{
		return m_pStreamFile ? m_pStreamFile->m_lpStream : NULL;
	}

	inline LPSTREAM Detach() throw()
	{
		if ( m_pFile )
		{
			Close();
		}
		
		LPSTREAM pStream = m_pStreamFile ? m_pStreamFile->Detach() : NULL;
		
		delete m_pStreamFile;
		m_pStreamFile = NULL;

		return pStream;
	}

	inline bool IsValid() const throw()
	{
		return ( m_pStreamFile && ( m_pStreamFile->m_lpStream != NULL ) );
	}

protected:
	COleStreamFile*	m_pStreamFile;
};
