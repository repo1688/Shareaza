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
	void *		m_pValue;
	int64_t		m_nValue;
	uint64_t		m_nPosition;
	uint64_t		m_nSize;

	static uint32_t	m_nDefaultCP;	// User codepage for string decoding

	enum { beNull, beString, beInt, beList, beDict };

// Operations
public:
	void		Clear();
	CBENode*	Add(LPCBYTE pKey, size_t nKey);
	CBENode*	GetNode(const char* pszKey) const;
	CBENode*	GetNode(const uint8_t* pKey, int32_t nKey) const;
	std::array< uint8_t, 20 >	GetSHA1() const;
	std::wstring		GetStringFromSubNode(const char* pszKey, uint32_t nEncoding) const;
	std::wstring		GetStringFromSubNode(int32_t nItem, uint32_t nEncoding) const;
	void		Encode(CBuffer* pBuffer) const;
	void		Decode(LPCBYTE& pInput, uint32_t& nInput, uint32_t nSize);
	static CBENode*	Decode(const CBuffer* pBuffer, uint32_t *pnReaden = nullptr);
	static CBENode* Decode(LPCBYTE pBuffer, uint32_t nLength, uint32_t *pnReaden = nullptr);

private:
	static int32_t	DecodeLen(LPCBYTE& pInput, uint32_t& nInput);

// Inline
public:
	inline bool IsType(int32_t nType) const
	{
		if ( this == nullptr ) return false;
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
	std::wstring DecodeString(uint32_t nCodePage) const;

	inline void SetString(const std::wstring& strInput)
	{
		std::string strInputUTF8 = UTF8Encode( strInput );
		SetString( strInputUTF8.c_str(), strInputUTF8.length(), true );
	}

	inline void SetString(const void * pString, size_t nLength, bool bNull = false)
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

	inline CBENode* Add(const char* pszKey = nullptr)
	{
		return Add( (uint8_t*)pszKey, pszKey != nullptr ? strlen( pszKey ) : 0 );
	}

	inline int32_t GetCount() const
	{
		if ( m_nType != beList && m_nType != beDict ) return 0;
		return (int32_t)m_nValue;
	}

	inline CBENode* GetNode(int32_t nItem) const
	{
		if ( m_nType != beList && m_nType != beDict ) return nullptr;
		if ( m_nType == beDict ) nItem *= 2;
		if ( nItem < 0 || nItem >= m_nValue ) return nullptr;
		return *( (CBENode**)m_pValue + nItem );
	}

	// Encode node to human readable string
	const std::wstring Encode() const;
};
