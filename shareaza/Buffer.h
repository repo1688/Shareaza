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

// Accessors
public:
	inline uint32_t GetBufferSize() const { return m_nMBlock - m_nRemoved; }	// Return the total size of the buffer
	inline uint8_t* GetData() const { return m_pBuffer; }						// Return a pointer to the start of the data in the buffer
	inline uint32_t GetCount() const { return m_nLength; }						// Return the filled size of the buffer
	inline uint8_t* GetDataEnd() const { return m_pBuffer + m_nLength; }		// Return a pointer to the end of the data in the buffer
	inline uint32_t GetBufferFree() const { return m_nMBlock - ( m_nLength + m_nRemoved ); }	// Return the unused #bytes in the buffer

// Operations
public:
	void	Add(const void* pData, const size_t nLength) throw();
	inline void Add(const char* pszText) throw() { Add( (const void*)pszText, strlen( pszText ) ); }		// Add data to the end of the buffer
	void	Insert(const uint32_t nOffset, const void* pData, const size_t nLength);	// Insert the data into the buffer
	void	Remove(const size_t nLength) throw();									// Removes data from the start of the buffer
	uint32_t	AddBuffer(CBuffer* pBuffer, const size_t nLength);					// Copy all or part of the data in another CBuffer object into this one
	bool	EnsureBuffer(const size_t nLength) throw();								// Tell the buffer to prepare to receive this number of additional bytes
	void	AddReversed(const void* pData, const size_t nLength);					// Add data to this buffer, but with the bytes in reverse order
	void	Attach(CBuffer* pBuffer);												// Get ownership of another CBuffer object data

	// Convert Unicode text to ASCII and add it to the buffer
	void	Print(const wchar_t* pszText, const size_t nLength, const uint32_t nCodePage = RazaEncodingAnsi);

	inline uint32_t ReadDWORD() const throw()
	{
		return ( m_nLength >= 4 ) ? *reinterpret_cast< uint32_t* >( m_pBuffer ) : 0;
	}

	// Read the data in the buffer as text
	std::wstring ReadString(const size_t nBytes, const uint32_t nCodePage = RazaEncodingAnsi) const;          // Reads nBytes of ASCII characters as a string

	bool	Read(void* pData, const size_t nLength) throw();
	bool    ReadLine(std::wstring& strLine, bool bPeek = false);		// Reads until "\r\n". Encoding detection.
	bool    StartsWith(const char* pszString, const size_t nLength, const bool bRemove = false) throw();
	inline bool StartsWith(const char* pszString) throw() { return StartsWith( pszString, strlen( pszString ), false ); }// Returns true if the buffer starts with this text

	// Read and write a DIME message in the buffer
	void	WriteDIME(uint32_t nFlags, const char* pszID, size_t nIDLength, const char* pszType, size_t nTypeLength, const void * pBody, size_t nBody);
	bool	ReadDIME(uint32_t* pnFlags, std::wstring* psID, std::wstring* psType, uint32_t* pnBody);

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
	void	Print(const char* pszText, const size_t nLength) { Add( (void*)pszText, nLength ); }
	void	Print(const char* pszText) { Print( pszText, strlen( pszText ) ); }
	void	Print(const std::string& strText) { Print( strText.c_str(), strText.length() ); }

	// Convert Unicode text to ASCII and add it to the buffer
	void	Print(const std::wstring& strText, const uint32_t nCodePage = RazaEncodingAnsi) { Print( strText.c_str(), strText.length(), nCodePage); }

	// Add ASCII text to the start of this buffer, shifting everything else forward
	void	Prefix(const char* pszText, const size_t nLength) { Insert( 0, (void*)pszText, nLength ); }

// Statics
public:

	// Static means you can call CBuffer::ReverseBuffer without having a CBuffer object at all
	static void ReverseBuffer(const void* pInput, void* pOutput, size_t nLength);
private:
	void SetTo(uint8_t* pData, uint32_t nSize);
	void Align();
};
