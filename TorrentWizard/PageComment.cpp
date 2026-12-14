#include "StdAfx.h"
#include "TorrentWizard.h"
#include "PageComment.h"

IMPLEMENT_DYNCREATE(CCommentPage, CWizardPage)

BEGIN_MESSAGE_MAP(CCommentPage, CWizardPage)
END_MESSAGE_MAP()


/////////////////////////////////////////////////////////////////////////////
// CCommentPage property page

CCommentPage::CCommentPage()
	: CWizardPage(CCommentPage::IDD, _T("comment"))
{
}

void CCommentPage::DoDataExchange(CDataExchange* pDX)
{
	CWizardPage::DoDataExchange(pDX);

	DDX_Text(pDX, IDC_COMMENT, m_sComment);
	DDX_Text(pDX, IDC_SOURCE, m_sSource);
}

/////////////////////////////////////////////////////////////////////////////
// CCommentPage message handlers

BOOL CCommentPage::OnInitDialog() 
{
	CWizardPage::OnInitDialog();

	m_sComment = theApp.GetProfileString( _T("Comments"), _T("Comment") );
	m_sSource = theApp.GetProfileString( _T("Comments"), _T("Source") );

	UpdateData( FALSE );

	return TRUE;
}

void CCommentPage::OnReset() 
{
}

BOOL CCommentPage::OnSetActive() 
{
	SetWizardButtons( PSWIZB_BACK | PSWIZB_NEXT );

	if ( ! theApp.m_sCommandLineComment.IsEmpty() )
	{
		m_sComment = theApp.m_sCommandLineComment;
		theApp.m_sCommandLineComment.Empty();

		Next();
	}

	UpdateData( FALSE );

	return CWizardPage::OnSetActive();
}

LRESULT CCommentPage::OnWizardBack() 
{
	SaveComments();

	return IDD_TRACKER_PAGE;
}

LRESULT CCommentPage::OnWizardNext() 
{
	SaveComments();

	return IDD_OUTPUT_PAGE;
}

void CCommentPage::SaveComments()
{
	UpdateData();

	theApp.WriteProfileString( _T("Comments"), _T("Comment"), m_sComment );
	theApp.WriteProfileString( _T("Comments"), _T("Source"), m_sSource );
}
