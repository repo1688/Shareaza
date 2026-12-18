#pragma once

class CLibraryList;
class CLibraryFile;
class CLibraryFolder;
class CAlbumFolder;


class CLibraryListItem
{
public:
	CLibraryListItem();
	CLibraryListItem(DWORD val);
	CLibraryListItem(const CLibraryFile* val);
	CLibraryListItem(CAlbumFolder* val);
	CLibraryListItem(CLibraryFolder* val);
	CLibraryListItem(const CLibraryListItem& val);
	bool operator == (const CLibraryListItem& val) const;
	bool operator != (const CLibraryListItem& val) const;
	operator DWORD () const;
	operator CLibraryFile* () const;
	operator CAlbumFolder* () const;
	operator CLibraryFolder* () const;
	CLibraryListItem& operator = (const CLibraryListItem& val);

public:
	enum {
		Empty = 0, LibraryFile, AlbumFolder, LibraryFolder
	}					Type;

protected:
	union {
		DWORD			dwLibraryFile;
		CAlbumFolder*	pAlbumFolder;
		CLibraryFolder*	pLibraryFolder;
	};
};


typedef CComObjectPtr< CLibraryList > CLibraryListPtr;


class CLibraryList : public CComObject
{

public:
	CLibraryList();

	inline INT_PTR GetCount() const
	{
		return (INT_PTR)m_List.size();
	}

	inline BOOL IsEmpty() const
	{
		return m_List.empty();
	}

	inline const CLibraryListItem& GetHead()const 
	{
		return m_List.front();
	}

	inline CLibraryListItem& GetTail()
	{
		return m_List.back();
	}

	inline POSITION GetHeadPosition() const
	{
		// POSITION hack: 堆分配 iterator 存成 void*
		if ( m_List.empty() ) return NULL;
		auto pIt = new CListCompat<CLibraryListItem>::const_iterator( m_List.begin() );
		return (POSITION)pIt;
	}

	inline POSITION GetTailPosition() const
	{
		if ( m_List.empty() ) return NULL;
		auto pIt = new CListCompat<CLibraryListItem>::const_iterator( std::prev( m_List.end() ) );
		return (POSITION)pIt;
	}

	inline CLibraryListItem GetPrev(POSITION& pos) const
	{
		// GetPrev: 先 -- 再取值（MFC CList::GetPrev 语义）
		auto pIt = (CListCompat<CLibraryListItem>::const_iterator*)pos;
		--(*pIt);
		CLibraryListItem val = *(*pIt);
		if ( *pIt == m_List.begin() )
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}

	inline CLibraryListItem GetNext(POSITION& pos) const
	{
		auto pIt = (CListCompat<CLibraryListItem>::const_iterator*)pos;
		CLibraryListItem val = *(*pIt);
		++(*pIt);
		if ( *pIt == m_List.end() )
		{
			delete pIt;
			pos = NULL;
		}
		return val;
	}

	inline POSITION AddHead(CLibraryListItem nItem)
	{
		m_List.push_front( nItem );
		auto pIt = new CListCompat<CLibraryListItem>::const_iterator( m_List.begin() );
		return (POSITION)pIt;
	}

	inline POSITION AddTail(CLibraryListItem nItem)
	{
		m_List.push_back( nItem );
		auto pIt = new CListCompat<CLibraryListItem>::const_iterator( std::prev( m_List.end() ) );
		return (POSITION)pIt;
	}

	inline POSITION CheckAndAdd(CLibraryListItem nItem)
	{
		return ( Find( nItem ) == NULL ) ? AddTail( nItem ) : NULL;
	}

	inline CLibraryListItem RemoveHead()
	{
		CLibraryListItem val = m_List.front();
		m_List.pop_front();
		return val;
	}

	inline CLibraryListItem RemoveTail()
	{
		CLibraryListItem val = m_List.back();
		m_List.pop_back();
		return val;
	}

	inline void RemoveAt(POSITION pos)
	{
		auto pIt = (CListCompat<CLibraryListItem>::iterator*)pos;
		m_List.erase( *pIt );
		delete pIt;
	}

	inline void RemoveAll()
	{
		// 注意：所有悬空的 POSITION 里存的 iterator* 都指向堆对象，
		// 但调用 RemoveAll 后这些 POSITION 都不再使用了（外部应该清空）
		m_List.clear();
	}

	inline POSITION Find(CLibraryListItem nItem) const
	{
		auto it = std::find( m_List.begin(), m_List.end(), nItem );
		if ( it == m_List.end() ) return NULL;
		auto pIt = new CListCompat<CLibraryListItem>::const_iterator( it );
		return (POSITION)pIt;
	}

	CLibraryFile*	GetNextFile(POSITION& pos);
	INT_PTR			Merge(const CLibraryList* pList);

protected:
	virtual ~CLibraryList();

	CListCompat<CLibraryListItem> m_List;

private:
	CLibraryList(const CLibraryList&);
	CLibraryList& operator=(const CLibraryList&);
};
