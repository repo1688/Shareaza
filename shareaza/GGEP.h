#pragma once

#define GGEP_MAGIC			0xC3 // GGEP extension prefix

#define GGEP_HDR_LAST		0x80 // Last extension in GGEP block
#define GGEP_HDR_COBS		0x40 // Whether COBS was used on payload
#define GGEP_HDR_DEFLATE	0x20 // Whether payload was deflated
#define GGEP_HDR_RESERVE	0x10 // Reserved. It must be set to 0.
#define GGEP_HDR_IDLEN		0x0F // Where ID length is stored

#define GGEP_LEN_MORE		0x80 // Continuation present
#define GGEP_LEN_LAST		0x40 // Last byte
#define GGEP_LEN_MASK		0x3F // Value


class CGGEPBlock;
class CGGEPItem;
class CPacket;


class CGGEPBlock
{
public:
	CGGEPBlock();
	virtual ~CGGEPBlock();

	CGGEPItem*	Add(const wchar_t* pszID);
	CGGEPItem*	Find(const wchar_t* pszID, uint32_t nMinLength = 0) const;
	bool		ReadFromPacket(CPacket* pPacket);
	void		Write(CPacket* pPacket);

	inline bool	IsEmpty() const
	{
		return ( m_nItemCount == 0 );
	}

	inline uint32_t GetCount() const
	{
		return m_nItemCount;
	}

	inline CGGEPItem* GetFirst() const
	{
		return m_pFirst;
	}

protected:
	CGGEPItem*	m_pFirst;
	CGGEPItem*	m_pLast;
	uint8_t		m_nItemCount;
	const uint8_t*	m_pInput;		// Current read position
	uint32_t		m_nInput;		// Remaining size available for reading

	void		Clear();
	bool		ReadInternal();
	uint8_t		ReadByte();
	CGGEPItem*	ReadItem(uint8_t nFlags);
};


class CGGEPItem
{
public:
	CGGEPItem(const wchar_t* pszID = nullptr);
	virtual ~CGGEPItem();

	CGGEPItem*	m_pNext;
	std::wstring		m_sID;
	uint8_t*		m_pBuffer;
	uint32_t		m_nLength;
	uint32_t		m_nPosition;

	inline bool	IsNamed(const wchar_t* pszID) const
	{
		return ( m_sID == pszID );
	}

	void		Read(void * pData, int32_t nLength);
	uint8_t		ReadByte();
	void		Write(const void * pData, int32_t nLength);
	void		WriteByte(uint8_t nValue);
	void		WriteShort(uint16_t nValue);
	void		WriteLong(uint32_t nValue);
	void		WriteInt64(uint64_t nValue);
	std::wstring		ToString() const;
	void		WriteUTF8(const std::wstring& strText);
	void		WriteVary(uint64_t nValue);	// Write variable length (1..8 bytes) according parameter value

protected:
	void		WriteTo(CPacket* pPacket);
	bool		Encode();
	bool		Decode();
	bool		Deflate();
	bool		Inflate();

friend class CGGEPBlock;
};
