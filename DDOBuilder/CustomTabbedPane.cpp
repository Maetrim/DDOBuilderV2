// CustomTabbedPane.cpp
//
#include "stdafx.h"
#include "CustomTabbedPane.h"
#include "GlobalSupportFunctions.h"
#include "CustomMultiPaneFrameWnd.h"

//---------------------------------------------------------------------------
#pragma warning(push)
#pragma warning(disable: 4407) // warning C4407: cast between different pointer to member representations, compiler may generate incorrect code
BEGIN_MESSAGE_MAP(CCustomTabbedPane, CTabbedPane)
    ON_WM_CREATE()
    ON_MESSAGE(WM_HELPHITTEST, &CCustomTabbedPane::OnHelpHitTest)
END_MESSAGE_MAP()
#pragma warning(pop)

IMPLEMENT_SERIAL(CCustomTabbedPane, CTabbedPane, VERSIONABLE_SCHEMA | 2)

//---------------------------------------------------------------------------
CCustomTabbedPane::CCustomTabbedPane() :
    CTabbedPane(),
    m_hIcon(0)
{
}

CCustomTabbedPane::~CCustomTabbedPane()
{
}

int CCustomTabbedPane::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    // CDockablePane::CreateEx sets the floating frame class before the window
    // is created, so replace it here with the one that draws the pane icon
    m_pMiniFrameRTC = RUNTIME_CLASS(CCustomMultiPaneFrameWnd);
    return CTabbedPane::OnCreate(lpCreateStruct);
}

LRESULT CCustomTabbedPane::OnHelpHitTest(WPARAM, LPARAM lParam)
{
    // Context help on the tab strip: use the help of the pane whose tab was
    // clicked on, else the active tab's pane. lParam is the point in this
    // window's client co-ordinates.
    LRESULT lResult = 0;
    if (m_pTabWnd != NULL && m_pTabWnd->GetSafeHwnd() != NULL)
    {
        CPoint point((short)LOWORD(lParam), (short)HIWORD(lParam));
        ClientToScreen(&point);
        m_pTabWnd->ScreenToClient(&point);
        int iTab = m_pTabWnd->GetTabFromPoint(point);
        if (iTab < 0)
        {
            iTab = m_pTabWnd->GetActiveTab();
        }
        CWnd* pTabWnd = (iTab >= 0) ? m_pTabWnd->GetTabWnd(iTab) : NULL;
        if (pTabWnd != NULL && pTabWnd->GetSafeHwnd() != NULL)
        {
            lResult = pTabWnd->SendMessage(WM_HELPHITTEST, 0, 0);
        }
    }
    return lResult;
}

void CCustomTabbedPane::DrawCaption(CDC* pDC, CRect rectCaption)
{
    const bool bDark = DarkModeEnabled();
    if (bDark)
    {
        // fill the whole caption, including behind the icon, in the dark caption colour
        CMFCVisualManager::GetInstance()->OnDrawPaneCaption(pDC, this, m_bActive, rectCaption, CRect(0, 0, 0, 0));
    }
    int iTab = m_pTabWnd->GetActiveTab();
    if (iTab >= 0)
    {
        HICON hIcon = m_pTabWnd->GetTabHicon(iTab);
        ::DrawIconEx(
                pDC->GetSafeHdc(),
                rectCaption.left+2,
                rectCaption.top+2,
                hIcon,
                ::GetSystemMetrics(SM_CXSMICON),
                ::GetSystemMetrics(SM_CYSMICON),
                0,
                NULL,
                DI_NORMAL);
    }
    CRect rctIcon(rectCaption);
    rctIcon.bottom += 2;
    rctIcon.right = rctIcon.bottom;
    pDC->Draw3dRect(rctIcon,
                bDark ? RGB(120, 120, 120) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDark ? RGB(40, 40, 40) : ::GetSysColor(COLOR_BTNSHADOW));
    // make sure we don't over draw the icon we just drew
    rectCaption.left += ::GetSystemMetrics(SM_CXSMICON) + 4;
    // let the base class draw the rest
    CTabbedPane::DrawCaption(pDC, rectCaption);
}
