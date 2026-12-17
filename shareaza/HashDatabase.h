#pragma once

typedef struct
{
	DWORD nIndex;
	DWORD nOffset;
	DWORD nLength;
} HASHDB_INDEX_1000;

typedef struct
{
	DWORD nIndex;
	DWORD nType;
	DWORD nOffset;
	DWORD nLength;
} HASHDB_INDEX_1001, HASHDB_INDEX;

class CTigerTree;
class CED2K;


class CHashDatabase
{
public:
	CHashDatabase();
	~CHashDatabase();

	BOOL	Create();
	void	Close();
	BOOL	DeleteAll(DWORD nIndex);
	BOOL	GetTiger(DWORD nIndex, CTigerTree* pTree);
	BOOL	StoreTiger(DWORD nIndex, CTigerTree* pTree);
	BOOL	DeleteTiger(DWORD nIndex);
	BOOL	GetED2K(DWORD nIndex, CED2K* pSet);
	BOOL	StoreED2K(DWORD nIndex, CED2K* pSet);
	BOOL	DeleteED2K(DWORD nIndex);

	static void Serialize(CArchive& ar, CTigerTree* pTree);
	static void Serialize(CArchive& ar, CED2K* pSet);

protected:
	CRazaCriticalSection m_pSection;
	CString			m_sPath;
	CFile			m_pFile;
	BOOL			m_bOpen;
	DWORD			m_nOffset;
	HASHDB_INDEX*	m_pIndex;
	DWORD			m_nIndex;
	DWORD			m_nBuffer;

	HASHDB_INDEX*	Lookup(DWORD nIndex, DWORD nType) const;
	HASHDB_INDEX*	PrepareToStore(DWORD nIndex, DWORD nType, DWORD nLength);
	BOOL			Erase(DWORD nIndex, DWORD nType);
	BOOL			Commit();
};

extern CHashDatabase LibraryHashDB;
