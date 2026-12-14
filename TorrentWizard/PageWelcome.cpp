#include "StdAfx.h"
#include "TorrentWizard.h"
#include "PageWelcome.h"

IMPLEMENT_DYNCREATE(CWelcomePage, CWizardPage)

BEGIN_MESSAGE_MAP(CWelcomePage, CWizardPage)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CWelcomePage property page

CWelcomePage::CWelcomePage()
	: CWizardPage(CWelcomePage::IDD, _T("type") )
	, m_nType( 0 )
{
}

void CWelcomePage::DoDataExchange(CDataExchange* pDX)
{
	CWizardPage::DoDataExchange(pDX);

	DDX_Radio(pDX, IDC_TYPE_SINGLE, m_nType);
}

/////////////////////////////////////////////////////////////////////////////
// CWelcomePage message handlers

void CWelcomePage::OnReset()
{
	m_nType = 0;

	UpdateData( FALSE );
}

BOOL CWelcomePage::OnSetActive() 
{
	SetWizardButtons( PSWIZB_NEXT );
	GetSheet()->GetDlgItem( 2 )->EnableWindow( TRUE );

	if ( ! theApp.m_sCommandLineSourceFile.IsEmpty() )
	{
		m_nType = PathIsDirectory( theApp.m_sCommandLineSourceFile ) ? 1 : 0;

		Next();
	}

	UpdateData( FALSE );

	return CWizardPage::OnSetActive();
}

LRESULT CWelcomePage::OnWizardNext() 
{
	UpdateData();
	
	if ( m_nType < 0 )
	{
		AfxMessageBox( IDS_WELCOME_NEED_TYPE, MB_ICONEXCLAMATION );
		return -1;
	}
	
	return m_nType ? IDD_PACKAGE_PAGE : IDD_SINGLE_PAGE;
}
