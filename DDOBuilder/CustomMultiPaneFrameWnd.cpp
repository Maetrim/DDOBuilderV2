// CustomMultiPaneFrameWnd.cpp
//
#include "stdafx.h"
#include "CustomMultiPaneFrameWnd.h"
#include "GlobalSupportFunctions.h"

//---------------------------------------------------------------------------
#pragma warning(push)
#pragma warning(disable: 4407) // warning C4407: cast between different pointer to member representations, compiler may generate incorrect code
BEGIN_MESSAGE_MAP(CCustomMultiPaneFrameWnd, CMultiPaneFrameWnd)
    ON_WM_NCPAINT()
END_MESSAGE_MAP()
#pragma warning(pop)

IMPLEMENT_SERIAL(CCustomMultiPaneFrameWnd, CMultiPaneFrameWnd, VERSIONABLE_SCHEMA | 2)

//---------------------------------------------------------------------------
CCustomMultiPaneFrameWnd::CCustomMultiPaneFrameWnd() :
    CMultiPaneFrameWnd()
{
}

CCustomMultiPaneFrameWnd::~CCustomMultiPaneFrameWnd()
{
}

HICON CCustomMultiPaneFrameWnd::CaptionIcon() const
{
    // the frame only has its own caption when it holds a single visible pane
    HICON hIcon = NULL;
    if (GetVisiblePaneCount() == 1)
    {
        CWnd* pWnd = GetFirstVisiblePane();
        CBaseTabbedPane* pTabbedPane = DYNAMIC_DOWNCAST(CBaseTabbedPane, pWnd);
        if (pTabbedPane != NULL)
        {
            // a floating tab group shows the icon of its active tab
            CMFCBaseTabCtrl* pTabWnd = pTabbedPane->GetUnderlyingWindow();
            if (pTabWnd != NULL)
            {
                int iTab = pTabWnd->GetActiveTab();
                if (iTab >= 0)
                {
                    hIcon = pTabWnd->GetTabHicon(iTab);
                }
            }
        }
        else if (pWnd != NULL)
        {
            hIcon = pWnd->GetIcon(FALSE);
        }
    }
    return hIcon;
}

void CCustomMultiPaneFrameWnd::OnNcPaint()
{
    PaintNonClient();
}

// This follows CPaneFrameWnd::OnNcPaint, with the pane's icon drawn at the
// left of the caption and the caption text moved right to make room for it.
// It uses only members of CMultiPaneFrameWnd and its bases, so it can also be
// run for a plain CMultiPaneFrameWnd (see LoadedFrameSubclassProc).
void CCustomMultiPaneFrameWnd::PaintNonClient()
{
    CDockingManager* pDockManager = m_pDockManager != NULL
            ? m_pDockManager
            : afxGlobalUtils.GetDockingManager(GetParent());
    if (pDockManager == NULL || pDockManager->m_bLockUpdate)
    {
        return;
    }

    CWindowDC dc(this);
    CDC* pDC = &dc;
    BOOL bMemDC = FALSE;
    CDC dcMem;
    CBitmap bmp;
    CBitmap* pOldBmp = NULL;

    CRect rectWindow;
    GetWindowRect(rectWindow);
    CRect rect(0, 0, rectWindow.Width(), rectWindow.Height());

    if (dcMem.CreateCompatibleDC(&dc)
            && bmp.CreateCompatibleBitmap(&dc, rect.Width(), rect.Height()))
    {
        // paint off screen to avoid flicker
        bMemDC = TRUE;
        pOldBmp = dcMem.SelectObject(&bmp);
        pDC = &dcMem;
    }

    // the client area is painted by the pane
    CRect rcClient;
    GetClientRect(rcClient);
    ClientToScreen(rcClient);
    rcClient.OffsetRect(-rectWindow.TopLeft());
    dc.ExcludeClipRect(rcClient);

    CRgn rgn;
    if (!m_rectRedraw.IsRectEmpty())
    {
        rgn.CreateRectRgnIndirect(m_rectRedraw);
        dc.SelectClipRgn(&rgn);
    }

    OnDrawBorder(pDC);

    CRect rectCaption;
    GetCaptionRect(rectCaption);
    COLORREF clrText = CMFCVisualManager::GetInstance()->OnFillMiniFrameCaption(
            pDC, rectCaption, this, m_bActive);

    int xBtnsLeft = -1;
    int xBtnsRight = -1;
    for (POSITION pos = m_lstCaptionButtons.GetHeadPosition(); pos != NULL;)
    {
        CMFCCaptionButton* pBtn = (CMFCCaptionButton*)m_lstCaptionButtons.GetNext(pos);
        pBtn->m_clrForeground = clrText;
        if (!pBtn->m_bHidden)
        {
            if (pBtn->m_bLeftAlign)
            {
                xBtnsRight = max(xBtnsRight, pBtn->GetRect().right + 2);
            }
            else
            {
                xBtnsLeft = (xBtnsLeft == -1)
                        ? pBtn->GetRect().left
                        : min(xBtnsLeft, pBtn->GetRect().left);
            }
        }
    }

    CRect rectText = rectCaption;
    if (xBtnsLeft != -1)
    {
        rectText.right = xBtnsLeft;
    }
    if (xBtnsRight != -1)
    {
        rectText.left = xBtnsRight;
    }

    // the pane's icon, in a box the height of the caption, as docked panes show it
    HICON hIcon = CaptionIcon();
    if (hIcon != NULL && rectCaption.Height() > 0)
    {
        const int cxIcon = ::GetSystemMetrics(SM_CXSMICON);
        const int cyIcon = ::GetSystemMetrics(SM_CYSMICON);
        CRect rctIcon(rectText.left, rectCaption.top,
                rectText.left + rectCaption.Height(), rectCaption.bottom);
        ::DrawIconEx(
                pDC->GetSafeHdc(),
                rctIcon.left + (rctIcon.Width() - cxIcon) / 2,
                rctIcon.top + (rctIcon.Height() - cyIcon) / 2,
                hIcon,
                cxIcon,
                cyIcon,
                0,
                NULL,
                DI_NORMAL);
        const bool bDark = DarkModeEnabled();
        pDC->Draw3dRect(rctIcon,
                bDark ? RGB(120, 120, 120) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDark ? RGB(40, 40, 40) : ::GetSysColor(COLOR_BTNSHADOW));
        rectText.left = rctIcon.right + 2;
    }

    // caption text
    pDC->SetBkMode(TRANSPARENT);
    pDC->SetTextColor(clrText);
    CFont* pOldFont = pDC->SelectObject(&(GetGlobalData()->fontBold));
    CString strCaption = GetCaptionText();
    rectText.DeflateRect(2, 0);
    pDC->DrawText(strCaption, rectText, DT_LEFT | DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS);
    pDC->SelectObject(pOldFont);
    pDC->SelectClipRgn(NULL);

    OnDrawCaptionButtons(pDC);

    if (bMemDC)
    {
        CRect rectClip;
        int nClipType = dc.GetClipBox(rectClip);
        if (nClipType != NULLREGION)
        {
            if (nClipType != SIMPLEREGION)
            {
                rectClip = rect;
            }
            dc.BitBlt(rectClip.left, rectClip.top, rectClip.Width(), rectClip.Height(),
                    &dcMem, rectClip.left, rectClip.top, SRCCOPY);
        }
        dcMem.SelectObject(pOldBmp);
    }

    // finish as CPaneFrameWnd::OnNcPaint does (its CWnd::OnNcPaint call),
    // without running that, which would paint the caption again
    DefWindowProc(WM_NCPAINT, 1, 0);
}

//---------------------------------------------------------------------------
// Floating frames restored from a saved layout

LRESULT CALLBACK CCustomMultiPaneFrameWnd::LoadedFrameSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR dwRefData)
{
    UNREFERENCED_PARAMETER(dwRefData);
    switch (uMsg)
    {
    case WM_NCPAINT:
        {
            CMultiPaneFrameWnd* pFrame = DYNAMIC_DOWNCAST(
                    CMultiPaneFrameWnd,
                    CWnd::FromHandlePermanent(hWnd));
            if (pFrame != NULL)
            {
                // CCustomMultiPaneFrameWnd adds no data or virtual functions
                // to CMultiPaneFrameWnd, so its painting code can run for this
                // frame in place of CPaneFrameWnd::OnNcPaint
                static_cast<CCustomMultiPaneFrameWnd*>(pFrame)->PaintNonClient();
                return 0;
            }
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, LoadedFrameSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

BOOL CALLBACK CCustomMultiPaneFrameWnd::UpgradeFrameProc(HWND hWnd, LPARAM lParam)
{
    UNREFERENCED_PARAMETER(lParam);
    CWnd* pWnd = CWnd::FromHandlePermanent(hWnd);
    if (pWnd != NULL
            && pWnd->IsKindOf(RUNTIME_CLASS(CMultiPaneFrameWnd))
            && !pWnd->IsKindOf(RUNTIME_CLASS(CCustomMultiPaneFrameWnd)))
    {
        // SetWindowSubclass does nothing more if this frame already has it
        ::SetWindowSubclass(hWnd, LoadedFrameSubclassProc, 0, 0);
        ::SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
                SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    }
    return TRUE;
}

void CCustomMultiPaneFrameWnd::UpgradeLoadedFloatingFrames()
{
    // floating frames are top level windows of the UI thread
    ::EnumThreadWindows(::GetCurrentThreadId(), UpgradeFrameProc, 0);
}
