#include "StdAfx.h"
#include "Shareaza.h"
#include "Settings.h"
#include "QuerySearch.h"
#include "QueryHit.h"
#include "MatchObjects.h"
#include "Network.h"
#include "Packet.h"
#include "Schema.h"
#include "SchemaCache.h"
#include "Library.h"
#include "SharedFile.h"
#include "Downloads.h"
#include "Download.h"
#include "Transfers.h"
#include "Security.h"
#include "MatchListView.h"
#include "RelatedSearch.h"

#include "Skin.h"
#include "CoolInterface.h"
#include "WndMain.h"
#include "WndBaseMatch.h"
#include "WndDownloads.h"
#include "WndSearch.h"
#include "WndLibrary.h"
#include "CoolMenu.h"
#include "ResultFilters.h"

IMPLEMENT_DYNCREATE(CBaseMatchWnd, CPanelWnd)

BEGIN_MESSAGE_MAP(CBaseMatchWnd, CPanelWnd)
	ON_WM_CREATE()
	ON_WM_DESTROY()
	ON_WM_SIZE()
	ON_WM_TIMER()
	ON_WM_CONTEXTMENU()
	ON_WM_MEASUREITEM()
	ON_WM_DRAWITEM()
	ON_UPDATE_COMMAND_UI(ID_SEARCH_DOWNLOAD, &CBaseMatchWnd::OnUpdateSearchDownload)
	ON_COMMAND(ID_SEARCH_DOWNLOAD, &CBaseMatchWnd::OnSearchDownload)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_DOWNLOADNOW, &CBaseMatchWnd::OnUpdateSearchDownloadNow)
	ON_COMMAND(ID_SEARCH_DOWNLOADNOW, &CBaseMatchWnd::OnSearchDownloadNow)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_COPY, &CBaseMatchWnd::OnUpdateSearchCopy)
	ON_COMMAND(ID_SEARCH_COPY, &CBaseMatchWnd::OnSearchCopy)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_CHAT, &CBaseMatchWnd::OnUpdateSearchChat)
	ON_COMMAND(ID_SEARCH_CHAT, &CBaseMatchWnd::OnSearchChat)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FILTER, &CBaseMatchWnd::OnUpdateSearchFilter)
	ON_COMMAND(ID_SEARCH_FILTER, &CBaseMatchWnd::OnSearchFilter)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FILTER_REMOVE, &CBaseMatchWnd::OnUpdateSearchFilterRemove)
	ON_COMMAND(ID_SEARCH_FILTER_REMOVE, &CBaseMatchWnd::OnSearchFilterRemove)
	ON_COMMAND(ID_SEARCH_COLUMNS, &CBaseMatchWnd::OnSearchColumns)
	ON_UPDATE_COMMAND_UI(ID_SECURITY_BAN, &CBaseMatchWnd::OnUpdateSecurityBan)
	ON_COMMAND(ID_SECURITY_BAN, &CBaseMatchWnd::OnSecurityBan)
	ON_UPDATE_COMMAND_UI(ID_HITMONITOR_SEARCH, &CBaseMatchWnd::OnUpdateHitMonitorSearch)
	ON_COMMAND(ID_HITMONITOR_SEARCH, &CBaseMatchWnd::OnHitMonitorSearch)
	ON_WM_MOUSEWHEEL()
	ON_WM_MDIACTIVATE()
	ON_WM_NCLBUTTONDOWN()
	ON_WM_SETCURSOR()
	ON_UPDATE_COMMAND_UI(ID_BROWSE_LAUNCH, &CBaseMatchWnd::OnUpdateBrowseLaunch)
	ON_COMMAND(ID_BROWSE_LAUNCH, &CBaseMatchWnd::OnBrowseLaunch)
	ON_COMMAND(ID_SEARCH_FILTER_RAW, &CBaseMatchWnd::OnSearchFilterRaw)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FOR_THIS, &CBaseMatchWnd::OnUpdateSearchForThis)
	ON_COMMAND(ID_SEARCH_FOR_THIS, &CBaseMatchWnd::OnSearchForThis)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FOR_SIMILAR, &CBaseMatchWnd::OnUpdateSearchForSimilar)
	ON_COMMAND(ID_SEARCH_FOR_SIMILAR, &CBaseMatchWnd::OnSearchForSimilar)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FOR_ARTIST, &CBaseMatchWnd::OnUpdateSearchForArtist)
	ON_COMMAND(ID_SEARCH_FOR_ARTIST, &CBaseMatchWnd::OnSearchForArtist)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FOR_ALBUM, &CBaseMatchWnd::OnUpdateSearchForAlbum)
	ON_COMMAND(ID_SEARCH_FOR_ALBUM, &CBaseMatchWnd::OnSearchForAlbum)
	ON_UPDATE_COMMAND_UI(ID_SEARCH_FOR_SERIES, &CBaseMatchWnd::OnUpdateSearchForSeries)
	ON_COMMAND(ID_SEARCH_FOR_SERIES, &CBaseMatchWnd::OnSearchForSeries)
	ON_EN_KILLFOCUS(IDC_FILTER_BOX, &CBaseMatchWnd::OnKillFocusFilter)
	ON_BN_CLICKED(AFX_IDW_TOOLBAR, &CBaseMatchWnd::OnToolbarReturn)
	ON_BN_DOUBLECLICKED(AFX_IDW_TOOLBAR, &CBaseMatchWnd::OnToolbarEscape)
	ON_UPDATE_COMMAND_UI_RANGE(ID_SCHEMA_MENU_MIN, ID_SCHEMA_MENU_MAX, &CBaseMatchWnd::OnUpdateBlocker)
	ON_UPDATE_COMMAND_UI_RANGE(3000, 3100, &CBaseMatchWnd::OnUpdateFilters)
	ON_COMMAND_RANGE(3000, 3100, &CBaseMatchWnd::OnFilters)
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CBaseMatchWnd construction

CBaseMatchWnd::CBaseMatchWnd() :
	m_pMatches( NULL ),
	m_pCoolMenu( NULL ),
	m_bContextMenu( FALSE ),
	m_tContextMenu( 0 ),
	m_bPaused( TRUE ),
	m_bUpdate( FALSE ),
	m_bBMWActive( TRUE ),
	m_nCacheFiles( 0 ),
	m_tModify( static_cast< DWORD >( time( NULL ) ) ),
	m_tSave( 0 )
{
	m_pMatches = new CMatchList( this );
}

CBaseMatchWnd::~CBaseMatchWnd()
{
	delete m_pMatches;

	if ( m_pCoolMenu ) delete m_pCoolMenu;
}

void CBaseMatchWnd::OnSkinChange()
{
	CPanelWnd::OnSkinChange();

	m_wndList.OnSkinChange();
	m_wndFilter.SetFont( &CoolInterface.m_fntNormal );

	m_wndToolBar.Invalidate();
}

/////////////////////////////////////////////////////////////////////////////
// CBaseMatchWnd message handlers

int CBaseMatchWnd::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
	if ( CPanelWnd::OnCreate( lpCreateStruct ) == -1 ) return -1;

	m_wndList.Create( m_pMatches, this );

	if ( ! m_wndToolBar.Create( this, WS_CHILD|WS_CLIPSIBLINGS|WS_TABSTOP|WS_VISIBLE|CBRS_NOALIGN ) ) return -1;
	m_wndToolBar.SetBarStyle( m_wndToolBar.GetBarStyle() | CBRS_TOOLTIPS | CBRS_BORDER_TOP );
	m_wndToolBar.ModifyStyleEx( 0, WS_EX_CONTROLPARENT );

	if ( ! m_wndFilter.Create( WS_CHILD|WS_TABSTOP|WS_VISIBLE|ES_AUTOHSCROLL, rectDefault, &m_wndToolBar, IDC_FILTER_BOX, _T("Search"), _T("Filter.%.2i") ) ) return -1;

	SetTimer( 2, 500, NULL );

	return 0;
}

void CBaseMatchWnd::OnDestroy()
{
	KillTimer( 2 );

	m_pMatches->m_pSection.Lock();
	m_bPaused = TRUE;
	m_bUpdate = FALSE;
	m_pMatches->m_pSection.Unlock();

	CPanelWnd::OnDestroy();
}

BOOL CBaseMatchWnd::OnCmdMsg(UINT nID, int nCode, void* pExtra, AFX_CMDHANDLERINFO* pHandlerInfo)
{
	if ( m_wndToolBar.m_hWnd )
	{
		if ( m_wndToolBar.OnCmdMsg( nID, nCode, pExtra, pHandlerInfo ) ) return TRUE;
	}

	return CPanelWnd::OnCmdMsg( nID, nCode, pExtra, pHandlerInfo );
}

void CBaseMatchWnd::OnSize(UINT nType, int cx, int cy)
{
	CPanelWnd::OnSize( nType, cx, cy );
	SizeListAndBar( &m_wndList, &m_wndToolBar );
}

void CBaseMatchWnd::OnContextMenu(CWnd* pWnd, CPoint point)
{
	if ( m_wndList.HitTestHeader( point ) && m_wndList.m_pSchema != NULL )
	{
		CMenu* pMenu = CSchemaColumns::BuildColumnMenu( m_wndList.m_pSchema,
			&m_wndList.m_pColumns );

		pMenu->AppendMenu( MF_SEPARATOR, ID_SEPARATOR, (LPCTSTR)NULL );
		CString strText;
		LoadString( strText, IDS_SCHEMAS );
		pMenu->AppendMenu( MF_STRING, ID_SEARCH_COLUMNS, strText + _T("...") );

		m_pCoolMenu = new CCoolMenu();
		m_pCoolMenu->AddMenu( pMenu, TRUE );
		m_pCoolMenu->SetWatermark( Skin.GetWatermark( _T("CCoolMenu") ) );

		UINT nCmd = pMenu->TrackPopupMenu( TPM_LEFTALIGN|TPM_LEFTBUTTON|TPM_RIGHTBUTTON|
			TPM_RETURNCMD, point.x, point.y, this );

		delete pMenu;
		delete m_pCoolMenu;
		m_pCoolMenu = NULL;

		if ( nCmd == ID_SEARCH_COLUMNS )
		{
			OnSearchColumns();
		}
		else if ( nCmd )
		{
			CSchemaMemberList pColumns;
			CSchemaColumns::ToggleColumnHelper( m_wndList.m_pSchema,
				&m_wndList.m_pColumns, &pColumns, nCmd, TRUE );
			m_wndList.SelectSchema( m_wndList.m_pSchema, &pColumns );
		}

		return;
	}

	m_tContextMenu = GetTickCount();
	m_bContextMenu = TRUE;
	SendMessage( WM_CONTEXTMENU, pWnd ? (WPARAM)pWnd->GetSafeHwnd() : 0, MAKELONG( point.x, point.y ) );
	m_bContextMenu = FALSE;
}

void CBaseMatchWnd::OnUpdateBlocker(CCmdUI* pCmdUI)
{
	if ( m_pCoolMenu ) pCmdUI->Enable( TRUE );
	else pCmdUI->ContinueRouting();
}

void CBaseMatchWnd::OnMeasureItem(int /*nIDCtl*/, LPMEASUREITEMSTRUCT lpMeasureItemStruct)
{
	if ( m_pCoolMenu ) m_pCoolMenu->OnMeasureItem( lpMeasureItemStruct );
}

void CBaseMatchWnd::OnDrawItem(int /*nIDCtl*/, LPDRAWITEMSTRUCT lpDrawItemStruct)
{
	if ( m_pCoolMenu ) m_pCoolMenu->OnDrawItem( lpDrawItemStruct );
}

void CBaseMatchWnd::OnDownload(BOOL bAddToHead)
{
	CSingleLock pSingleLock( &m_pMatches->m_pSection, TRUE );
	CList< CMatchFile* > pFiles;
	CList< CQueryHit* > pHits;

	for ( POSITION pos = m_pMatches->m_pSelectedFiles.GetHeadPosition() ; pos ; )
	{
		CMatchFile* pFile = m_pMatches->m_pSelectedFiles.GetNext( pos );

		pSingleLock.Unlock();

		// 界面已剥离：同名文件确认对话框不再提供，直接加入下载。
		pFiles.AddTail( pFile );

		pSingleLock.Lock();
	}

	for ( POSITION pos = m_pMatches->m_pSelectedHits.GetHeadPosition() ; pos ; )
	{
		CQueryHit* pHit = m_pMatches->m_pSelectedHits.GetNext( pos );

		pSingleLock.Unlock();

		// 界面已剥离：同名文件确认对话框不再提供，直接加入下载。
		pHits.AddTail( pHit );

		pSingleLock.Lock();
	}

	pSingleLock.Unlock();

	if ( pFiles.IsEmpty() && pHits.IsEmpty() ) return;

	{
		CSingleLock pTransfersLock( &Transfers.m_pSection, TRUE );

		for ( POSITION pos = pFiles.GetHeadPosition() ; pos ; )
		{
			CMatchFile* pFile = pFiles.GetNext( pos );

			if ( m_pMatches->m_pSelectedFiles.Find( pFile ) != NULL )
			{
				if ( CDownload *pDownload = Downloads.Add( pFile, bAddToHead ) )
				{
					if ( Settings.Downloads.ShowMonitorURLs )
						pDownload->ShowMonitor();
				}
			}

		}

		for ( POSITION pos = pHits.GetHeadPosition() ; pos ; )
		{
			CQueryHit* pHit = pHits.GetNext( pos );

			if ( m_pMatches->m_pSelectedHits.Find( pHit ) != NULL )
			{
				if ( CDownload *pDownload = Downloads.Add( pHit, bAddToHead ) )
				{
					if ( pHit->IsRated() )
					{
						pDownload->AddReview( &pHit->m_pAddress, 2, pHit->m_nRating, pHit->m_sNick, pHit->m_sComments );
					}
					if ( Settings.Downloads.ShowMonitorURLs )
						pDownload->ShowMonitor();
				}
			}
		}
	}

	m_wndList.Invalidate();

	if ( Settings.Search.SwitchToTransfers && ! m_bContextMenu && GetTickCount() > m_tContextMenu + 5000 )
	{
		GetManager()->Open( RUNTIME_CLASS(CDownloadsWnd) );
	}
}

void CBaseMatchWnd::OnUpdateSearchDownload(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( m_pMatches->GetSelectedCount() > 0 );
}

void CBaseMatchWnd::OnSearchDownload()
{
	OnDownload( FALSE );
}

void CBaseMatchWnd::OnUpdateSearchDownloadNow(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( m_pMatches->GetSelectedCount() > 0 );
}

void CBaseMatchWnd::OnSearchDownloadNow()
{
	OnDownload( TRUE );
}

void CBaseMatchWnd::OnUpdateSearchCopy(CCmdUI* pCmdUI)
{
	const bool bShift = ( GetAsyncKeyState( VK_SHIFT ) & 0x8000 ) != 0;

	INT_PTR bSelected = m_pMatches->m_pSelectedFiles.GetCount() + m_pMatches->m_pSelectedHits.GetCount();
	pCmdUI->Enable( bSelected != FALSE );
	pCmdUI->SetText( LoadString( ( bSelected == 1 && ! bShift ) ? IDS_LIBRARY_COPYURI : IDS_LIBRARY_EXPORTURIS ) );
}

void CBaseMatchWnd::OnSearchCopy()
{
	// 界面已剥离：复制 URI / 导出 URI 对话框不再提供。
}

void CBaseMatchWnd::OnUpdateSearchChat(CCmdUI* pCmdUI)
{
	CQueryHit* pHit = m_pMatches->GetSelectedHit();
	pCmdUI->Enable( pHit != NULL && pHit->m_bChat && Settings.Community.ChatEnable );
}

void CBaseMatchWnd::OnSearchChat()
{
	// 界面已剥离：私聊窗口已删除。
}

void CBaseMatchWnd::OnUpdateHitMonitorSearch(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( Network.IsWellConnected() && m_pMatches->GetSelectedCount() == 1 );
}

void CBaseMatchWnd::OnHitMonitorSearch()
{
	// 界面已剥离：新建搜索对话框不再提供。
}

void CBaseMatchWnd::OnUpdateSecurityBan(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( m_pMatches->GetSelectedCount() > 0 );
}

void CBaseMatchWnd::OnSecurityBan()
{
	CSingleLock pLock( &Network.m_pSection, TRUE );

	if ( POSITION posFiles = m_pMatches->m_pSelectedFiles.GetHeadPosition() )
	{
		while ( posFiles )
		{
			CMatchFile* pFile = m_pMatches->m_pSelectedFiles.GetNext( posFiles );
			pFile->Ban( banForever );
		}
	}
	else if ( POSITION posHits = m_pMatches->m_pSelectedHits.GetHeadPosition() )
	{
		while ( posHits )
		{
			CQueryHit* pHit = m_pMatches->m_pSelectedHits.GetNext( posHits );
			pHit->Ban( banForever );
		}
	}
}

void CBaseMatchWnd::OnUpdateBrowseLaunch(CCmdUI* pCmdUI)
{
	CQueryHit* pHit = m_pMatches->GetSelectedHit();
	pCmdUI->Enable( pHit != NULL && pHit->m_bBrowseHost );
}

void CBaseMatchWnd::OnBrowseLaunch()
{
	// 界面已剥离：浏览主机窗口已删除。
}

void CBaseMatchWnd::OnUpdateSearchForThis(CCmdUI* pCmdUI)
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pCmdUI->Enable( pSearch.CanSearchForThis() );
}

void CBaseMatchWnd::OnSearchForThis()
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pLock.Unlock();
	pSearch.RunSearchForThis();
}

void CBaseMatchWnd::OnUpdateSearchForSimilar(CCmdUI* pCmdUI)
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pCmdUI->Enable( pSearch.CanSearchForSimilar() );
}

void CBaseMatchWnd::OnSearchForSimilar()
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pLock.Unlock();
	pSearch.RunSearchForSimilar();
}

void CBaseMatchWnd::OnUpdateSearchForArtist(CCmdUI* pCmdUI)
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pCmdUI->Enable( pSearch.CanSearchForArtist() );
}

void CBaseMatchWnd::OnSearchForArtist()
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pLock.Unlock();
	pSearch.RunSearchForArtist();
}

void CBaseMatchWnd::OnUpdateSearchForAlbum(CCmdUI* pCmdUI)
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pCmdUI->Enable( pSearch.CanSearchForAlbum() );
}

void CBaseMatchWnd::OnSearchForAlbum()
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pLock.Unlock();
	pSearch.RunSearchForAlbum();
}

void CBaseMatchWnd::OnUpdateSearchForSeries(CCmdUI* pCmdUI)
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pCmdUI->Enable( pSearch.CanSearchForSeries() );
}

void CBaseMatchWnd::OnSearchForSeries()
{
	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CRelatedSearch pSearch( m_pMatches->GetSelectedFile( TRUE ) );
	pLock.Unlock();
	pSearch.RunSearchForSeries();
}

void CBaseMatchWnd::OnUpdateSearchFilter(CCmdUI* pCmdUI)
{
	if ( m_pMatches->m_sFilter.GetLength() )
	{
		/*
		int nAmp = m_pMatches->m_sFilter.Find( '&' );

		if ( nAmp >= 0 )
		{
			CString strFilter =	m_pMatches->m_sFilter.Left( nAmp ) + '&' +
								m_pMatches->m_sFilter.Mid( nAmp );
			pCmdUI->SetText( _T("&Filtered by \"") + strFilter + _T("\"...") );
		}
		else
		{
			pCmdUI->SetText( _T("&Filtered by \"") + m_pMatches->m_sFilter + _T("\"...") );
		}
		*/

		pCmdUI->SetCheck( TRUE );
	}
	else
	{
//		pCmdUI->SetText( _T("&Filter Results...") );
		pCmdUI->SetCheck( FALSE );
	}
}

void CBaseMatchWnd::OnSearchFilter()
{
	// 界面已剥离：结果过滤器对话框不再提供。
}

void CBaseMatchWnd::OnSearchFilterRaw()
{
	OnSearchFilter();
}

void CBaseMatchWnd::OnUpdateSearchFilterRemove(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( m_pMatches->m_sFilter.GetLength() );
}

void CBaseMatchWnd::OnSearchFilterRemove()
{
	CWaitCursor pCursor;

	m_pMatches->m_sFilter.Empty();
	m_pMatches->Filter();
	m_bUpdate = TRUE;
	PostMessage( WM_TIMER, 2 );
}

void CBaseMatchWnd::OnUpdateFilters(CCmdUI* pCmdUI)
{
	pCmdUI->Enable( TRUE );
}

void CBaseMatchWnd::OnFilters(UINT nID)
{
	int nFilter = nID - 3000;
	if ( nFilter < 0 || (DWORD)nFilter > m_pMatches->m_pResultFilters->m_nFilters - 1 ) return;

	m_pMatches->m_bFilterBusy		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterBusy;
	m_pMatches->m_bFilterPush		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterPush;
	m_pMatches->m_bFilterUnstable	= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterUnstable;
	m_pMatches->m_bFilterReject		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterReject;
	m_pMatches->m_bFilterLocal		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterLocal;
	m_pMatches->m_bFilterBogus		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterBogus;
	m_pMatches->m_bFilterDRM		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterDRM;
	m_pMatches->m_bFilterAdult		= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterAdult;
	m_pMatches->m_bFilterSuspicious = m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_bFilterSuspicious;
	m_pMatches->m_nFilterMinSize	= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_nFilterMinSize;
	m_pMatches->m_nFilterMaxSize	= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_nFilterMaxSize;
	m_pMatches->m_nFilterSources	= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_nFilterSources;
	m_pMatches->m_sFilter			= m_pMatches->m_pResultFilters->m_pFilters[ nFilter ]->m_sFilter;

	m_pMatches->Filter();
	Invalidate();
}

void CBaseMatchWnd::OnKillFocusFilter()
{
	CString strFilter;
	m_wndFilter.GetWindowText( strFilter );

	if ( strFilter != m_pMatches->m_sFilter )
	{
		CWaitCursor pCursor;

		m_pMatches->m_sFilter = strFilter;
		m_pMatches->Filter();
		m_bUpdate = TRUE;
		PostMessage( WM_TIMER, 2 );
	}
}

void CBaseMatchWnd::OnToolbarReturn()
{
	if ( GetFocus() == &m_wndFilter ) OnKillFocusFilter();
}

void CBaseMatchWnd::OnToolbarEscape()
{
	if ( GetFocus() == &m_wndFilter )
	{
		m_wndFilter.SetWindowText( m_pMatches->m_sFilter );
		m_wndList.SetFocus();
	}
}

void CBaseMatchWnd::OnSearchColumns()
{
	// 界面已剥离：列选择对话框不再提供，可通过右键列菜单切换。
}

BOOL CBaseMatchWnd::OnMouseWheel(UINT nFlags, short zDelta, CPoint pt)
{
	m_wndList.PostMessage( WM_MOUSEWHEEL, MAKELONG( nFlags, zDelta ), MAKELONG( pt.x, pt.y ) );
	return TRUE;
}

void CBaseMatchWnd::OnMDIActivate(BOOL bActivate, CWnd* pActivateWnd, CWnd* pDeactivateWnd)
{
	if ( m_bPanelMode && bActivate )
	{
		CRect rcParent, rcChild;
		GetWindowRect( &rcChild );
		GetParent()->GetClientRect( &rcParent );

		if ( rcParent.Width() != rcChild.Width() || rcParent.Height() != rcChild.Height() )
		{
			SetWindowPos( NULL, 0, 0, rcParent.Width(), rcParent.Height(), SWP_FRAMECHANGED );
			RedrawWindow( NULL, NULL, RDW_INVALIDATE | RDW_UPDATENOW | RDW_ERASE | RDW_FRAME );
		}
	}
	else if ( ! bActivate )
	{
		m_bBMWActive = FALSE;
		m_pMatches->ClearNew();
		m_wndList.Invalidate();
	}

	m_wndList.EnableTips( bActivate );

	CPanelWnd::OnMDIActivate( bActivate, pActivateWnd, pDeactivateWnd );
}

void CBaseMatchWnd::OnTimer(UINT_PTR nIDEvent)
{
	if ( m_wndFilter.m_hWnd == NULL ) return;

//	DWORD nNow = GetTickCount();

	if ( nIDEvent == 1 )
	{
		if ( GetFocus() != &m_wndFilter )
		{
			CString strFilter;
			m_wndFilter.GetWindowText( strFilter );

			if ( strFilter != m_pMatches->m_sFilter )
			{
				m_wndFilter.SetWindowText( m_pMatches->m_sFilter );
			}
		}

		BOOL bActive = ( GetMainWnd()->m_pWindows.GetActive() == this );

		if ( bActive )
		{
			if ( HWND hFore = ::GetForegroundWindow() )
			{
				DWORD nProcessID;
				GetWindowThreadProcessId( hFore, &nProcessID );
				bActive &= ( nProcessID == GetCurrentProcessId() );
			}
		}

		if ( m_bBMWActive != bActive )
		{
			m_bBMWActive = bActive;

			if ( ! m_bBMWActive )
			{
				m_pMatches->ClearNew();
				m_wndList.Invalidate();
			}
		}

		if ( m_pMatches->m_nFilteredFiles == 0 ) UpdateMessages( FALSE );
	}
	else if ( ( nIDEvent == 2 && m_bUpdate ) || nIDEvent == 7 )
	{
		CSingleLock pLock( &m_pMatches->m_pSection );

		if ( pLock.Lock( 50 ) )
		{
			m_bUpdate = FALSE;
			m_wndList.Update();
			UpdateMessages();

			if ( m_pMatches->m_nFilteredFiles != m_nCacheFiles )
			{
				m_nCacheFiles = m_pMatches->m_nFilteredFiles;
				SetAlert();
			}
		}
		else
		{
			m_bUpdate = TRUE;
			PostMessage( WM_TIMER, 2 );
		}
	}


	// Lazy save
	if ( m_tModify )
	{
		DWORD tTime = static_cast< DWORD >( time( NULL ) );
		if ( tTime - m_tSave > 1000 && tTime - m_tModify > 10 )
		{
			m_tModify = 0;

			if ( IsKindOf( RUNTIME_CLASS(CSearchWnd) ) )
				GetManager()->SaveSearchWindows();

			m_tSave = static_cast< DWORD >( time( NULL ) );
		}
	}
}

void CBaseMatchWnd::SanityCheck()
{
	if ( ! Settings.Search.SanityCheck )
		return;

	m_wndList.DestructiveUpdate();

	CQuickLock pLock( m_pMatches->m_pSection );

	m_pMatches->SanityCheck();

	m_pMatches->Filter();
	m_bUpdate = TRUE;
	PostMessage( WM_TIMER, 2 );
}

void CBaseMatchWnd::UpdateMessages(BOOL /*bActive*/)
{
}

/////////////////////////////////////////////////////////////////////////////
// CBaseMatchWnd generic view

HRESULT CBaseMatchWnd::GetGenericView(IGenericView** ppView)
{
	if ( m_pMatches == NULL ) return S_FALSE;
	CRuntimeClass* pClass = GetRuntimeClass();
	*ppView = CMatchListView::Attach( CString( pClass->m_lpszClassName ), m_pMatches );
	return S_OK;
}

/////////////////////////////////////////////////////////////////////////////
// CBaseMatchWnd serialize

void CBaseMatchWnd::Serialize(CArchive& ar)
{
	m_tModify = 0;

	CSingleLock pLock( &m_pMatches->m_pSection, TRUE );
	CString strSchema;

	if ( ar.IsStoring() )
	{
		if ( m_pMatches->m_pSchema )
		{
			ar << m_pMatches->m_pSchema->GetURI();
		}
		else
		{
			ar << strSchema;
		}
	}
	else
	{
		m_bBMWActive = TRUE;
		m_bPaused = TRUE;
		m_bUpdate = TRUE;
		m_nCacheFiles = 0;

		ar >> strSchema;
		if ( CSchemaPtr pSchema = SchemaCache.Get( strSchema ) )
		{
			CSchemaMemberList pColumns;
			CSchemaColumns::LoadColumns( pSchema, &pColumns );
			m_wndList.SelectSchema( pSchema, &pColumns );
		}
	}

	try
	{
		m_pMatches->Serialize( ar );
	}
	catch ( CException* pException )
	{
		pException->Delete();
		m_pMatches->Clear();
	}

	m_tSave = static_cast< DWORD >( time( NULL ) );
}
