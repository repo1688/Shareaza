#pragma once

class HASHLIB_API CTigerNode
{
public:
	CTigerNode();
	uint64_t	value[3];
	bool bValid;
};

class HASHLIB_API CTigerTree
{
public:
	CTigerTree();
	~CTigerTree();

	void	SetupAndAllocate(uint32_t nHeight, uint64_t nLength);
	void	SetupParameters(uint64_t nLength);
	void	Clear();
	void	Save(uint8_t* pBuf) const;
	void	Load(const uint8_t* pBuf);
	uint32_t	GetSerialSize() const;

	struct HASHLIB_API TigerTreeDigest // 192 bit
	{
		uint64_t& operator[](size_t i) { return data[ i ]; }
		const uint64_t& operator[](size_t i) const { return data[ i ]; }
		uint64_t data[ 3 ];
	};

	BOOL	GetRoot(__in_bcount(24) uint8_t* pHash) const;
	//void	Assume(CTigerTree* pSource);

	void	BeginFile(uint32_t nHeight, uint64_t nLength);
	void	AddToFile(const void* pInput, uint32_t nLength);
	BOOL	FinishFile();

	void	BeginBlockTest();
	void	AddToTest(const void* pInput, uint32_t nLength);
	BOOL	FinishBlockTest(uint32_t nBlock);

	// Extract hash tree (to free ppOutput use the GlobalFree function)
	BOOL	ToBytes(uint8_t** ppOutput, uint32_t* pnOutput, uint32_t nHeight = 0) const;
	// Extract first level of hash tree (to free ppOutput use the GlobalFree function)
	BOOL	ToBytesLevel1(uint8_t** ppOutput, uint32_t* pnOutput) const;
	// Create hash tree from full tree data
	BOOL	FromBytes(const uint8_t* pInput, uint32_t nInput, uint32_t nHeight, uint64_t nLength);
	// Create hash tree from first level of tree data
	BOOL	FromBytesLevel1(const uint8_t* pInput, uint32_t nInput, uint64_t nLength);

	BOOL	IsAvailable() const;
	BOOL	IsZeroBlock(uint32_t nBlock) const;
	uint32_t	CTigerTree::FindBlockCopy(uint32_t nBlock) const;
	COLORREF CTigerTree::GetColor(uint32_t nBlock) const;
	void	SetHeight(uint32_t nHeight);
	uint32_t	GetHeight() const;
	uint32_t	GetBlockLength() const;
	uint32_t	GetBlockCount() const;

private:
	uint32_t		m_nHeight;
	uint32_t		m_nActualHeight;
	CTigerNode*	m_pNode;
	uint32_t		m_nNodeCount;

// Processing Data
	uint32_t		m_nNodeBase;
	uint32_t		m_nNodePos;
	uint32_t		m_nBaseUsed;
	uint32_t		m_nBlockCount;
	uint32_t		m_nBlockPos;
	CTigerNode*	m_pStackBase;
	CTigerNode*	m_pStackTop;

	mutable CRITICAL_SECTION	m_pSection;

	// Check hash tree integrity (rebuilding missed hashes if needed)
	BOOL	CheckIntegrity() const;
	void	Collapse();
	void	BlocksToNode();
	static void	Tiger(LPCVOID pInput, uint64_t nInput, uint64_t* pOutput, uint64_t* pInput1 = NULL, uint64_t* pInput2 = NULL);
};
