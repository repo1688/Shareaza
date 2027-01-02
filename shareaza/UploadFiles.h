#pragma once

#pragma once

class CUploadFile;
class CUploadTransfer;


class CUploadFiles  
{
// Construction
public:
	CUploadFiles();
	virtual ~CUploadFiles();
	
// Attributes
protected:
	std::list< CUploadFile* >	m_pList;

// Operations
public:
	void			Clear();
	CUploadFile*	GetFile(CUploadTransfer* pUpload);
	void			Remove(CUploadTransfer* pTransfer);
	void			MoveToHead(CUploadTransfer* pTransfer);
	void			MoveToTail(CUploadTransfer* pTransfer);
	
// List Access
public:
	const std::list< CUploadFile* >& GetList() const { return m_pList; }
	
	inline intptr_t GetCount() const
	{
		return m_pList.size();
	}

	inline bool Check(CUploadFile* pFile) const
	{
		return std::find( m_pList.begin(), m_pList.end(), pFile ) != m_pList.end();
	}

};

extern CUploadFiles UploadFiles;

