// CBuffer holds some memory, and takes care of allocating and freeing it itself
// http://shareazasecurity.be/wiki/index.php?title=Developers.Code.CBuffer

#pragma once


// A buffer of memory that takes care of allocating and freeing itself, and has methods for compression and encoding
class CBuffer
{
public:
	CBuffer();
	~CBuffer();

	CBuffer*	m_pNext;	// A pointer to the next CBuffer object, letting them be linked together in a list
	uint8_t*		m_pBuffer;	// A pointer to ( m_pMBlock + m_nRemoved )
	uint32_t		m_nLength;	// The #bytes written into the block

private:
	uint32_t		m_nRemoved; // The #bytes removed from the block
	uint8_t*		m_pMBlock;	// The block of allocated memory
	uint32_t		m_nMBlock;	// The size of the allocated block

	CBuffer(const CBuffer&);
	CBuffer& operator=(const CBuffer&);

// Accessors
public:
	inline uint32_t GetBufferSize() const { return m_nMBlock - m_nRemoved; }				// Return the total size of the buffer
	inline uint8_t* GetData() const { return m_pBuffer; }						// Return a pointer to the start of the data in the buffer
	inline uint32_t GetCount() const { return m_nLength; }						// Return the filled size of the buffer
	inline uint8_t* GetDataEnd() const { return m_pBuffer + m_nLength; }		// Return a pointer to the end of the data in the buffer
	inline uint32_t GetBufferFree() const { return m_nMBlock - ( m_nLength + m_nRemoved ); }	// Return the unused #bytes in the buffer

// Operations
public:
	void	Add(const void* __restrict pData, const size_t nLength) throw();		// Add data to the end of the buffer
	void	Insert(const uint32_t nOffset, const void* __restrict pData, const size_t nLength);	// Insert the data into the buffer
	void	Remove(const size_t nLength) throw();									// Removes data from the start of the buffer
	uint32_t	AddBuffer(CBuffer* pBuffer, const size_t nLength);						// Copy all or part of the data in another CBuffer object into this one
	bool	EnsureBuffer(const size_t nLength) throw();								// Tell the buffer to prepare to receive this number of additional bytes
	void	AddReversed(const void* pData, const size_t nLength);					// Add data to this buffer, but with the bytes in reverse order
	void	Attach(CBuffer* pBuffer);												// Get ownership of another CBuffer object data

	// Convert Unicode text to ASCII and add it to the buffer
	void	Print(const LPCWSTR pszText, const size_t nLength, const UINT nCodePage = CP_ACP);

	inline uint32_t ReadDWORD() const throw()
	{
		return ( m_nLength >= 4 ) ? *reinterpret_cast< uint32_t* >( m_pBuffer ) : 0;
	}

	// Read the data in the buffer as text
	CString ReadString(const size_t nBytes, const UINT nCodePage = CP_ACP) const;          // Reads nBytes of ASCII characters as a string

	BOOL	Read(void* pData, const size_t nLength) throw();
	BOOL    ReadLine(CString& strLine, BOOL bPeek = FALSE);		// Reads until "\r\n". Encoding detection.
	BOOL    StartsWith(LPCSTR pszString, const size_t nLength, const BOOL bRemove = FALSE) throw();// Returns true if the buffer starts with this text

	// Use the buffer with the ZLib compression library
#ifdef ZLIB_H
	BOOL	Deflate(BOOL bIfSmaller = FALSE);						// Compress the data in this buffer
	BOOL	Inflate();												// Decompress the data in this buffer in place
	bool	InflateStreamTo(CBuffer& oBuffer, z_streamp& pStream, BOOL* bEndOfStream = NULL);	// Decompress the data in this buffer into another buffer
	static int32_t Inflate(z_streamp pStream, int32_t nFlush);				// Safe version of inflate()
	static int32_t Deflate(z_streamp pStream, int32_t nFlush);				// Safe version of deflate()
	static void	InflateStreamCleanup(z_streamp& pStream);			// Stop stream decompression and cleanup
	static void	DeflateStreamCleanup(z_streamp& pStream);			// Stop stream compression and cleanup
	BOOL	Ungzip();												// Delete the gzip header and then remove the compression
#endif // ZLIB_H

	// Use the buffer with the BZLib compression library
#ifdef _BZLIB_H
	BOOL	BZip();													// Compress buffer in-place using BZLib
	BOOL	UnBZip();												// Uncompress buffer in-place using BZLib
#endif // _BZLIB_H

	// Read and write a DIME message in the buffer
	void	WriteDIME(uint32_t nFlags, LPCSTR pszID, size_t nIDLength, LPCSTR pszType, size_t nTypeLength, LPCVOID pBody, size_t nBody);
	BOOL	ReadDIME(uint32_t* pnFlags, CString* psID, CString* psType, uint32_t* pnBody);

// Inlines
public:
	// Clears the memory from the buffer
	inline void	Clear() throw()
	{
		m_pBuffer = m_pMBlock;
		m_nRemoved = 0;
		m_nLength = 0;
	}

	// Copy all or part of the data in another CBuffer object into this one
	uint32_t	AddBuffer(CBuffer* pBuffer) { return AddBuffer( pBuffer, pBuffer->m_nLength ); }

	// Add ASCII text to the buffer
	void	Print(const LPCSTR pszText, const size_t nLength) { Add( (void*)pszText, nLength ); }
	void	Print(const CStringA& strText) { Print( (LPCSTR)strText, strText.GetLength() ); }

	// Convert Unicode text to ASCII and add it to the buffer
	void	Print(const CStringW& strText, const UINT nCodePage = CP_ACP) { Print( (LPCWSTR)strText, strText.GetLength(), nCodePage); }

	// Add ASCII text to the start of this buffer, shifting everything else forward
	void	Prefix(LPCSTR pszText, const size_t nLength) { Insert( 0, (void*)pszText, nLength ); }

// Statics
public:

	// Static means you can call CBuffer::ReverseBuffer without having a CBuffer object at all
	static void ReverseBuffer(const void* pInput, void* pOutput, size_t nLength);
private:
	void SetTo(uint8_t* pData, uint32_t nSize);
	void Align();
};
