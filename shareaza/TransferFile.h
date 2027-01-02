#pragma once

class CTransferFile;


class CTransferFiles
{
public:
	CTransferFiles();
	~CTransferFiles();

	typedef std::unordered_map<std::wstring, CTransferFile*, StringHashI, StringEqualI> CTransferFileMap;
	typedef std::list< CTransferFile* > CTransferFileList;

	CTransferFile*		Open(const wchar_t* pszFile, bool bWrite);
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
	uv_file	GetHandle(bool bWrite = false);
	uint64_t		GetSize() const;
	void		ExtendSize(uint64_t nSize);
	bool		Read(uint64_t nOffset, void * pBuffer, uint64_t nBuffer, uint64_t* pnRead);
	bool		Write(uint64_t nOffset, const void * pBuffer, uint64_t nBuffer, uint64_t* pnWritten);
	bool		EnsureWrite();

	inline bool	IsOpen() const throw()
	{
		return ( m_hFile != -1 ) || IsFolder();
	}

	inline bool	IsExists() const throw()
	{
		return m_bExists;
	}

	inline bool	IsWritable() const throw()
	{
		return m_bWrite;
	}

	inline bool	IsFolder() const throw()
	{
		return ( ! m_sPath.empty() && RazaIsPathSep( m_sPath.back() ) );
	}

protected:
	virtual ~CTransferFile();

	// Deferred Write Structure
	class DefWrite
	{
	public:
		uint64_t	m_nOffset;
		uint32_t	m_nLength;
		uint8_t*	m_pBuffer;
	};

	std::wstring		m_sPath;
	uv_file		m_hFile;
	bool		m_bExists;			// File exists before open
	bool		m_bWrite;			// File opened for write operations
	std::atomic<int32_t> m_nRefCount;
	DefWrite	m_pDeferred[DEFERRED_MAX];
	int32_t			m_nDeferred;

	bool		Open(bool bWrite);
	void		DeferredWrite(bool bOffline = false);

	friend class CTransferFiles;
};

extern CTransferFiles TransferFiles;
