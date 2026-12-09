// ControlToolTip.cpp
//
#include "stdafx.h"
#include "ControlToolTip.h"

namespace
{
    const UINT c_pollPeriod = 100;      // ms, mouse position check while over a control with a tip
    const UINT_PTR c_toolId = 1;
    const int c_maxTipWidth = 800;      // allows multi-line tips
}

CControlToolTip::CControlToolTip() :
    m_pOwner(NULL),
    m_bEnabled(true),
    m_hControl(NULL),
    m_hoverStart(0),
    m_bShown(false),
    m_bDismissed(false),
    m_bPolling(false)
{
}

CControlToolTip::~CControlToolTip()
{
    StopPolling();
}

void CControlToolTip::Create(CWnd* pOwner, TipTextFn fnTipText)
{
    m_pOwner = pOwner;
    m_fnTipText = fnTipText;
    // a tracking tooltip is used as it has no auto hide timeout, it is
    // shown/hidden here as the mouse moves over/off the owner's controls
    // topmost, else it can be hidden behind floating panes, which are
    // owned by the main frame the same as this tooltip window
    if (m_tooltip.CreateEx(pOwner, TTS_NOPREFIX | TTS_ALWAYSTIP, WS_EX_TOPMOST))
    {
        TOOLINFO ti;
        InitToolInfo(&ti);
        ti.uFlags = TTF_TRACK | TTF_ABSOLUTE;
        ti.lpszText = const_cast<LPSTR>("");
        m_tooltip.SendMessage(TTM_ADDTOOL, 0, (LPARAM)&ti);
        m_tooltip.SetMaxTipWidth(c_maxTipWidth);
    }
}

void CControlToolTip::Enable(bool bEnable)
{
    m_bEnabled = bEnable;
    if (!bEnable)
    {
        Hide();
        m_hControl = NULL;
        StopPolling();
    }
}

void CControlToolTip::RelayEvent(const MSG* pMsg)
{
    if (m_bEnabled
            && m_pOwner != NULL
            && m_tooltip.GetSafeHwnd() != NULL
            && (pMsg->hwnd == m_pOwner->GetSafeHwnd()
                    || ::IsChild(m_pOwner->GetSafeHwnd(), pMsg->hwnd)))
    {
        switch (pMsg->message)
        {
        case WM_MOUSEMOVE:
            Update();
            break;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_MOUSEWHEEL:
        case WM_KEYDOWN:
        case WM_SYSKEYDOWN:
            // like a standard tooltip, any click or key press hides it and
            // it stays hidden until the mouse moves to another control
            Hide();
            m_bDismissed = true;
            break;
        }
    }
}

void CALLBACK CControlToolTip::OnPollTimer(HWND hWnd, UINT msg, UINT_PTR idEvent, DWORD time)
{
    UNREFERENCED_PARAMETER(hWnd);
    UNREFERENCED_PARAMETER(msg);
    UNREFERENCED_PARAMETER(time);
    // the timer id is the object pointer
    CControlToolTip* pThis = reinterpret_cast<CControlToolTip*>(idEvent);
    pThis->Update();
}

void CControlToolTip::StartPolling()
{
    if (!m_bPolling && m_tooltip.GetSafeHwnd() != NULL)
    {
        ::SetTimer(m_tooltip.GetSafeHwnd(), reinterpret_cast<UINT_PTR>(this), c_pollPeriod, &CControlToolTip::OnPollTimer);
        m_bPolling = true;
    }
}

void CControlToolTip::StopPolling()
{
    if (m_bPolling && m_tooltip.GetSafeHwnd() != NULL)
    {
        ::KillTimer(m_tooltip.GetSafeHwnd(), reinterpret_cast<UINT_PTR>(this));
    }
    m_bPolling = false;
}

HWND CControlToolTip::ControlUnderCursor() const
{
    // find the owner's child control the mouse is over, including disabled
    // controls (which do not receive mouse messages themselves)
    HWND hOwner = m_pOwner->GetSafeHwnd();
    HWND hControl = NULL;
    CPoint point;
    ::GetCursorPos(&point);
    HWND hWnd = ::WindowFromPoint(point);
    if (hWnd == hOwner)
    {
        // over the window itself or a disabled control, use the first visible
        // child in z order that contains the point, as MFC tooltips do
        HWND hChild = ::GetWindow(hOwner, GW_CHILD);
        while (hChild != NULL && hControl == NULL)
        {
            CRect rect;
            ::GetWindowRect(hChild, &rect);
            if ((::GetWindowLong(hChild, GWL_STYLE) & WS_VISIBLE)
                    && rect.PtInRect(point))
            {
                hControl = hChild;
            }
            hChild = ::GetWindow(hChild, GW_HWNDNEXT);
        }
    }
    else if (hWnd != NULL && ::IsChild(hOwner, hWnd))
    {
        // walk up to the owner's direct child (e.g. the edit within a combo box)
        while (::GetParent(hWnd) != hOwner)
        {
            hWnd = ::GetParent(hWnd);
        }
        hControl = hWnd;
    }
    return hControl;
}

void CControlToolTip::Update()
{
    HWND hControl = (m_bEnabled && m_pOwner != NULL) ? ControlUnderCursor() : NULL;
    if (hControl != m_hControl)
    {
        // mouse has moved to a different control (or off them)
        Hide();
        m_hControl = hControl;
        m_hoverStart = ::GetTickCount();
        m_bDismissed = false;
        CString text;
        if (hControl != NULL
                && m_fnTipText
                && m_fnTipText(::GetDlgCtrlID(hControl), &text))
        {
            // this control has a tip, watch the mouse until it is shown
            // and then until the mouse leaves the control
            StartPolling();
        }
        else
        {
            StopPolling();
        }
    }
    else if (hControl != NULL
            && m_bPolling
            && !m_bShown
            && !m_bDismissed
            && ::GetTickCount() - m_hoverStart >= ::GetDoubleClickTime())
    {
        // hovered long enough (standard tooltip initial delay), show it
        Show();
    }
}

void CControlToolTip::InitToolInfo(TOOLINFO* pTi) const
{
    ZeroMemory(pTi, sizeof(TOOLINFO));
    // the app does not use common controls v6 (no manifest dependency in a
    // MultiByte build), and the v5 tooltip control rejects the full size
    // TOOLINFO (it includes lpReserved). The V2 size is accepted by both.
    pTi->cbSize = CCSIZEOF_STRUCT(TOOLINFO, lParam);
    pTi->hwnd = m_pOwner->GetSafeHwnd();
    pTi->uId = c_toolId;
}

void CControlToolTip::Show()
{
    if (m_fnTipText && m_fnTipText(::GetDlgCtrlID(m_hControl), &m_tipText))
    {
        TOOLINFO ti;
        InitToolInfo(&ti);
        ti.lpszText = m_tipText.GetBuffer();
        m_tooltip.SendMessage(TTM_UPDATETIPTEXT, 0, (LPARAM)&ti);
        m_tipText.ReleaseBuffer();
        // show it below the mouse cursor, kept on the monitor
        CPoint point;
        ::GetCursorPos(&point);
        int cursorHeight = ::GetSystemMetrics(SM_CYCURSOR);
        point.y += cursorHeight / 2;
        m_tooltip.SendMessage(TTM_TRACKPOSITION, 0, MAKELPARAM(point.x, point.y));
        m_tooltip.SetWindowPos(&CWnd::wndTopMost, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
        m_tooltip.SendMessage(TTM_TRACKACTIVATE, TRUE, (LPARAM)&ti);
        CRect rectTip;
        m_tooltip.GetWindowRect(&rectTip);
        MONITORINFO mi;
        mi.cbSize = sizeof(MONITORINFO);
        if (::GetMonitorInfo(::MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &mi))
        {
            CRect work(mi.rcWork);
            CPoint adjusted(rectTip.TopLeft());
            if (rectTip.right > work.right) adjusted.x -= rectTip.right - work.right;
            if (rectTip.bottom > work.bottom) adjusted.y = point.y - cursorHeight - rectTip.Height();
            if (adjusted.x < work.left) adjusted.x = work.left;
            if (adjusted.y < work.top) adjusted.y = work.top;
            if (adjusted != rectTip.TopLeft())
            {
                m_tooltip.SendMessage(TTM_TRACKPOSITION, 0, MAKELPARAM(adjusted.x, adjusted.y));
            }
        }
        m_bShown = true;
    }
}

void CControlToolTip::Hide()
{
    if (m_bShown && m_tooltip.GetSafeHwnd() != NULL)
    {
        TOOLINFO ti;
        InitToolInfo(&ti);
        m_tooltip.SendMessage(TTM_TRACKACTIVATE, FALSE, (LPARAM)&ti);
    }
    m_bShown = false;
}
