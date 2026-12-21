#pragma once

// MFC 移除阶段 6：CLiveList / CLiveItem 的界面成员（CListCtrl 绑定、拖放图像、
// 排序回调）已删除——本工程已无界面，仅保留数据模型与 SortProc 比较函数
// （MatchObjects 与 CSecureRule/CSecurity 使用）。

class CLiveItem;
class CLiveList;


class CLiveItem
{
	// Phase 1：去掉 CObject 基类 + DECLARE_DYNAMIC（无 CRuntimeClass 依赖）
	// 原：class CLiveItem : public CObject + DECLARE_DYNAMIC(CLiveItem)

public:
	CLiveItem(int32_t nColumns, DWORD_PTR nParam);
	virtual ~CLiveItem();

#ifdef _DEBUG
	// Phase 1：非 virtual 空实现，取代原 CObject::AssertValid()
	// Phase 3: m_nImage/m_pColumn 已从 CArray 替换为 std::vector，vector 无 AssertValid
	void AssertValid() const
	{
		// 基础检查：vector 元素数量一致性（不依赖外部 m_nColumns，避免跨类耦合）
		assert( m_nImage.size() == m_pColumn.size() );
	}
#endif

	void	Set(int32_t nColumn, const std::wstring& sText);
	void	SetImage(int32_t nColumn, int32_t nImage);
	void	SetMaskOverlay(UINT nMaskOverlay);
	void	Format(int32_t nColumn, const wchar_t* pszFormat, ...);

protected:
	DWORD_PTR	m_nParam;
	bool		m_bModified;	// Is data modified?
	UINT		m_nModified;	// Modified columns (bitmask)
	bool		m_bOld;			// Is item old? (marked to deletion)
	UINT		m_nMaskOverlay;
	UINT		m_nMaskState;
	// Phase 3: CArray → std::vector（简单 size/resize/operator[] 语义）
	std::vector< int32_t >		m_nImage;		// Image for each column (-1 : no image, 0..N : image index)
	std::vector< std::wstring >	m_pColumn;		// Text for each column

	friend class CLiveList;
};

typedef CLiveItem* CLiveItemPtr;


class CLiveList
{
	// Phase 1：去掉 CObject 基类 + DECLARE_DYNAMIC（无 CRuntimeClass 依赖）
	// 原：class CLiveList : public CObject + DECLARE_DYNAMIC(CLiveList)

public:
	CLiveList(int32_t nColumns, UINT nHash = 0);
	virtual ~CLiveList();

#ifdef _DEBUG
	// Phase 1：非 virtual 空实现，取代原 CObject::AssertValid()
	void AssertValid() const
	{
		assert( m_nColumns > 0 && m_nColumns < 100 );
		// Phase 3: 原 assert( (&m_pItems) != NULL ) — unordered_map 没有 AssertValid，改为简单 size 检查
		assert( m_pItems.size() < 1000000 );
		assert( (&m_pSection) != NULL );
	}
#endif

	CLiveItem*			Add(DWORD_PTR nParam);
	CLiveItem*			Add(LPVOID pParam);

// Sort Helpers
	static int32_t			SortProc(const wchar_t* sA, const wchar_t* sB, BOOL bNumeric = FALSE);
	static inline BOOL	IsNumber(const wchar_t* pszString);

protected:
	// Phase 3: CMap<DWORD_PTR,DWORD_PTR&,CLiveItem*,CLiveItem*&> → std::unordered_map
	typedef std::unordered_map< DWORD_PTR, CLiveItem* > CLiveItemMap;

	int32_t					m_nColumns;
	CLiveItemMap		m_pItems;
	CRazaCriticalSection	m_pSection;

	void				Clear();
};
