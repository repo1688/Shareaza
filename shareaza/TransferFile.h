#pragma once

class CTransferFile;


class CTransferFiles
{
public:
	CTransferFiles();
	~CTransferFiles();

	typedef std::unordered_map<std::wstring, CTransferFile*, StringHashI, StringEqualI> CTransferFileMap;
	typedef std::list< CTransferFile* > CTransferFileList;

	CTransferFile*		Open(const wchar_t* pszFile, BOOL bWrite);
	void				CommitDeferred();

protected:
	std::recursive_mutex	m_pSection;
	CTransferFileMap	m_pMap;
	CTransferFileList	m_pDeferred;

	void				QueueDeferred(CTransferFile* pFile);
	void				Remove(CTransferFile* pFile);

	friend class CTransferFile;
};

#define	DEFERRED_MAX	8

class CTransferFile
{
public:
	CTransferFile(const wchar_t* pszPath);

	uint32_t	AddRef();
	uint32_t	Release();
	RazaFileHandle	GetHandle(BOOL bWrite = FALSE);
	QWORD		GetSize() const;
	void		ExtendSize(QWORD nSize);
	BOOL		Read(QWORD nOffset, LPVOID pBuffer, QWORD nBuffer, QWORD* pnRead);
	BOOL		Write(QWORD nOffset, LPCVOID pBuffer, QWORD nBuffer, QWORD* pnWritten);
	BOOL		EnsureWrite();

	inline BOOL	IsOpen() const throw()
	{
		return ( m_hFile != RazaInvalidFile ) || IsFolder();
	}

	inline BOOL	IsExists() const throw()
	{
		return m_bExists;
	}

	inline BOOL	IsWritable() const throw()
	{
		return m_bWrite;
	}

	inline BOOL	IsFolder() const throw()
	{
		return ( ! m_sPath.empty() && RazaIsPathSep( m_sPath.back() ) );
	}

protected:
	virtual ~CTransferFile();

	// Deferred Write Structure
	class DefWrite
	{
	public:
		QWORD	m_nOffset;
		uint32_t	m_nLength;
		uint8_t*	m_pBuffer;
	};

	std::wstring		m_sPath;
	RazaFileHandle		m_hFile;
	BOOL		m_bExists;			// File exists before open
	BOOL		m_bWrite;			// File opened for write operations
	std::atomic<int32_t> m_nRefCount;
	DefWrite	m_pDeferred[DEFERRED_MAX];
	int32_t			m_nDeferred;

	BOOL		Open(BOOL bWrite);
	void		DeferredWrite(BOOL bOffline = FALSE);

	friend class CTransferFiles;
};

extern CTransferFiles TransferFiles;
