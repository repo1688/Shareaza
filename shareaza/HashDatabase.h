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

	bool	Create();
	void	Close();
	bool	DeleteAll(uint32_t nIndex);
	bool	GetTiger(uint32_t nIndex, CTigerTree* pTree);
	bool	StoreTiger(uint32_t nIndex, CTigerTree* pTree);
	bool	DeleteTiger(uint32_t nIndex);
	bool	GetED2K(uint32_t nIndex, CED2K* pSet);
	bool	StoreED2K(uint32_t nIndex, CED2K* pSet);
	bool	DeleteED2K(uint32_t nIndex);


protected:
	std::recursive_mutex m_pSection;
	std::wstring			m_sPath;
	bool			m_bOpen;
	uint32_t			m_nOffset;
	HASHDB_INDEX*	m_pIndex;
	uint32_t			m_nIndex;
	uint32_t			m_nBuffer;

	// Hash database is stored as XML: record payloads are kept in memory
	// (m_oData) and indexed by m_pIndex (nOffset is relative to m_oData).
	std::vector< uint8_t >	m_oData;
	uint64_t			m_tLastCommit;
	bool			m_bDirty;

	HASHDB_INDEX*	Lookup(uint32_t nIndex, uint32_t nType) const;
	HASHDB_INDEX*	PrepareToStore(uint32_t nIndex, uint32_t nType, uint32_t nLength);
	bool			Erase(uint32_t nIndex, uint32_t nType);
	bool			Commit();
	bool			LoadXML();
	bool			SaveXML();
};

extern CHashDatabase LibraryHashDB;
