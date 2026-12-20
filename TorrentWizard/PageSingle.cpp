#include "StdAfx.h"
#include "TorrentWizard.h"
#include "PageSingle.h"

IMPLEMENT_DYNCREATE(CSinglePage, CWizardPage)

BEGIN_MESSAGE_MAP(CSinglePage, CWizardPage)
	ON_BN_CLICKED(IDC_BROWSE_FILE, OnBrowseFile)
	ON_WM_TIMER()
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CSinglePage property page

CSinglePage::CSinglePage()
	: CWizardPage(CSinglePage::IDD, _T("single"))
{
}

void CSinglePage::DoDataExchange(CDataExchange* pDX)
{
	CWizardPage::DoDataExchange(pDX);

	DDX_Text(pDX, IDC_FILE_NAME, m_sFileName);
	DDX_Text(pDX, IDC_FILE_SIZE, m_sFileSize);
}

/////////////////////////////////////////////////////////////////////////////
// CSinglePage message handlers

void CSinglePage::OnReset() 
{
	m_sFileName.Empty();
	m_sFileSize.Empty();

	UpdateData( FALSE );
}

BOOL CSinglePage::OnSetActive() 
{
	SetWizardButtons( PSWIZB_BACK | PSWIZB_NEXT );

	if ( ! theApp.m_sCommandLineSourceFile.IsEmpty() )
	{
		m_sFileName = theApp.m_sCommandLineSourceFile;
		theApp.m_sCommandLineSourceFile.Empty();

		Next();
	}

	if ( m_sFileName.IsEmpty() )
	{
		SetTimer( 1, 25, NULL );
	}
	else
	{
		Update();
	}

	return CWizardPage::OnSetActive();
}

void CSinglePage::OnTimer(UINT_PTR /*nIDEvent*/) 
{
	KillTimer( 1 );	
	PostMessage( WM_COMMAND, MAKELONG( IDC_BROWSE_FILE, BN_CLICKED ) );
}

void CSinglePage::OnBrowseFile() 
{
	UpdateData( TRUE );
	
	CFileDialog dlg( TRUE, NULL, NULL, OFN_HIDEREADONLY, _T("All Files|*.*||"), this );
	if ( dlg.DoModal() != IDOK ) return;
	
	m_sFileName = dlg.GetPathName();

	Update();
}

void CSinglePage::Update()
{
	HANDLE hFile = CreateFile( CString( _T("\\\\?\\") ) + m_sFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL );
	
	if ( hFile != INVALID_HANDLE_VALUE )
	{
		uint32_t nLow, nHigh;
		nLow = GetFileSize( hFile, &nHigh );
		CloseHandle( hFile );
		
		QWORD nSize = ( (QWORD)nHigh << 32 ) + (QWORD)nLow;
		m_sFileSize = SmartSize( nSize );
	}
	else
	{
		CString strFormat, strMessage;
		strFormat.LoadString( IDS_SINGLE_CANT_OPEN );
		strMessage.Format( strFormat, (LPCTSTR)m_sFileName );
		AfxMessageBox( strMessage, MB_ICONEXCLAMATION );
		
		m_sFileName.Empty();
	}
	
	UpdateData( FALSE );
}

LRESULT CSinglePage::OnWizardBack() 
{
	return IDD_WELCOME_PAGE;
}

LRESULT CSinglePage::OnWizardNext() 
{
	UpdateData();
	
	if ( m_sFileName.IsEmpty() || GetFileAttributes( CString( _T("\\\\?\\") ) + m_sFileName ) == 0xFFFFFFFF )
	{
		AfxMessageBox( IDS_SINGLE_NEED_FILE, MB_ICONEXCLAMATION );
		return -1;
	}
	
	return IDD_TRACKER_PAGE;
}
