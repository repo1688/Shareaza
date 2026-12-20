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

	CGGEPItem*	Add(LPCTSTR pszID);
	CGGEPItem*	Find(LPCTSTR pszID, DWORD nMinLength = 0) const;
	BOOL		ReadFromPacket(CPacket* pPacket);
	void		Write(CPacket* pPacket);

	inline BOOL	IsEmpty() const
	{
		return ( m_nItemCount == 0 );
	}

	inline DWORD GetCount() const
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
	BYTE		m_nItemCount;
	const BYTE*	m_pInput;		// Current read position
	DWORD		m_nInput;		// Remaining size available for reading

	void		Clear();
	BOOL		ReadInternal();
	BYTE		ReadByte();
	CGGEPItem*	ReadItem(BYTE nFlags);
};


class CGGEPItem
{
public:
	CGGEPItem(LPCTSTR pszID = NULL);
	virtual ~CGGEPItem();

	CGGEPItem*	m_pNext;
	CString		m_sID;
	BYTE*		m_pBuffer;
	DWORD		m_nLength;
	DWORD		m_nPosition;

	inline BOOL	IsNamed(LPCTSTR pszID) const
	{
		return ( m_sID == pszID );
	}

	void		Read(LPVOID pData, int32_t nLength);
	BYTE		ReadByte();
	void		Write(LPCVOID pData, int32_t nLength);
	void		WriteByte(BYTE nValue);
	void		WriteShort(WORD nValue);
	void		WriteLong(DWORD nValue);
	void		WriteInt64(QWORD nValue);
	CString		ToString() const;
	void		WriteUTF8(const CString& strText);
	void		WriteVary(QWORD nValue);	// Write variable length (1..8 bytes) according parameter value

protected:
	void		WriteTo(CPacket* pPacket);
	BOOL		Encode();
	BOOL		Decode();
	BOOL		Deflate();
	BOOL		Inflate();

friend class CGGEPBlock;
};
