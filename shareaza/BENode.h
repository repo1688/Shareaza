#pragma once

class CBuffer;

typedef const uint8_t *LPCBYTE;

class CBENode
{
// Construction
public:
	CBENode();
	~CBENode();

// Attributes
public:
	int32_t		m_nType;
	LPVOID		m_pValue;
	int64_t		m_nValue;
	QWORD		m_nPosition;
	QWORD		m_nSize;

	static UINT	m_nDefaultCP;	// User codepage for string decoding

	enum { beNull, beString, beInt, beList, beDict };

// Operations
public:
	void		Clear();
	CBENode*	Add(LPCBYTE pKey, size_t nKey);
	CBENode*	GetNode(const char* pszKey) const;
	CBENode*	GetNode(const uint8_t* pKey, int32_t nKey) const;
	std::array< uint8_t, 20 >	GetSHA1() const;
	std::wstring		GetStringFromSubNode(const char* pszKey, UINT nEncoding) const;
	std::wstring		GetStringFromSubNode(int32_t nItem, UINT nEncoding) const;
	void		Encode(CBuffer* pBuffer) const;
	void		Decode(LPCBYTE& pInput, uint32_t& nInput, uint32_t nSize);
	static CBENode*	Decode(const CBuffer* pBuffer, uint32_t *pnReaden = NULL);
	static CBENode* Decode(LPCBYTE pBuffer, uint32_t nLength, uint32_t *pnReaden = NULL);

private:
	static int32_t	DecodeLen(LPCBYTE& pInput, uint32_t& nInput);

// Inline
public:
	inline bool IsType(int32_t nType) const
	{
		if ( this == NULL ) return false;
		return m_nType == nType;
	}

	inline int64_t GetInt() const
	{
		if ( m_nType != beInt ) return 0;
		return m_nValue;
	}

	inline void SetInt(int64_t nValue)
	{
		Clear();
		m_nType		= beInt;
		m_nValue	= nValue;
	}

	std::wstring GetString() const;

	// If a torrent is badly encoded, you can try forcing a code page.
	// Trying codepages: nCodePage, m_nDefaultCP, OEM, ANSI, as-is
	std::wstring DecodeString(UINT nCodePage) const;

	inline void SetString(const std::wstring& strInput)
	{
		std::string strInputUTF8 = UTF8Encode( strInput );
		SetString( strInputUTF8.c_str(), strInputUTF8.length(), TRUE );
	}

	inline void SetString(LPCVOID pString, size_t nLength, BOOL bNull = FALSE)
	{
		Clear();
		m_nType		= beString;
		m_nValue	= (int64_t)nLength;
		m_pValue	= new uint8_t[ nLength + ( bNull ? 1 : 0 ) ];
		std::memcpy( m_pValue, pString, nLength + ( bNull ? 1 : 0 ) );
	}

#ifdef HASHES_HPP_INCLUDED

	bool GetString(Hashes::BtGuid& oGUID) const;

	inline void SetString(const Hashes::BtGuid& oGUID)
	{
		SetString( &oGUID[0], oGUID.byteCount );
	}

#endif // HASHES_HPP_INCLUDED

	inline CBENode* Add(const char* pszKey = NULL)
	{
		return Add( (uint8_t*)pszKey, pszKey != NULL ? strlen( pszKey ) : 0 );
	}

	inline int32_t GetCount() const
	{
		if ( m_nType != beList && m_nType != beDict ) return 0;
		return (int32_t)m_nValue;
	}

	inline CBENode* GetNode(int32_t nItem) const
	{
		if ( m_nType != beList && m_nType != beDict ) return NULL;
		if ( m_nType == beDict ) nItem *= 2;
		if ( nItem < 0 || nItem >= m_nValue ) return NULL;
		return *( (CBENode**)m_pValue + nItem );
	}

	// Encode node to human readable string
	const std::wstring Encode() const;
};
