#pragma once

#include "NativeDigest.h"
#include <array>

// ED2K part hash set: MD4 of each 9,500 KiB block plus MD4 of the concatenated
// part hashes as root. MD4 itself comes from OpenSSL (legacy provider).
using Ed2kDigest = std::array< uint32_t, 4 >;

class CED2K
{
public:
	CED2K();
	~CED2K();

	void	Clear();
	void	Save(uint8_t* pBuf) const;
	void	Load(const uint8_t* pBuf);
	uint32_t	GetSerialSize() const;
	const void *	GetRawPtr() const;

	void	GetRoot(uint8_t* pHash) const;
	void	FromRoot(const uint8_t* pHash);

	void	BeginFile(uint64_t nLength);
	void	AddToFile(const void* pInput, uint32_t nLength);
	bool	FinishFile();

	void	BeginBlockTest();
	void	AddToTest(const void* pInput, uint32_t nLength);
	bool	FinishBlockTest(uint32_t nBlock);

	// To free ppOutput, use std::free
	bool	ToBytes(uint8_t** ppOutput, uint32_t* pnOutput) const;
	bool	FromBytes(uint8_t* pOutput, uint32_t nOutput, uint64_t nSize = 0);

	bool	IsAvailable() const;
	bool	IsZeroBlock(uint32_t nBlock) const;
	void	SetSize(uint32_t nSize);
	uint32_t	GetSize() const;
	uint32_t	GetBlockCount() const;

private:
	Ed2kDigest	m_pRoot;
	Ed2kDigest*	m_pList;
	uint32_t	m_nList;
	RazaDigestStream	m_pSegment;
	uint32_t	m_nCurHash;
	uint32_t	m_nCurByte;
	bool	m_bNullBlock;

	bool	CheckIntegrity() const;
};

const uint32_t ED2K_PART_SIZE = 9500 * 1024u;
