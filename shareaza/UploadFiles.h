#if !defined(AFX_UPLOADFILES_H__0F70ABF7_91B7_436B_A235_C3D01DB0D7F6__INCLUDED_)
#define AFX_UPLOADFILES_H__0F70ABF7_91B7_436B_A235_C3D01DB0D7F6__INCLUDED_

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
	
	inline INT_PTR GetCount() const
	{
		return m_pList.size();
	}

	inline BOOL Check(CUploadFile* pFile) const
	{
		return std::find( m_pList.begin(), m_pList.end(), pFile ) != m_pList.end();
	}

};

extern CUploadFiles UploadFiles;

#endif // !defined(AFX_UPLOADFILES_H__0F70ABF7_91B7_436B_A235_C3D01DB0D7F6__INCLUDED_)
