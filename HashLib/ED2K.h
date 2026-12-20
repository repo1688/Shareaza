#pragma once

#include "MD4.h"

class HASHLIB_API CED2K
{
public:
	CED2K();
	~CED2K();

	void	Clear();
	void	Save(uint8_t* pBuf) const;
	void	Load(const uint8_t* pBuf);
	uint32_t	GetSerialSize() const;
	LPCVOID	GetRawPtr() const;

	void	GetRoot(__in_bcount(16) uint8_t* pHash) const;
	void	FromRoot(__in_bcount(16) const uint8_t* pHash);

	void	BeginFile(uint64_t nLength);
	void	AddToFile(LPCVOID pInput, uint32_t nLength);
	BOOL	FinishFile();

	void	BeginBlockTest();
	void	AddToTest(LPCVOID pInput, uint32_t nLength);
	BOOL	FinishBlockTest(uint32_t nBlock);
	
	// To free ppOutput, use the GlobalFree function
	BOOL	ToBytes(uint8_t** ppOutput, uint32_t* pnOutput) const;
	BOOL	FromBytes(uint8_t* pOutput, uint32_t nOutput, uint64_t nSize = 0);
	
	BOOL	IsAvailable() const;
	BOOL	IsZeroBlock(uint32_t nBlock) const;
	void	SetSize(uint32_t nSize);
	uint32_t	GetSize() const;
	uint32_t	GetBlockCount() const;

private:
    CMD4::Digest m_pRoot;
    CMD4::Digest* m_pList;
	uint32_t	m_nList;
	CMD4	m_pSegment;
	uint32_t	m_nCurHash;
	uint32_t	m_nCurByte;
	bool	m_bNullBlock;

	// Check hash tree integrity (rebuilding missed hashes if needed)
	BOOL	CheckIntegrity() const;
};

const uint32_t ED2K_PART_SIZE	= 9500 * 1024u;
