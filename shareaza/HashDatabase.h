#pragma once

typedef struct
{
	uint32_t nIndex;
	uint32_t nType;
	uint32_t nOffset;
	uint32_t nLength;
} HASHDB_INDEX;

class CTigerTree;
class CED2K;


class CHashDatabase
{
public:
	CHashDatabase();
	~CHashDatabase();

	BOOL	Create();
	void	Close();
	BOOL	DeleteAll(uint32_t nIndex);
	BOOL	GetTiger(uint32_t nIndex, CTigerTree* pTree);
	BOOL	StoreTiger(uint32_t nIndex, CTigerTree* pTree);
	BOOL	DeleteTiger(uint32_t nIndex);
	BOOL	GetED2K(uint32_t nIndex, CED2K* pSet);
	BOOL	StoreED2K(uint32_t nIndex, CED2K* pSet);
	BOOL	DeleteED2K(uint32_t nIndex);


protected:
	CRazaCriticalSection m_pSection;
	std::wstring			m_sPath;
	BOOL			m_bOpen;
	uint32_t			m_nOffset;
	HASHDB_INDEX*	m_pIndex;
	uint32_t			m_nIndex;
	uint32_t			m_nBuffer;

	// Hash database is stored as XML: record payloads are kept in memory
	// (m_oData) and indexed by m_pIndex (nOffset is relative to m_oData).
	std::vector< uint8_t >	m_oData;
	uint32_t			m_tLastCommit;
	bool			m_bDirty;

	HASHDB_INDEX*	Lookup(uint32_t nIndex, uint32_t nType) const;
	HASHDB_INDEX*	PrepareToStore(uint32_t nIndex, uint32_t nType, uint32_t nLength);
	BOOL			Erase(uint32_t nIndex, uint32_t nType);
	BOOL			Commit();
	bool			LoadXML();
	bool			SaveXML();
};

extern CHashDatabase LibraryHashDB;
