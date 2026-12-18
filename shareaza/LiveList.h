#pragma once

class CLiveItem;
class CLiveList;


class CLiveItem
{
	// Phase 1：去掉 CObject 基类 + DECLARE_DYNAMIC（无 CRuntimeClass 依赖）
	// 原：class CLiveItem : public CObject + DECLARE_DYNAMIC(CLiveItem)

public:
	CLiveItem(int nColumns, DWORD_PTR nParam);
	virtual ~CLiveItem();

#ifdef _DEBUG
	// Phase 1：非 virtual 空实现，取代原 CObject::AssertValid()
	// Phase 3: m_nImage/m_pColumn 已从 CArray 替换为 std::vector，vector 无 AssertValid
	void AssertValid() const
	{
		// 基础检查：vector 元素数量一致性（不依赖外部 m_nColumns，避免跨类耦合）
		ASSERT( m_nImage.size() == m_pColumn.size() );
	}
#endif

	void	Set(int nColumn, const CString& sText);
	void	SetImage(int nColumn, int nImage);
	void	SetMaskOverlay(UINT nMaskOverlay);
	void	Format(int nColumn, LPCTSTR pszFormat, ...);

	int		Add(CListCtrl* pCtrl, int nItem, int nColumns);
	BOOL	Update(CListCtrl* pCtrl, int nItem, int nColumns);
	BOOL	SetImage(CListCtrl* pCtrl, LPARAM nParam, int nColumn, int nImageIndex);

protected:
	DWORD_PTR	m_nParam;
	bool		m_bModified;	// Is data modified?
	UINT		m_nModified;	// Modified columns (bitmask)
	bool		m_bOld;			// Is item old? (marked to deletion)
	UINT		m_nMaskOverlay;
	UINT		m_nMaskState;
	// Phase 3: CArray → std::vector（简单 size/resize/operator[] 语义）
	std::vector< int >		m_nImage;		// Image for each column (-1 : no image, 0..N : image index)
	std::vector< CString >	m_pColumn;		// Text for each column

	friend class CLiveList;
};

typedef CLiveItem* CLiveItemPtr;


class CLiveList
{
	// Phase 1：去掉 CObject 基类 + DECLARE_DYNAMIC（无 CRuntimeClass 依赖）
	// 原：class CLiveList : public CObject + DECLARE_DYNAMIC(CLiveList)

public:
	CLiveList(int nColumns, UINT nHash = 0);
	virtual ~CLiveList();

	static CBitmap		m_bmSortAsc;
	static CBitmap		m_bmSortDesc;

#ifdef _DEBUG
	// Phase 1：非 virtual 空实现，取代原 CObject::AssertValid()
	void AssertValid() const
	{
		ASSERT( m_nColumns > 0 && m_nColumns < 100 );
		// Phase 3: ASSERT_VALID(&m_pItems) — unordered_map 没有 AssertValid，改为简单 size 检查
		ASSERT( m_pItems.size() < 1000000 );
		ASSERT_VALID( &m_pSection );
	}
#endif

	CLiveItem*			Add(DWORD_PTR nParam);
	CLiveItem*			Add(LPVOID pParam);
	void				Apply(CListCtrl* pCtrl, BOOL bSort = FALSE);

// Sort Helpers
	static void			Sort(CListCtrl* pCtrl, int nColumn = -1, BOOL bGraphic = TRUE);
	static int CALLBACK	SortCallback(LPARAM lParam1, LPARAM lParam2, LPARAM lParamSort);
	static bool			Less(const CLiveItemPtr& _Left, const CLiveItemPtr& _Right, int nSortColumn);
	static int			SortProc(LPCTSTR sA, LPCTSTR sB, BOOL bNumeric = FALSE);
	static inline BOOL	IsNumber(LPCTSTR pszString);

// Drag Helpers
	static HBITMAP		CreateDragImage(CListCtrl* pList, const CPoint& ptMouse, CPoint& ptMiddle);
	static CImageList*	CreateDragImage(CListCtrl* pList, const CPoint& ptMouse);

protected:
	// Phase 3: CMap<DWORD_PTR,DWORD_PTR&,CLiveItem*,CLiveItem*&> → std::unordered_map
	typedef std::unordered_map< DWORD_PTR, CLiveItem* > CLiveItemMap;

	int					m_nColumns;
	CLiveItemMap		m_pItems;
	CRazaCriticalSection	m_pSection;

	void				Clear();
};


#ifndef CDRF_NOTIFYSUBITEMDRAW

#define LVS_EX_DOUBLEBUFFER 	0x00010000
#define LVS_EX_NOHSCROLL        0x10000000
#define LVS_EX_FLATSB			0x00000100
#define LVS_EX_REGIONAL			0x00000200
#define LVS_EX_INFOTIP			0x00000400
#define LVS_EX_LABELTIP			0x00004000
#define LVS_EX_UNDERLINEHOT		0x00000800
#define LVS_EX_UNDERLINECOLD	0x00001000
#define LVS_EX_MULTIWORKAREAS	0x00002000

#define CDRF_NOTIFYSUBITEMDRAW  0x00000020
#define CDDS_SUBITEM            0x00020000

#define LVM_GETSUBITEMRECT      (LVM_FIRST + 56)
#define ListView_GetSubItemRect(hwnd, iItem, iSubItem, code, prc) \
        (BOOL)SNDMSG((hwnd), LVM_GETSUBITEMRECT, (WPARAM)(int)(iItem), \
                ((prc) ? ((((LPRECT)(prc))->top = iSubItem), (((LPRECT)(prc))->left = code), (LPARAM)(prc)) : (LPARAM)(LPRECT)NULL))

/*
typedef struct tagLVHITTESTINFOEX
{
    POINT pt;
    UINT flags;
    int iItem;
    int iSubItem;
} LVHITTESTINFOEX, FAR* LPLVHITTESTINFOEX;

#define LVM_SUBITEMHITTEST      (LVM_FIRST + 57)
#define ListView_SubItemHitTest(hwnd, plvhti) \
        (int)SNDMSG((hwnd), LVM_SUBITEMHITTEST, 0, (LPARAM)(LPLVHITTESTINFOEX)(plvhti))
*/

#endif



