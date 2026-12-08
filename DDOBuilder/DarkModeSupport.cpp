// DarkModeSupport.cpp
//
// Dark mode support for the standard Windows controls, dialogs, title bars and
// native menus. See DarkModeSupport.h.

#include "stdafx.h"
#include "DarkModeSupport.h"
#include <afxcustomizebutton.h>
#include <afxautohidebutton.h>
#include <dwmapi.h>
#include <uxtheme.h>
#include <commctrl.h>
#include <map>
#include <string>
#include <vector>
#include "GlobalSupportFunctions.h"

#pragma comment(lib, "uxtheme.lib")
#pragma comment(lib, "comctl32.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif
//-----------------------------------------------------------------------
// Dark mode support for standard combo boxes. Windows always draws these
// with its light theme, so in dark mode each one is given the dark combo
// box theme ("DarkMode_CFD", as used by the Windows file dialogs) and its
// drop down list is coloured to match the rest of the dark UI.
const COLORREF c_comboBackgroundDark = RGB(83, 83, 83);
const COLORREF c_comboTextDark = RGB(255, 255, 255);
const UINT_PTR c_darkComboSubclassId = 0x44444243;  // arbitrary, unique to this subclass
static HHOOK s_hComboCreationHook = NULL;

static HBRUSH DarkComboBackgroundBrush()
{
    static HBRUSH s_hBrush = ::CreateSolidBrush(c_comboBackgroundDark);
    return s_hBrush;
}

static bool IsComboBox(HWND hWnd)
{
    TCHAR className[32] = {0};
    ::GetClassName(hWnd, className, _countof(className));
    return (_tcsicmp(className, WC_COMBOBOX) == 0);
}

// apply or remove the dark theme on a combo box and its drop down list
static void ApplyThemeToComboBox(HWND hCombo, bool bDark)
{
    ::SetWindowTheme(hCombo, bDark ? L"DarkMode_CFD" : NULL, NULL);
    COMBOBOXINFO cbInfo;
    memset(&cbInfo, 0, sizeof(COMBOBOXINFO));
    cbInfo.cbSize = sizeof(COMBOBOXINFO);
    if (::GetComboBoxInfo(hCombo, &cbInfo) && cbInfo.hwndList != NULL)
    {
        // gives the drop down list a dark scroll bar
        ::SetWindowTheme(cbInfo.hwndList, bDark ? L"DarkMode_Explorer" : NULL, NULL);
    }
}

// Paint the closed part of a drop down list combo box in dark colours. The
// Windows theme always draws this part light, so in dark mode we draw the
// border, the selected item and the drop down arrow ourselves.
static void PaintDarkComboBox(HWND hWnd, HDC hdc)
{
    const COLORREF c_borderColour = RGB(130, 130, 130);
    const COLORREF c_borderFocusColour = RGB(200, 200, 200);
    const COLORREF c_disabledTextColour = RGB(150, 150, 150);
    const COLORREF c_focusFillColour = RGB(0, 120, 215);

    RECT rcClient;
    ::GetClientRect(hWnd, &rcClient);
    bool bEnabled = (::IsWindowEnabled(hWnd) != FALSE);
    bool bFocused = (::GetFocus() == hWnd);
    bool bDropped = (::SendMessage(hWnd, CB_GETDROPPEDSTATE, 0, 0) != 0);

    // background and border
    ::FillRect(hdc, &rcClient, DarkComboBackgroundBrush());
    HBRUSH hBorder = ::CreateSolidBrush(bFocused ? c_borderFocusColour : c_borderColour);
    ::FrameRect(hdc, &rcClient, hBorder);
    ::DeleteObject(hBorder);

    COMBOBOXINFO cbInfo;
    memset(&cbInfo, 0, sizeof(COMBOBOXINFO));
    cbInfo.cbSize = sizeof(COMBOBOXINFO);
    ::GetComboBoxInfo(hWnd, &cbInfo);

    // drop down arrow: a small chevron centred in the button area
    RECT rcButton = cbInfo.rcButton;
    if (::IsRectEmpty(&rcButton))
    {
        rcButton = rcClient;
        rcButton.left = rcButton.right - ::GetSystemMetrics(SM_CXVSCROLL);
    }
    int cx = (rcButton.left + rcButton.right) / 2;
    int cy = (rcButton.top + rcButton.bottom) / 2;
    int half = max(3, (rcButton.right - rcButton.left) / 5);
    POINT chevron[3] =
    {
        {cx - half, cy - half / 2},
        {cx, cy + half / 2},
        {cx + half, cy - half / 2}
    };
    HPEN hPen = ::CreatePen(PS_SOLID, 2, bEnabled ? c_comboTextDark : c_disabledTextColour);
    HGDIOBJ hOldPen = ::SelectObject(hdc, hPen);
    ::Polyline(hdc, chevron, 3);
    ::SelectObject(hdc, hOldPen);
    ::DeleteObject(hPen);

    // the selected item
    RECT rcItem = cbInfo.rcItem;
    if (::IsRectEmpty(&rcItem))
    {
        rcItem = rcClient;
        ::InflateRect(&rcItem, -2, -2);
        rcItem.right = rcButton.left;
    }
    int sel = static_cast<int>(::SendMessage(hWnd, CB_GETCURSEL, 0, 0));
    bool bShowFocus = bFocused && !bDropped;
    LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
    if ((style & (CBS_OWNERDRAWFIXED | CBS_OWNERDRAWVARIABLE)) != 0)
    {
        // owner draw combo boxes draw their own item, as Windows would ask them to
        DRAWITEMSTRUCT dis;
        memset(&dis, 0, sizeof(DRAWITEMSTRUCT));
        dis.CtlType = ODT_COMBOBOX;
        dis.CtlID = ::GetDlgCtrlID(hWnd);
        dis.itemID = static_cast<UINT>(sel);
        dis.itemAction = ODA_DRAWENTIRE;
        dis.itemState = ODS_COMBOBOXEDIT
                | (bShowFocus ? (ODS_SELECTED | ODS_FOCUS) : 0)
                | (bEnabled ? 0 : ODS_DISABLED);
        dis.hwndItem = hWnd;
        dis.hDC = hdc;
        dis.rcItem = rcItem;
        dis.itemData = (sel != CB_ERR) ? ::SendMessage(hWnd, CB_GETITEMDATA, sel, 0) : 0;
        ::SendMessage(::GetParent(hWnd), WM_DRAWITEM, dis.CtlID, reinterpret_cast<LPARAM>(&dis));
    }
    else
    {
        if (bShowFocus)
        {
            HBRUSH hFocus = ::CreateSolidBrush(c_focusFillColour);
            ::FillRect(hdc, &rcItem, hFocus);
            ::DeleteObject(hFocus);
        }
        if (sel != CB_ERR)
        {
            int len = static_cast<int>(::SendMessage(hWnd, CB_GETLBTEXTLEN, sel, 0));
            if (len > 0)
            {
                std::vector<TCHAR> text(len + 1, 0);
                ::SendMessage(hWnd, CB_GETLBTEXT, sel, reinterpret_cast<LPARAM>(&text[0]));
                HGDIOBJ hOldFont = ::SelectObject(hdc, reinterpret_cast<HFONT>(::SendMessage(hWnd, WM_GETFONT, 0, 0)));
                int oldBkMode = ::SetBkMode(hdc, TRANSPARENT);
                COLORREF oldTextColour = ::SetTextColor(hdc, bEnabled ? c_comboTextDark : c_disabledTextColour);
                RECT rcText = rcItem;
                rcText.left += 2;
                ::DrawText(hdc, &text[0], -1, &rcText, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX | DT_END_ELLIPSIS);
                ::SetTextColor(hdc, oldTextColour);
                ::SetBkMode(hdc, oldBkMode);
                ::SelectObject(hdc, hOldFont);
            }
        }
    }
}

// Subclass procedure for every combo box. The drop down list asks the combo
// box for its colours (WM_CTLCOLORLISTBOX), so answering here colours every
// list without each parent window needing its own OnCtlColor handling.
static LRESULT CALLBACK DarkComboSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CREATE:
        {
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (result != -1 && DarkModeEnabled())
            {
                ApplyThemeToComboBox(hWnd, true);
            }
            return result;
        }
    case WM_PAINT:
        if (DarkModeEnabled()
                && (::GetWindowLong(hWnd, GWL_STYLE) & 0x3) == CBS_DROPDOWNLIST)
        {
            if (wParam != 0)
            {
                // asked to paint into a supplied DC
                PaintDarkComboBox(hWnd, reinterpret_cast<HDC>(wParam));
            }
            else
            {
                PAINTSTRUCT ps;
                HDC hdc = ::BeginPaint(hWnd, &ps);
                PaintDarkComboBox(hWnd, hdc);
                ::EndPaint(hWnd, &ps);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        if (DarkModeEnabled()
                && (::GetWindowLong(hWnd, GWL_STYLE) & 0x3) == CBS_DROPDOWNLIST)
        {
            return TRUE;    // WM_PAINT fills the whole control, avoids flicker
        }
        break;
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        {
            // make sure the focus and disabled state of our painting updates
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled())
            {
                ::InvalidateRect(hWnd, NULL, TRUE);
            }
            return result;
        }
    case WM_CTLCOLORLISTBOX:
        if (DarkModeEnabled())
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            ::SetTextColor(hdc, c_comboTextDark);
            ::SetBkColor(hdc, c_comboBackgroundDark);
            return reinterpret_cast<LRESULT>(DarkComboBackgroundBrush());
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkComboSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// subclass a combo box (does nothing if already subclassed) and theme it
static void SetupComboBoxForTheme(HWND hCombo, bool bDark)
{
    ::SetWindowSubclass(hCombo, DarkComboSubclassProc, c_darkComboSubclassId, 0);
    ApplyThemeToComboBox(hCombo, bDark);
}

//-----------------------------------------------------------------------
// Dark mode support for edit controls. An edit control asks its parent for
// its colours (WM_CTLCOLOREDIT, or WM_CTLCOLORSTATIC when read only or
// disabled), so the parent of every edit is subclassed to answer that. The
// edit itself is subclassed to draw a dark border over the light theme one.
const UINT_PTR c_darkEditSubclassId = 0x44444245;       // arbitrary, unique to this subclass
const UINT_PTR c_darkEditParentSubclassId = 0x44444250; // arbitrary, unique to this subclass
const COLORREF c_editBorderDark = RGB(130, 130, 130);

static bool IsWindowOfClass(HWND hWnd, LPCTSTR className)
{
    TCHAR windowClass[32] = {0};
    ::GetClassName(hWnd, windowClass, _countof(windowClass));
    return (_tcsicmp(windowClass, className) == 0);
}

static bool IsEditControl(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_EDIT);
}

static bool IsListBox(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_LISTBOX);
}

// used for edits and list boxes, which share the border and colour handling
static void ApplyThemeToEdit(HWND hEdit, bool bDark)
{
    // dark scroll bars for multi line edits and list boxes
    if (IsListBox(hEdit)
            || (::GetWindowLong(hEdit, GWL_STYLE) & ES_MULTILINE) != 0)
    {
        ::SetWindowTheme(hEdit, bDark ? L"DarkMode_Explorer" : NULL, NULL);
    }
}

static bool IsStaticControl(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_STATIC);
}

static bool IsDarkColour(COLORREF colour)
{
    int luminance = (GetRValue(colour) * 299 + GetGValue(colour) * 587 + GetBValue(colour) * 114) / 1000;
    return luminance < 128;
}

// a solid brush of the given colour, kept for the life of the program
// (only a handful of background colours are ever asked for)
static HBRUSH SolidBrushForColour(COLORREF colour)
{
    static std::map<COLORREF, HBRUSH> brushes;
    std::map<COLORREF, HBRUSH>::iterator it = brushes.find(colour);
    if (it == brushes.end())
    {
        it = brushes.insert(std::make_pair(colour, ::CreateSolidBrush(colour))).first;
    }
    return it->second;
}

// Find the colour the parent window paints behind a child control, by
// asking the parent to erase its background into a one pixel bitmap.
// Panes and views fill with the visual manager colour (dark in dark mode)
// while plain dialogs stay light, so controls that show their parent's
// background (static text, check boxes, group boxes) use this to decide
// whether they should be drawn dark.
static bool ParentBackgroundColour(HWND hChild, COLORREF* pColour)
{
    HWND hParent = ::GetParent(hChild);
    if (hParent == NULL)
    {
        return false;
    }
    RECT rc;
    ::GetWindowRect(hChild, &rc);
    ::MapWindowPoints(NULL, hParent, reinterpret_cast<POINT*>(&rc), 2);
    // try a few points, as a parent may skip erasing behind some controls
    std::vector<POINT> samples;
    samples.push_back({rc.left, rc.top});
    samples.push_back({rc.left - 1, rc.top});
    samples.push_back({rc.left, rc.top - 1});
    // The control may sit inside another control, such as a button placed
    // inside an edit box (EnableBuddyButton2). A parent that skips erasing
    // behind that edit box paints nothing anywhere near the control, so also
    // try just outside any sibling that encloses it.
    for (HWND hSibling = ::GetWindow(hParent, GW_CHILD);
            hSibling != NULL;
            hSibling = ::GetWindow(hSibling, GW_HWNDNEXT))
    {
        if (hSibling == hChild || !::IsWindowVisible(hSibling))
        {
            continue;
        }
        RECT rcSibling;
        ::GetWindowRect(hSibling, &rcSibling);
        ::MapWindowPoints(NULL, hParent, reinterpret_cast<POINT*>(&rcSibling), 2);
        if (rcSibling.left <= rc.left && rcSibling.top <= rc.top
                && rcSibling.right >= rc.right && rcSibling.bottom >= rc.bottom)
        {
            samples.push_back({rcSibling.left - 1, rcSibling.top});
            samples.push_back({rcSibling.left, rcSibling.top - 1});
            samples.push_back({rcSibling.right, rcSibling.top});
            samples.push_back({rcSibling.left, rcSibling.bottom});
        }
    }
    const COLORREF c_notPainted = RGB(1, 2, 3);
    bool found = false;
    HDC hScreen = ::GetDC(NULL);
    HDC hMem = ::CreateCompatibleDC(hScreen);
    HBITMAP hBitmap = ::CreateCompatibleBitmap(hScreen, 1, 1);
    HGDIOBJ hOldBitmap = ::SelectObject(hMem, hBitmap);
    for (size_t i = 0; !found && i < samples.size(); ++i)
    {
        ::SetViewportOrgEx(hMem, 0, 0, NULL);
        ::SetPixel(hMem, 0, 0, c_notPainted);
        ::SetViewportOrgEx(hMem, -samples[i].x, -samples[i].y, NULL);
        // the parent may leave the DC changed (a clip region excluding the
        // controls it does not erase behind, for example), which would make
        // the pixel unreadable here and in later samples, so put it back
        int savedDC = ::SaveDC(hMem);
        ::SendMessage(hParent, WM_ERASEBKGND, reinterpret_cast<WPARAM>(hMem), 0);
        ::RestoreDC(hMem, savedDC);
        ::SetViewportOrgEx(hMem, 0, 0, NULL);
        ::SelectClipRgn(hMem, NULL);
        COLORREF colour = ::GetPixel(hMem, 0, 0);
        if (colour != c_notPainted && colour != CLR_INVALID)
        {
            *pColour = colour;
            found = true;
        }
    }
    ::SelectObject(hMem, hOldBitmap);
    ::DeleteObject(hBitmap);
    ::DeleteDC(hMem);
    ::ReleaseDC(NULL, hScreen);
    return found;
}

// true if the control sits on a dark parent background (sets the colour)
static bool OnDarkParentBackground(HWND hChild, COLORREF* pColour)
{
    COLORREF colour = 0;
    if (ParentBackgroundColour(hChild, &colour) && IsDarkColour(colour))
    {
        *pColour = colour;
        return true;
    }
    return false;
}

// draw a dark border over the edge Windows drew in the non client area
static void PaintDarkEditBorder(HWND hWnd)
{
    LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
    LONG exStyle = ::GetWindowLong(hWnd, GWL_EXSTYLE);
    int borderWidth = 0;
    if ((exStyle & WS_EX_CLIENTEDGE) != 0)
    {
        borderWidth = ::GetSystemMetrics(SM_CXEDGE);
    }
    else if ((style & WS_BORDER) != 0)
    {
        borderWidth = ::GetSystemMetrics(SM_CXBORDER);
    }
    if (borderWidth > 0)
    {
        HDC hdc = ::GetWindowDC(hWnd);
        if (hdc != NULL)
        {
            RECT rcWindow;
            ::GetWindowRect(hWnd, &rcWindow);
            ::OffsetRect(&rcWindow, -rcWindow.left, -rcWindow.top);
            HBRUSH hBorder = ::CreateSolidBrush(c_editBorderDark);
            ::FrameRect(hdc, &rcWindow, hBorder);
            ::DeleteObject(hBorder);
            // any remaining edge thickness takes the background colour
            for (int i = 1; i < borderWidth; ++i)
            {
                ::InflateRect(&rcWindow, -1, -1);
                ::FrameRect(hdc, &rcWindow, DarkComboBackgroundBrush());
            }
            ::ReleaseDC(hWnd, hdc);
        }
    }
}

static LRESULT CALLBACK DarkEditSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CREATE:
        {
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (result != -1 && DarkModeEnabled())
            {
                ApplyThemeToEdit(hWnd, true);
            }
            return result;
        }
    case WM_NCPAINT:
        {
            // let Windows draw the frame and any scroll bars, then darken the border
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled())
            {
                PaintDarkEditBorder(hWnd);
            }
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkEditSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

//-----------------------------------------------------------------------
// Dark mode support for sliders (trackbars). A trackbar asks its parent for
// its background colour (WM_CTLCOLORSTATIC) and lets the parent draw its
// parts (NM_CUSTOMDRAW), so both are handled in the parent subclass below.
const COLORREF c_trackChannelDark = RGB(45, 45, 45);
const COLORREF c_trackChannelBorderDark = RGB(130, 130, 130);
const COLORREF c_trackThumbDark = RGB(170, 170, 170);
const COLORREF c_trackThumbHotDark = RGB(210, 210, 210);
const COLORREF c_trackThumbPressedDark = RGB(0, 120, 215);
const COLORREF c_trackThumbDisabledDark = RGB(100, 100, 100);
const COLORREF c_trackTickDark = RGB(170, 170, 170);

static bool IsTrackBar(HWND hWnd)
{
    return IsWindowOfClass(hWnd, TRACKBAR_CLASS);
}

// the tick marks of a horizontal trackbar, placed where the trackbar
// itself places them: an end tick at each end of the thumb's travel and
// the rest from TBM_GETTICPOS
static void DrawDarkTrackBarTicks(HWND hTrack, HDC hdc)
{
    LONG style = ::GetWindowLong(hTrack, GWL_STYLE);
    RECT channel;
    RECT thumb;
    ::SendMessage(hTrack, TBM_GETCHANNELRECT, 0, reinterpret_cast<LPARAM>(&channel));
    ::SendMessage(hTrack, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
    int offset = (thumb.right - thumb.left) / 2;
    std::vector<int> positions;
    positions.push_back(channel.left + offset);
    positions.push_back(channel.right - offset - 1);
    int numTicks = static_cast<int>(::SendMessage(hTrack, TBM_GETNUMTICS, 0, 0));
    for (int i = 0; i < numTicks - 2; ++i)
    {
        int x = static_cast<int>(::SendMessage(hTrack, TBM_GETTICPOS, i, 0));
        if (x >= 0)
        {
            positions.push_back(x);
        }
    }
    // ticks go below the thumb unless TBS_TOP, and on both sides for TBS_BOTH
    bool bAbove = (style & (TBS_TOP | TBS_BOTH)) != 0;
    bool bBelow = (style & TBS_TOP) == 0 || (style & TBS_BOTH) != 0;
    HBRUSH hTick = SolidBrushForColour(c_trackTickDark);
    for (auto&& x : positions)
    {
        if (bBelow)
        {
            RECT rc = {x, thumb.bottom + 1, x + 1, thumb.bottom + 4};
            ::FillRect(hdc, &rc, hTick);
        }
        if (bAbove)
        {
            RECT rc = {x, thumb.top - 4, x + 1, thumb.top - 1};
            ::FillRect(hdc, &rc, hTick);
        }
    }
}

static LRESULT DarkTrackBarCustomDraw(NMCUSTOMDRAW* pDraw)
{
    switch (pDraw->dwDrawStage)
    {
    case CDDS_PREPAINT:
        return CDRF_NOTIFYITEMDRAW;
    case CDDS_ITEMPREPAINT:
        switch (pDraw->dwItemSpec)
        {
        case TBCD_CHANNEL:
            ::FillRect(pDraw->hdc, &pDraw->rc, SolidBrushForColour(c_trackChannelDark));
            ::FrameRect(pDraw->hdc, &pDraw->rc, SolidBrushForColour(c_trackChannelBorderDark));
            return CDRF_SKIPDEFAULT;
        case TBCD_THUMB:
            {
                COLORREF thumb = c_trackThumbDark;
                if (!::IsWindowEnabled(pDraw->hdr.hwndFrom)
                        || (pDraw->uItemState & CDIS_DISABLED) != 0)
                {
                    thumb = c_trackThumbDisabledDark;
                }
                else if ((pDraw->uItemState & CDIS_SELECTED) != 0)
                {
                    thumb = c_trackThumbPressedDark;
                }
                else if ((pDraw->uItemState & CDIS_HOT) != 0)
                {
                    thumb = c_trackThumbHotDark;
                }
                ::FillRect(pDraw->hdc, &pDraw->rc, SolidBrushForColour(thumb));
            }
            return CDRF_SKIPDEFAULT;
        case TBCD_TICS:
            if ((::GetWindowLong(pDraw->hdr.hwndFrom, GWL_STYLE) & TBS_VERT) == 0)
            {
                DrawDarkTrackBarTicks(pDraw->hdr.hwndFrom, pDraw->hdc);
                return CDRF_SKIPDEFAULT;
            }
            break;
        }
        break;
    }
    return CDRF_DODEFAULT;
}

// Subclass procedure for the parent of an edit control: supplies dark colours
// for its edits. The parent's own handling runs first so any custom text
// colour it sets (e.g. an over spend warning) is kept.
static LRESULT CALLBACK DarkEditParentSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_NOTIFY:
        if (DarkModeEnabled())
        {
            NMHDR* pHdr = reinterpret_cast<NMHDR*>(lParam);
            if (pHdr != NULL
                    && pHdr->code == NM_CUSTOMDRAW
                    && IsTrackBar(pHdr->hwndFrom))
            {
                return DarkTrackBarCustomDraw(reinterpret_cast<NMCUSTOMDRAW*>(lParam));
            }
        }
        break;
    case WM_CTLCOLORSTATIC:
        if (DarkModeEnabled()
                && IsTrackBar(reinterpret_cast<HWND>(lParam)))
        {
            // slider background: the parent's own (dark) background
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            COLORREF background = 0;
            if (OnDarkParentBackground(reinterpret_cast<HWND>(lParam), &background))
            {
                ::SetBkColor(reinterpret_cast<HDC>(wParam), background);
                return reinterpret_cast<LRESULT>(SolidBrushForColour(background));
            }
            return result;
        }
        if (DarkModeEnabled()
                && IsStaticControl(reinterpret_cast<HWND>(lParam)))
        {
            // static text: drawn on the parent's background colour, with light
            // text when that background is dark (dialogs that stay light are
            // left alone)
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            COLORREF background = 0;
            if (OnDarkParentBackground(reinterpret_cast<HWND>(lParam), &background))
            {
                HDC hdc = reinterpret_cast<HDC>(wParam);
                COLORREF textColour = ::GetTextColor(hdc);
                if (textColour == ::GetSysColor(COLOR_WINDOWTEXT)
                        || textColour == ::GetSysColor(COLOR_BTNTEXT))
                {
                    ::SetTextColor(hdc, c_comboTextDark);
                }
                ::SetBkColor(hdc, background);
                return reinterpret_cast<LRESULT>(SolidBrushForColour(background));
            }
            return result;
        }
        // fall through for edit controls
    case WM_CTLCOLOREDIT:
        if (DarkModeEnabled()
                && IsEditControl(reinterpret_cast<HWND>(lParam)))
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            COLORREF textColour = ::GetTextColor(hdc);
            if (textColour == ::GetSysColor(COLOR_WINDOWTEXT)
                    || textColour == ::GetSysColor(COLOR_BTNTEXT))
            {
                // parent left the default text colour, use the dark mode one
                ::SetTextColor(hdc, c_comboTextDark);
            }
            ::SetBkColor(hdc, c_comboBackgroundDark);
            return reinterpret_cast<LRESULT>(DarkComboBackgroundBrush());
        }
        break;
    case WM_CTLCOLORLISTBOX:
        if (DarkModeEnabled()
                && IsListBox(reinterpret_cast<HWND>(lParam)))
        {
            HDC hdc = reinterpret_cast<HDC>(wParam);
            ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            ::SetTextColor(hdc, c_comboTextDark);
            ::SetBkColor(hdc, c_comboBackgroundDark);
            return reinterpret_cast<LRESULT>(DarkComboBackgroundBrush());
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkEditParentSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// should this edit control follow the theme? edits inside combo boxes are
// drawn as part of the combo box so are left alone
static bool IsThemeableEdit(HWND hParent)
{
    return hParent != NULL && !IsComboBox(hParent);
}

// subclass an edit control and its parent (does nothing if already done) and theme it
static void SetupEditForTheme(HWND hEdit, HWND hParent, bool bDark)
{
    ::SetWindowSubclass(hEdit, DarkEditSubclassProc, c_darkEditSubclassId, 0);
    ::SetWindowSubclass(hParent, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
    ApplyThemeToEdit(hEdit, bDark);
}

//-----------------------------------------------------------------------
// Dark mode support for list controls (list views). The list colours are
// set directly on the control, Windows' dark Explorer theme gives dark
// scroll bars and selection, and the column header is painted dark by us.
const UINT_PTR c_darkListViewSubclassId = 0x4444424C;   // arbitrary, unique to this subclass
const UINT_PTR c_darkHeaderSubclassId = 0x44444248;     // arbitrary, unique to this subclass
const COLORREF c_headerBackgroundDark = RGB(64, 64, 64);
const COLORREF c_headerDividerDark = RGB(110, 110, 110);

static bool IsListView(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_LISTVIEW);
}

// paint a column header in dark colours. Owner drawn columns (such as the
// sort arrow column of CSortHeaderCtrl) are still asked to draw themselves.
static void PaintDarkHeader(HWND hHeader, HDC hdc)
{
    RECT rcClient;
    ::GetClientRect(hHeader, &rcClient);
    HBRUSH hBackground = ::CreateSolidBrush(c_headerBackgroundDark);
    ::FillRect(hdc, &rcClient, hBackground);

    HPEN hDivider = ::CreatePen(PS_SOLID, 1, c_headerDividerDark);
    HGDIOBJ hOldPen = ::SelectObject(hdc, hDivider);
    HGDIOBJ hOldFont = ::SelectObject(hdc, reinterpret_cast<HFONT>(::SendMessage(hHeader, WM_GETFONT, 0, 0)));
    int oldBkMode = ::SetBkMode(hdc, TRANSPARENT);
    COLORREF oldTextColour = ::GetTextColor(hdc);
    bool bEnabled = (::IsWindowEnabled(hHeader) != FALSE);

    int count = Header_GetItemCount(hHeader);
    for (int i = 0; i < count; ++i)
    {
        RECT rcItem;
        if (!Header_GetItemRect(hHeader, i, &rcItem))
        {
            continue;
        }
        TCHAR text[256] = {0};
        HDITEM hdItem;
        memset(&hdItem, 0, sizeof(HDITEM));
        hdItem.mask = HDI_TEXT | HDI_FORMAT | HDI_LPARAM;
        hdItem.pszText = text;
        hdItem.cchTextMax = _countof(text) - 1;
        Header_GetItem(hHeader, i, &hdItem);
        if ((hdItem.fmt & HDF_OWNERDRAW) != 0)
        {
            // let the owner draw this column, as Windows would ask it to
            DRAWITEMSTRUCT dis;
            memset(&dis, 0, sizeof(DRAWITEMSTRUCT));
            dis.CtlType = ODT_HEADER;
            dis.CtlID = ::GetDlgCtrlID(hHeader);
            dis.itemID = i;
            dis.itemAction = ODA_DRAWENTIRE;
            dis.hwndItem = hHeader;
            dis.hDC = hdc;
            dis.rcItem = rcItem;
            dis.itemData = hdItem.lParam;
            ::SendMessage(::GetParent(hHeader), WM_DRAWITEM, dis.CtlID, reinterpret_cast<LPARAM>(&dis));
        }
        else
        {
            RECT rcText = rcItem;
            ::InflateRect(&rcText, -6, 0);
            bool bSortArrow = (hdItem.fmt & (HDF_SORTUP | HDF_SORTDOWN)) != 0;
            if (bSortArrow)
            {
                rcText.right -= 12;
            }
            UINT format = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
            switch (hdItem.fmt & HDF_JUSTIFYMASK)
            {
            case HDF_CENTER:    format |= DT_CENTER; break;
            case HDF_RIGHT:     format |= DT_RIGHT; break;
            default:            format |= DT_LEFT; break;
            }
            ::SetTextColor(hdc, bEnabled ? c_comboTextDark : RGB(150, 150, 150));
            ::DrawText(hdc, text, -1, &rcText, format);
            if (bSortArrow)
            {
                // small chevron pointing up or down at the right of the column
                int cx = rcItem.right - 10;
                int cy = (rcItem.top + rcItem.bottom) / 2;
                bool bUp = (hdItem.fmt & HDF_SORTUP) != 0;
                POINT arrow[3] =
                {
                    {cx - 3, bUp ? cy + 2 : cy - 2},
                    {cx, bUp ? cy - 1 : cy + 1},
                    {cx + 3, bUp ? cy + 2 : cy - 2}
                };
                HPEN hArrow = ::CreatePen(PS_SOLID, 1, c_comboTextDark);
                HGDIOBJ hPrev = ::SelectObject(hdc, hArrow);
                ::Polyline(hdc, arrow, 3);
                ::SelectObject(hdc, hPrev);
                ::DeleteObject(hArrow);
            }
        }
        // divider at the right edge of the column
        ::MoveToEx(hdc, rcItem.right - 1, rcItem.top + 2, NULL);
        ::LineTo(hdc, rcItem.right - 1, rcItem.bottom - 2);
    }
    // line along the bottom separating the header from the list
    ::MoveToEx(hdc, rcClient.left, rcClient.bottom - 1, NULL);
    ::LineTo(hdc, rcClient.right, rcClient.bottom - 1);

    ::SetTextColor(hdc, oldTextColour);
    ::SetBkMode(hdc, oldBkMode);
    ::SelectObject(hdc, hOldFont);
    ::SelectObject(hdc, hOldPen);
    ::DeleteObject(hDivider);
    ::DeleteObject(hBackground);
}

static LRESULT CALLBACK DarkHeaderSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_PAINT:
        if (DarkModeEnabled())
        {
            if (wParam != 0)
            {
                PaintDarkHeader(hWnd, reinterpret_cast<HDC>(wParam));
            }
            else
            {
                PAINTSTRUCT ps;
                HDC hdc = ::BeginPaint(hWnd, &ps);
                PaintDarkHeader(hWnd, hdc);
                ::EndPaint(hWnd, &ps);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        if (DarkModeEnabled())
        {
            return TRUE;    // WM_PAINT fills the whole control
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkHeaderSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void ApplyThemeToListView(HWND hList, bool bDark)
{
    ::SetWindowTheme(hList, bDark ? L"DarkMode_Explorer" : NULL, NULL);
    ListView_SetBkColor(hList, bDark ? c_comboBackgroundDark : ::GetSysColor(COLOR_WINDOW));
    ListView_SetTextBkColor(hList, bDark ? c_comboBackgroundDark : ::GetSysColor(COLOR_WINDOW));
    ListView_SetTextColor(hList, bDark ? c_comboTextDark : ::GetSysColor(COLOR_WINDOWTEXT));
    HWND hHeader = ListView_GetHeader(hList);
    if (hHeader != NULL)
    {
        ::SetWindowSubclass(hHeader, DarkHeaderSubclassProc, c_darkHeaderSubclassId, 0);
        ::InvalidateRect(hHeader, NULL, TRUE);
    }
    ::InvalidateRect(hList, NULL, TRUE);
}

static LRESULT CALLBACK DarkListViewSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CREATE:
        {
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (result != -1 && DarkModeEnabled())
            {
                ApplyThemeToListView(hWnd, true);
            }
            return result;
        }
    case WM_NCPAINT:
        {
            // let Windows draw the frame and any scroll bars, then darken the border
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled())
            {
                PaintDarkEditBorder(hWnd);
            }
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkListViewSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void SetupListViewForTheme(HWND hList, bool bDark)
{
    ::SetWindowSubclass(hList, DarkListViewSubclassProc, c_darkListViewSubclassId, 0);
    ApplyThemeToListView(hList, bDark);
}

// stand alone header controls (e.g. the breakdowns tree's column header)
static bool IsHeaderControl(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_HEADER);
}

static void SetupHeaderForTheme(HWND hHeader)
{
    ::SetWindowSubclass(hHeader, DarkHeaderSubclassProc, c_darkHeaderSubclassId, 0);
    ::InvalidateRect(hHeader, NULL, TRUE);
}

//-----------------------------------------------------------------------
// Dark mode support for tree controls. The colours are set on the control
// and Windows' dark Explorer theme gives dark expand buttons, selection and
// scroll bars. The border is darkened like the edit controls.
const UINT_PTR c_darkTreeViewSubclassId = 0x44444254;   // arbitrary, unique to this subclass

static bool IsTreeView(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_TREEVIEW);
}

static void ApplyThemeToTreeView(HWND hTree, bool bDark)
{
    ::SetWindowTheme(hTree, bDark ? L"DarkMode_Explorer" : NULL, NULL);
    TreeView_SetBkColor(hTree, bDark ? c_comboBackgroundDark : static_cast<COLORREF>(-1));
    TreeView_SetTextColor(hTree, bDark ? c_comboTextDark : static_cast<COLORREF>(-1));
    TreeView_SetLineColor(hTree, bDark ? c_editBorderDark : CLR_DEFAULT);
    ::InvalidateRect(hTree, NULL, TRUE);
}

static LRESULT CALLBACK DarkTreeViewSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CREATE:
        {
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (result != -1 && DarkModeEnabled())
            {
                ApplyThemeToTreeView(hWnd, true);
            }
            return result;
        }
    case WM_NCPAINT:
        {
            // let Windows draw the frame and any scroll bars, then darken the border
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled())
            {
                PaintDarkEditBorder(hWnd);
            }
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkTreeViewSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

static void SetupTreeViewForTheme(HWND hTree, bool bDark)
{
    ::SetWindowSubclass(hTree, DarkTreeViewSubclassProc, c_darkTreeViewSubclassId, 0);
    ApplyThemeToTreeView(hTree, bDark);
}

//-----------------------------------------------------------------------
// Dark mode support for plain buttons: push buttons, check boxes, radio
// buttons and group boxes. The Windows theme always draws these light, so
// in dark mode they are painted by us. Owner drawn buttons (which includes
// every CMFCButton, drawn by the visual manager) and buttons showing an
// image are left to draw themselves.
const UINT_PTR c_darkButtonSubclassId = 0x44444242;     // arbitrary, unique to this subclass
const COLORREF c_buttonFaceDark = RGB(65, 65, 65);
const COLORREF c_buttonFaceHotDark = RGB(90, 90, 90);
const COLORREF c_buttonFacePushedDark = RGB(45, 45, 45);
const COLORREF c_buttonFaceCheckedDark = RGB(0, 84, 153);
const COLORREF c_buttonBorderDark = RGB(130, 130, 130);
const COLORREF c_buttonBorderFocusDark = RGB(200, 200, 200);
const COLORREF c_buttonDisabledTextDark = RGB(150, 150, 150);
const COLORREF c_accentColour = RGB(0, 120, 215);

static bool IsButton(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_BUTTON);
}

static bool IsDarkPaintedButton(HWND hWnd)
{
    LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
    if ((style & (BS_ICON | BS_BITMAP)) != 0
            || ::SendMessage(hWnd, BM_GETIMAGE, IMAGE_BITMAP, 0) != 0
            || ::SendMessage(hWnd, BM_GETIMAGE, IMAGE_ICON, 0) != 0)
    {
        return false;
    }
    if ((style & BS_PUSHLIKE) != 0)
    {
        return true;    // looks like a push button
    }
    switch (style & BS_TYPEMASK)
    {
    case BS_PUSHBUTTON:
    case BS_DEFPUSHBUTTON:
        return true;
    case BS_CHECKBOX:
    case BS_AUTOCHECKBOX:
    case BS_RADIOBUTTON:
    case BS_3STATE:
    case BS_AUTO3STATE:
    case BS_AUTORADIOBUTTON:
    case BS_GROUPBOX:
        {
            // these show their parent's background, so are only drawn dark
            // where that background is dark (not in dialogs that stay light)
            COLORREF background = 0;
            return OnDarkParentBackground(hWnd, &background);
        }
    }
    return false;
}

static std::basic_string<TCHAR> WindowText(HWND hWnd)
{
    int len = ::GetWindowTextLength(hWnd);
    std::vector<TCHAR> text(len + 1, 0);
    ::GetWindowText(hWnd, &text[0], len + 1);
    return std::basic_string<TCHAR>(&text[0]);
}

static void FillSolid(HDC hdc, const RECT& rc, COLORREF colour)
{
    HBRUSH hBrush = ::CreateSolidBrush(colour);
    ::FillRect(hdc, &rc, hBrush);
    ::DeleteObject(hBrush);
}

static void FrameSolid(HDC hdc, const RECT& rc, COLORREF colour)
{
    HBRUSH hBrush = ::CreateSolidBrush(colour);
    ::FrameRect(hdc, &rc, hBrush);
    ::DeleteObject(hBrush);
}

static void PaintDarkButton(HWND hWnd, HDC hdc)
{
    RECT rcClient;
    ::GetClientRect(hWnd, &rcClient);
    LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
    UINT type = style & BS_TYPEMASK;
    UINT state = static_cast<UINT>(::SendMessage(hWnd, BM_GETSTATE, 0, 0));
    bool bEnabled = (::IsWindowEnabled(hWnd) != FALSE);
    bool bFocused = (state & BST_FOCUS) != 0;
    LRESULT uiState = ::SendMessage(hWnd, WM_QUERYUISTATE, 0, 0);
    bool bShowFocus = bFocused && (uiState & UISF_HIDEFOCUS) == 0;
    UINT prefixFlag = ((uiState & UISF_HIDEACCEL) != 0) ? DT_HIDEPREFIX : 0;
    std::basic_string<TCHAR> text = WindowText(hWnd);
    HGDIOBJ hOldFont = ::SelectObject(hdc, reinterpret_cast<HFONT>(::SendMessage(hWnd, WM_GETFONT, 0, 0)));
    int oldBkMode = ::SetBkMode(hdc, TRANSPARENT);
    COLORREF oldTextColour = ::GetTextColor(hdc);
    COLORREF textColour = bEnabled ? c_comboTextDark : c_buttonDisabledTextDark;
    bool bPushLike = (style & BS_PUSHLIKE) != 0;
    bool bChecked = (state & BST_CHECKED) != 0;

    if (type == BS_PUSHBUTTON || type == BS_DEFPUSHBUTTON || bPushLike)
    {
        COLORREF face = c_buttonFaceDark;
        if ((state & BST_PUSHED) != 0)
        {
            face = c_buttonFacePushedDark;
        }
        else if (bPushLike && bChecked)
        {
            face = c_buttonFaceCheckedDark;
        }
        else if ((state & BST_HOT) != 0 && bEnabled)
        {
            face = c_buttonFaceHotDark;
        }
        FillSolid(hdc, rcClient, face);
        bool bDefault = (type == BS_DEFPUSHBUTTON);
        FrameSolid(hdc, rcClient, (bFocused || bDefault) ? c_buttonBorderFocusDark : c_buttonBorderDark);
        RECT rcText = rcClient;
        ::InflateRect(&rcText, -4, -2);
        ::SetTextColor(hdc, textColour);
        if ((style & BS_MULTILINE) != 0)
        {
            // centre the wrapped text vertically
            RECT rcCalc = rcText;
            ::DrawText(hdc, text.c_str(), -1, &rcCalc, DT_CENTER | DT_WORDBREAK | DT_CALCRECT | prefixFlag);
            int offset = ((rcText.bottom - rcText.top) - (rcCalc.bottom - rcCalc.top)) / 2;
            rcText.top += max(0, offset);
            ::DrawText(hdc, text.c_str(), -1, &rcText, DT_CENTER | DT_WORDBREAK | prefixFlag);
        }
        else
        {
            ::DrawText(hdc, text.c_str(), -1, &rcText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | prefixFlag);
        }
        if (bShowFocus)
        {
            RECT rcFocus = rcClient;
            ::InflateRect(&rcFocus, -3, -3);
            ::SetTextColor(hdc, c_comboTextDark);
            ::DrawFocusRect(hdc, &rcFocus);
        }
    }
    else if (type == BS_GROUPBOX)
    {
        // group boxes are transparent, only the frame and title are drawn
        SIZE textSize = {0, 0};
        ::GetTextExtentPoint32(hdc, text.c_str(), static_cast<int>(text.size()), &textSize);
        RECT rcFrame = rcClient;
        rcFrame.top += textSize.cy / 2;
        HPEN hPen = ::CreatePen(PS_SOLID, 1, c_buttonBorderDark);
        HGDIOBJ hOldPen = ::SelectObject(hdc, hPen);
        int textLeft = rcFrame.left + 8;
        int textRight = text.empty() ? textLeft : textLeft + textSize.cx + 4;
        ::MoveToEx(hdc, text.empty() ? rcFrame.left : textRight, rcFrame.top, NULL);
        ::LineTo(hdc, rcFrame.right - 1, rcFrame.top);
        ::LineTo(hdc, rcFrame.right - 1, rcFrame.bottom - 1);
        ::LineTo(hdc, rcFrame.left, rcFrame.bottom - 1);
        ::LineTo(hdc, rcFrame.left, rcFrame.top);
        if (!text.empty())
        {
            ::LineTo(hdc, textLeft - 2, rcFrame.top);
            RECT rcText = {textLeft, rcClient.top, textRight, rcClient.top + textSize.cy};
            ::SetTextColor(hdc, textColour);
            ::DrawText(hdc, text.c_str(), -1, &rcText, DT_LEFT | DT_TOP | DT_SINGLELINE | prefixFlag);
        }
        ::SelectObject(hdc, hOldPen);
        ::DeleteObject(hPen);
    }
    else
    {
        // check box or radio button: a glyph followed by the text
        COLORREF background = c_comboBackgroundDark;
        OnDarkParentBackground(hWnd, &background);
        FillSolid(hdc, rcClient, background);
        int glyph = ::MulDiv(13, ::GetDeviceCaps(hdc, LOGPIXELSY), 96);
        bool bRadio = (type == BS_RADIOBUTTON || type == BS_AUTORADIOBUTTON);
        bool bIndeterminate = (state & BST_INDETERMINATE) != 0;
        bool bGlyphRight = (style & BS_LEFTTEXT) != 0;
        int glyphTop = (rcClient.top + rcClient.bottom - glyph) / 2;
        RECT rcGlyph;
        rcGlyph.left = bGlyphRight ? rcClient.right - glyph : rcClient.left;
        rcGlyph.right = rcGlyph.left + glyph;
        rcGlyph.top = glyphTop;
        rcGlyph.bottom = glyphTop + glyph;
        COLORREF glyphBorder = bEnabled ? c_buttonBorderFocusDark : c_buttonDisabledTextDark;
        bool bFilled = (bChecked || bIndeterminate) && bEnabled;
        HBRUSH hGlyphBrush = ::CreateSolidBrush(bFilled ? c_accentColour : c_buttonFacePushedDark);
        HPEN hGlyphPen = ::CreatePen(PS_SOLID, 1, bFilled ? c_accentColour : glyphBorder);
        HGDIOBJ hOldBrush = ::SelectObject(hdc, hGlyphBrush);
        HGDIOBJ hOldPen = ::SelectObject(hdc, hGlyphPen);
        if (bRadio)
        {
            ::Ellipse(hdc, rcGlyph.left, rcGlyph.top, rcGlyph.right, rcGlyph.bottom);
            if (bChecked)
            {
                // white dot in the middle
                int inset = glyph / 3;
                HBRUSH hDot = ::CreateSolidBrush(bEnabled ? c_comboTextDark : c_buttonDisabledTextDark);
                HPEN hDotPen = ::CreatePen(PS_SOLID, 1, bEnabled ? c_comboTextDark : c_buttonDisabledTextDark);
                HGDIOBJ hPrevBrush = ::SelectObject(hdc, hDot);
                HGDIOBJ hPrevPen = ::SelectObject(hdc, hDotPen);
                ::Ellipse(hdc, rcGlyph.left + inset, rcGlyph.top + inset, rcGlyph.right - inset, rcGlyph.bottom - inset);
                ::SelectObject(hdc, hPrevBrush);
                ::SelectObject(hdc, hPrevPen);
                ::DeleteObject(hDot);
                ::DeleteObject(hDotPen);
            }
        }
        else
        {
            ::Rectangle(hdc, rcGlyph.left, rcGlyph.top, rcGlyph.right, rcGlyph.bottom);
            if (bChecked)
            {
                // tick mark
                POINT tick[3] =
                {
                    {rcGlyph.left + glyph / 5, rcGlyph.top + glyph / 2},
                    {rcGlyph.left + glyph * 2 / 5, rcGlyph.bottom - glyph / 4},
                    {rcGlyph.right - glyph / 5, rcGlyph.top + glyph / 4}
                };
                HPEN hTick = ::CreatePen(PS_SOLID, max(2, glyph / 7), bEnabled ? c_comboTextDark : c_buttonDisabledTextDark);
                HGDIOBJ hPrev = ::SelectObject(hdc, hTick);
                ::Polyline(hdc, tick, 3);
                ::SelectObject(hdc, hPrev);
                ::DeleteObject(hTick);
            }
            else if (bIndeterminate)
            {
                RECT rcMark = rcGlyph;
                ::InflateRect(&rcMark, -glyph / 4, -glyph / 4);
                FillSolid(hdc, rcMark, c_comboTextDark);
            }
        }
        ::SelectObject(hdc, hOldBrush);
        ::SelectObject(hdc, hOldPen);
        ::DeleteObject(hGlyphBrush);
        ::DeleteObject(hGlyphPen);

        // the text, beside the glyph
        int gap = ::MulDiv(4, ::GetDeviceCaps(hdc, LOGPIXELSY), 96);
        RECT rcText = rcClient;
        if (bGlyphRight)
        {
            rcText.right = rcGlyph.left - gap;
        }
        else
        {
            rcText.left = rcGlyph.right + gap;
        }
        ::SetTextColor(hdc, textColour);
        UINT format = prefixFlag | (bGlyphRight ? DT_RIGHT : DT_LEFT);
        if ((style & BS_MULTILINE) != 0)
        {
            RECT rcCalc = rcText;
            ::DrawText(hdc, text.c_str(), -1, &rcCalc, format | DT_WORDBREAK | DT_CALCRECT);
            int offset = ((rcText.bottom - rcText.top) - (rcCalc.bottom - rcCalc.top)) / 2;
            rcText.top += max(0, offset);
            ::DrawText(hdc, text.c_str(), -1, &rcText, format | DT_WORDBREAK);
        }
        else
        {
            ::DrawText(hdc, text.c_str(), -1, &rcText, format | DT_VCENTER | DT_SINGLELINE);
        }
        if (bShowFocus && !text.empty())
        {
            RECT rcFocus = rcText;
            ::DrawText(hdc, text.c_str(), -1, &rcFocus, format | DT_SINGLELINE | DT_CALCRECT);
            int height = rcFocus.bottom - rcFocus.top;
            rcFocus.top = (rcClient.top + rcClient.bottom - height) / 2;
            rcFocus.bottom = rcFocus.top + height;
            ::InflateRect(&rcFocus, 1, 1);
            ::SetTextColor(hdc, c_comboTextDark);
            ::DrawFocusRect(hdc, &rcFocus);
        }
    }
    ::SetTextColor(hdc, oldTextColour);
    ::SetBkMode(hdc, oldBkMode);
    ::SelectObject(hdc, hOldFont);
}

static LRESULT CALLBACK DarkButtonSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_PAINT:
    case WM_PRINTCLIENT:
        if (DarkModeEnabled() && IsDarkPaintedButton(hWnd))
        {
            if (wParam != 0)
            {
                PaintDarkButton(hWnd, reinterpret_cast<HDC>(wParam));
            }
            else
            {
                PAINTSTRUCT ps;
                HDC hdc = ::BeginPaint(hWnd, &ps);
                PaintDarkButton(hWnd, hdc);
                ::EndPaint(hWnd, &ps);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        if (DarkModeEnabled() && IsDarkPaintedButton(hWnd))
        {
            return TRUE;    // WM_PAINT draws the whole control
        }
        break;
    case BM_SETCHECK:
    case BM_SETSTATE:
    case BM_SETSTYLE:
    case WM_SETTEXT:
    case WM_ENABLE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_UPDATEUISTATE:
        {
            // state changes that need our painting to be refreshed
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled() && IsDarkPaintedButton(hWnd))
            {
                ::InvalidateRect(hWnd, NULL, FALSE);
            }
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkButtonSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

//-----------------------------------------------------------------------
// Dark mode support for Windows tab controls (e.g. the property sheet tabs in
// the spells pane). The themed tabs are always light, so in dark mode the
// tabs and the frame around the pages are painted by us.
const UINT_PTR c_darkTabSubclassId = 0x44444241;        // arbitrary, unique to this subclass
const COLORREF c_tabInactiveDark = RGB(55, 55, 55);
const COLORREF c_tabHotDark = RGB(70, 70, 70);

static bool IsTabControl(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_TABCONTROL);
}

static void PaintDarkTabControl(HWND hTab, HDC hdc)
{
    RECT rcClient;
    ::GetClientRect(hTab, &rcClient);
    COLORREF background = c_comboBackgroundDark;
    ParentBackgroundColour(hTab, &background);
    FillSolid(hdc, rcClient, background);

    // the frame around the page area
    RECT rcPage = rcClient;
    TabCtrl_AdjustRect(hTab, FALSE, &rcPage);
    ::InflateRect(&rcPage, 2, 2);
    FillSolid(hdc, rcPage, c_comboBackgroundDark);
    FrameSolid(hdc, rcPage, c_editBorderDark);

    HGDIOBJ hOldFont = ::SelectObject(hdc, reinterpret_cast<HFONT>(::SendMessage(hTab, WM_GETFONT, 0, 0)));
    int oldBkMode = ::SetBkMode(hdc, TRANSPARENT);
    COLORREF oldTextColour = ::GetTextColor(hdc);
    HIMAGELIST hImages = TabCtrl_GetImageList(hTab);
    int selected = TabCtrl_GetCurSel(hTab);
    POINT ptMouse;
    ::GetCursorPos(&ptMouse);
    ::ScreenToClient(hTab, &ptMouse);
    bool bEnabled = (::IsWindowEnabled(hTab) != FALSE);
    bool bShowFocus = (::GetFocus() == hTab)
            && (::SendMessage(hTab, WM_QUERYUISTATE, 0, 0) & UISF_HIDEFOCUS) == 0;
    HPEN hBorder = ::CreatePen(PS_SOLID, 1, c_editBorderDark);
    HGDIOBJ hOldPen = ::SelectObject(hdc, hBorder);

    int count = TabCtrl_GetItemCount(hTab);
    for (int i = 0; i < count; ++i)
    {
        RECT rcItem;
        if (!TabCtrl_GetItemRect(hTab, i, &rcItem))
        {
            continue;
        }
        bool bSelected = (i == selected);
        if (bSelected)
        {
            // the selected tab stands a little proud and joins the page
            ::InflateRect(&rcItem, 2, 0);
            rcItem.top -= 2;
            rcItem.bottom = rcPage.top + 1;
        }
        COLORREF face = c_tabInactiveDark;
        if (bSelected)
        {
            face = c_comboBackgroundDark;
        }
        else if (::PtInRect(&rcItem, ptMouse))
        {
            face = c_tabHotDark;
        }
        FillSolid(hdc, rcItem, face);
        // left, top and right edges
        ::MoveToEx(hdc, rcItem.left, rcItem.bottom - (bSelected ? 1 : 0), NULL);
        ::LineTo(hdc, rcItem.left, rcItem.top);
        ::LineTo(hdc, rcItem.right - 1, rcItem.top);
        ::LineTo(hdc, rcItem.right - 1, rcItem.bottom - (bSelected ? 0 : 1));

        TCHAR text[256] = {0};
        TCITEM item;
        memset(&item, 0, sizeof(TCITEM));
        item.mask = TCIF_TEXT | TCIF_IMAGE;
        item.pszText = text;
        item.cchTextMax = _countof(text) - 1;
        item.iImage = -1;
        TabCtrl_GetItem(hTab, i, &item);

        RECT rcText = rcItem;
        ::InflateRect(&rcText, -4, 0);
        if (hImages != NULL && item.iImage >= 0)
        {
            int cx = 0;
            int cy = 0;
            ImageList_GetIconSize(hImages, &cx, &cy);
            ImageList_Draw(hImages, item.iImage, hdc, rcText.left, (rcText.top + rcText.bottom - cy) / 2, ILD_TRANSPARENT);
            rcText.left += cx + 3;
        }
        ::SetTextColor(hdc, !bEnabled
                ? c_buttonDisabledTextDark
                : (bSelected ? c_comboTextDark : RGB(200, 200, 200)));
        ::DrawText(hdc, text, -1, &rcText, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
        if (bSelected && bShowFocus)
        {
            RECT rcFocus = rcItem;
            ::InflateRect(&rcFocus, -3, -3);
            ::SetTextColor(hdc, c_comboTextDark);
            ::DrawFocusRect(hdc, &rcFocus);
        }
    }
    ::SelectObject(hdc, hOldPen);
    ::DeleteObject(hBorder);
    ::SetTextColor(hdc, oldTextColour);
    ::SetBkMode(hdc, oldBkMode);
    ::SelectObject(hdc, hOldFont);
}

static LRESULT CALLBACK DarkTabSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_PAINT:
    case WM_PRINTCLIENT:
        if (DarkModeEnabled()
                && (::GetWindowLong(hWnd, GWL_STYLE) & (TCS_OWNERDRAWFIXED | TCS_BUTTONS | TCS_VERTICAL | TCS_BOTTOM)) == 0)
        {
            if (wParam != 0)
            {
                PaintDarkTabControl(hWnd, reinterpret_cast<HDC>(wParam));
            }
            else
            {
                // double buffered, as the whole control is repainted
                PAINTSTRUCT ps;
                HDC hdc = ::BeginPaint(hWnd, &ps);
                RECT rc;
                ::GetClientRect(hWnd, &rc);
                HDC hMem = ::CreateCompatibleDC(hdc);
                HBITMAP hBitmap = ::CreateCompatibleBitmap(hdc, rc.right, rc.bottom);
                HGDIOBJ hOld = ::SelectObject(hMem, hBitmap);
                PaintDarkTabControl(hWnd, hMem);
                ::BitBlt(hdc, 0, 0, rc.right, rc.bottom, hMem, 0, 0, SRCCOPY);
                ::SelectObject(hMem, hOld);
                ::DeleteObject(hBitmap);
                ::DeleteDC(hMem);
                ::EndPaint(hWnd, &ps);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        if (DarkModeEnabled())
        {
            return TRUE;    // WM_PAINT fills the whole control
        }
        break;
    case WM_MOUSEMOVE:
        {
            // repaint for the mouse over highlight, and ask to be told when
            // the mouse leaves so the highlight can be removed
            if (DarkModeEnabled())
            {
                TRACKMOUSEEVENT tme = {sizeof(TRACKMOUSEEVENT), TME_LEAVE, hWnd, 0};
                ::TrackMouseEvent(&tme);
                ::InvalidateRect(hWnd, NULL, FALSE);
            }
        }
        break;
    case WM_MOUSELEAVE:
    case WM_SETFOCUS:
    case WM_KILLFOCUS:
    case WM_ENABLE:
        if (DarkModeEnabled())
        {
            ::InvalidateRect(hWnd, NULL, FALSE);
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkTabSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

//-----------------------------------------------------------------------
// Dark mode support for progress bars (e.g. the status bar progress shown
// while downloading from the wiki). The themed bar is always light, so in
// dark mode a dark track with an accent coloured fill is painted by us.
// Marquee (busy) progress bars are left to Windows.
const UINT_PTR c_darkProgressSubclassId = 0x44444270;    // arbitrary, unique to this subclass
const COLORREF c_progressTrackDark = RGB(45, 45, 45);

static bool IsProgressBar(HWND hWnd)
{
    return IsWindowOfClass(hWnd, PROGRESS_CLASS);
}

static void PaintDarkProgressBar(HWND hProgress, HDC hdc)
{
    RECT rc;
    ::GetClientRect(hProgress, &rc);
    FillSolid(hdc, rc, c_progressTrackDark);
    FrameSolid(hdc, rc, c_editBorderDark);

    PBRANGE range = {0, 0};
    ::SendMessage(hProgress, PBM_GETRANGE, FALSE, reinterpret_cast<LPARAM>(&range));
    int pos = static_cast<int>(::SendMessage(hProgress, PBM_GETPOS, 0, 0));
    int span = range.iHigh - range.iLow;
    if (span > 0 && pos > range.iLow)
    {
        RECT rcFill = rc;
        ::InflateRect(&rcFill, -1, -1);
        bool bVertical = (::GetWindowLong(hProgress, GWL_STYLE) & PBS_VERTICAL) != 0;
        int done = min(pos, range.iHigh) - range.iLow;
        if (bVertical)
        {
            // vertical bars fill from the bottom up
            int height = rcFill.bottom - rcFill.top;
            rcFill.top = rcFill.bottom - ::MulDiv(height, done, span);
        }
        else
        {
            int width = rcFill.right - rcFill.left;
            rcFill.right = rcFill.left + ::MulDiv(width, done, span);
        }
        COLORREF fill = c_accentColour;
        switch (::SendMessage(hProgress, PBM_GETSTATE, 0, 0))
        {
        case PBST_ERROR:    fill = RGB(196, 43, 28); break;     // red
        case PBST_PAUSED:   fill = RGB(157, 93, 0); break;      // amber
        }
        if (!::IsWindowEnabled(hProgress))
        {
            fill = c_buttonDisabledTextDark;
        }
        FillSolid(hdc, rcFill, fill);
    }
}

static LRESULT CALLBACK DarkProgressSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    bool bDarkPainted = DarkModeEnabled()
            && (::GetWindowLong(hWnd, GWL_STYLE) & PBS_MARQUEE) == 0;
    switch (uMsg)
    {
    case WM_PAINT:
    case WM_PRINTCLIENT:
        if (bDarkPainted)
        {
            if (wParam != 0)
            {
                PaintDarkProgressBar(hWnd, reinterpret_cast<HDC>(wParam));
            }
            else
            {
                PAINTSTRUCT ps;
                HDC hdc = ::BeginPaint(hWnd, &ps);
                PaintDarkProgressBar(hWnd, hdc);
                ::EndPaint(hWnd, &ps);
            }
            return 0;
        }
        break;
    case WM_ERASEBKGND:
        if (bDarkPainted)
        {
            return TRUE;    // WM_PAINT fills the whole control
        }
        break;
    case PBM_SETPOS:
    case PBM_DELTAPOS:
    case PBM_STEPIT:
    case PBM_SETRANGE:
    case PBM_SETRANGE32:
    case PBM_SETSTATE:
    case WM_ENABLE:
        {
            // the themed bar animates its changes, ours repaints at once
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (bDarkPainted)
            {
                ::InvalidateRect(hWnd, NULL, FALSE);
            }
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkProgressSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

//-----------------------------------------------------------------------
// Dark mode support for scroll bars. The controls handled above already get
// dark scroll bars from their theme. This covers the rest: scrolling panes
// and views, our own custom controls that scroll, and scroll bar controls.
// Windows' dark Explorer theme draws a window's standard scroll bars dark.
const UINT_PTR c_darkScrollSubclassId = 0x44444253;     // arbitrary, unique to this subclass

static bool IsDialogWindow(HWND hWnd)
{
    return IsWindowOfClass(hWnd, _T("#32770"));
}

// native tooltips, such as those of list and tree controls. Windows' dark
// Explorer theme draws them dark. (MFC's own CMFCToolTipCtrl tooltips are
// also of this class but draw themselves using the visual manager.)
static bool IsTooltipWindow(HWND hWnd)
{
    return IsWindowOfClass(hWnd, TOOLTIPS_CLASS);
}

static bool IsScrollBarControl(HWND hWnd)
{
    return IsWindowOfClass(hWnd, WC_SCROLLBAR);
}

// controls with their own dark mode handling (including their scroll bars)
static bool IsSeparatelyThemedControl(HWND hWnd)
{
    return IsComboBox(hWnd)
            || IsEditControl(hWnd)
            || IsListBox(hWnd)
            || IsListView(hWnd)
            || IsTreeView(hWnd)
            || IsHeaderControl(hWnd)
            || IsTabControl(hWnd)
            || IsProgressBar(hWnd)
            || IsButton(hWnd)
            || IsStaticControl(hWnd)
            || IsTrackBar(hWnd);
}

// child windows that show scroll bars: scroll bar controls, and anything
// created with scroll bars that is not themed in its own right
static bool WantsDarkScrollBars(HWND hWnd, LONG style)
{
    if ((style & WS_CHILD) == 0)
    {
        return false;
    }
    if (IsScrollBarControl(hWnd))
    {
        return true;
    }
    return (style & (WS_VSCROLL | WS_HSCROLL)) != 0
            && !IsSeparatelyThemedControl(hWnd)
            && !IsDialogWindow(hWnd);
}

static void ApplyThemeToScrollBars(HWND hWnd, bool bDark)
{
    ::SetWindowTheme(hWnd, bDark ? L"DarkMode_Explorer" : NULL, NULL);
}

static LRESULT CALLBACK DarkScrollSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_CREATE:
        {
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (result != -1 && DarkModeEnabled())
            {
                ApplyThemeToScrollBars(hWnd, true);
            }
            // only needed to theme the window once it exists
            ::RemoveWindowSubclass(hWnd, DarkScrollSubclassProc, uIdSubclass);
            return result;
        }
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkScrollSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

//-----------------------------------------------------------------------
// Dark mode support for dialogs: a dark background (which the static text,
// check box and group box handling above then picks up) and a dark title bar
// for top level dialogs. Dialogs that paint their own background (panes using
// the visual manager, the enhancement tree dialogs) are not affected, as they
// do not use the default dialog background.
const UINT_PTR c_darkDialogSubclassId = 0x44444244;     // arbitrary, unique to this subclass

// dark or light Windows title bar
void ApplyThemeToTitleBar(HWND hWnd, BOOL bDark)
{
    HRESULT hr = ::DwmSetWindowAttribute(
            hWnd,
            DWMWA_USE_IMMERSIVE_DARK_MODE,
            &bDark,
            sizeof(bDark));
    if (FAILED(hr))
    {
        // Windows 10 builds before 20H1 (19041) use the undocumented value 19
        const DWORD c_immersiveDarkModeBefore20H1 = 19;
        ::DwmSetWindowAttribute(
                hWnd,
                c_immersiveDarkModeBefore20H1,
                &bDark,
                sizeof(bDark));
    }
    // DWM only repaints the caption when the frame changes, RedrawWindow
    // with RDW_FRAME is not enough to update it on a runtime change
    ::SetWindowPos(
            hWnd,
            NULL,
            0,
            0,
            0,
            0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
}

static bool HasWindowsTitleBar(HWND hWnd)
{
    LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
    return (style & WS_CHILD) == 0
            && (style & WS_CAPTION) == WS_CAPTION;
}

static LRESULT CALLBACK DarkDialogSubclassProc(
        HWND hWnd,
        UINT uMsg,
        WPARAM wParam,
        LPARAM lParam,
        UINT_PTR uIdSubclass,
        DWORD_PTR /*dwRefData*/)
{
    switch (uMsg)
    {
    case WM_INITDIALOG:
        {
            // only our own MFC dialogs follow the theme. Message boxes and
            // the system file dialogs are left as Windows draws them.
            if (CWnd::FromHandlePermanent(hWnd) == NULL)
            {
                ::RemoveWindowSubclass(hWnd, DarkDialogSubclassProc, uIdSubclass);
                return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            }
            // the dialog is also the parent of its static text
            ::SetWindowSubclass(hWnd, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
            LRESULT result = ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            if (DarkModeEnabled()
                    && (::GetWindowLong(hWnd, GWL_STYLE) & WS_CHILD) != 0)
            {
                // child dialogs are the scrolling panes and views
                ApplyThemeToScrollBars(hWnd, true);
            }
            if (DarkModeEnabled() && HasWindowsTitleBar(hWnd))
            {
                ApplyThemeToTitleBar(hWnd, TRUE);
            }
            return result;
        }
    case WM_CTLCOLORDLG:
        if (DarkModeEnabled())
        {
            // the brush the dialog erases its background with
            ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
            ::SetTextColor(reinterpret_cast<HDC>(wParam), c_comboTextDark);
            ::SetBkColor(reinterpret_cast<HDC>(wParam), c_comboBackgroundDark);
            return reinterpret_cast<LRESULT>(DarkComboBackgroundBrush());
        }
        break;
    case WM_NCDESTROY:
        ::RemoveWindowSubclass(hWnd, DarkDialogSubclassProc, uIdSubclass);
        break;
    }
    return ::DefSubclassProc(hWnd, uMsg, wParam, lParam);
}

// Hyperlink colours, used by CMFCLinkCtrl (the link in the About box). The
// standard blue is hard to read on a dark background. The original colours
// are saved the first time so leaving dark mode restores them.
void ApplyThemeToLinkColours(bool bDark)
{
    static bool s_bSaved = false;
    static COLORREF s_normal = 0;
    static COLORREF s_hovered = 0;
    static COLORREF s_visited = 0;
    AFX_GLOBAL_DATA* pData = GetGlobalData();
    if (!s_bSaved)
    {
        s_normal = pData->clrHotLinkNormalText;
        s_hovered = pData->clrHotLinkHoveredText;
        s_visited = pData->clrHotLinkVisitedText;
        s_bSaved = true;
    }
    pData->clrHotLinkNormalText = bDark ? RGB(100, 170, 255) : s_normal;
    pData->clrHotLinkHoveredText = bDark ? RGB(150, 200, 255) : s_hovered;
    pData->clrHotLinkVisitedText = bDark ? RGB(190, 150, 255) : s_visited;
}

// for a dialog that already exists (it has had its WM_INITDIALOG)
static void SetupDialogForTheme(HWND hDialog)
{
    ::SetWindowSubclass(hDialog, DarkDialogSubclassProc, c_darkDialogSubclassId, 0);
    // the dialog is also the parent of its static text
    ::SetWindowSubclass(hDialog, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
}

// Thread hook that catches every combo box as it is created, so combo boxes
// in panes and dialogs created after the theme was chosen also follow it.
// Only combo boxes whose parent is one of our MFC windows are changed, which
// leaves combo boxes in system dialogs (e.g. the file dialogs) alone.
static LRESULT CALLBACK ComboCreationHook(int nCode, WPARAM wParam, LPARAM lParam)
{
    if (nCode == HCBT_CREATEWND)
    {
        HWND hWnd = reinterpret_cast<HWND>(wParam);
        CBT_CREATEWND* pCreate = reinterpret_cast<CBT_CREATEWND*>(lParam);
        if (IsDialogWindow(hWnd))
        {
            // whether it is one of ours is checked at WM_INITDIALOG, by which
            // time MFC has attached its CWnd
            ::SetWindowSubclass(hWnd, DarkDialogSubclassProc, c_darkDialogSubclassId, 0);
        }
        else if (IsTooltipWindow(hWnd))
        {
            // tooltips are top level windows owned by the control they serve,
            // so are not covered by the parent check below. The subclass
            // gives them the dark theme once created, then removes itself.
            ::SetWindowSubclass(hWnd, DarkScrollSubclassProc, c_darkScrollSubclassId, 0);
        }
        else if (pCreate != NULL
                && pCreate->lpcs != NULL
                && pCreate->lpcs->hwndParent != NULL
                && CWnd::FromHandlePermanent(pCreate->lpcs->hwndParent) != NULL)
        {
            // the theme itself is applied when the control gets WM_CREATE
            HWND hParent = pCreate->lpcs->hwndParent;
            if (IsComboBox(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkComboSubclassProc, c_darkComboSubclassId, 0);
            }
            else if ((IsEditControl(hWnd) || IsListBox(hWnd)) && IsThemeableEdit(hParent))
            {
                ::SetWindowSubclass(hWnd, DarkEditSubclassProc, c_darkEditSubclassId, 0);
                ::SetWindowSubclass(hParent, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
            }
            else if (IsListView(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkListViewSubclassProc, c_darkListViewSubclassId, 0);
            }
            else if (IsTreeView(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkTreeViewSubclassProc, c_darkTreeViewSubclassId, 0);
            }
            else if (IsHeaderControl(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkHeaderSubclassProc, c_darkHeaderSubclassId, 0);
            }
            else if (IsTabControl(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkTabSubclassProc, c_darkTabSubclassId, 0);
            }
            else if (IsProgressBar(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkProgressSubclassProc, c_darkProgressSubclassId, 0);
            }
            else if (IsStaticControl(hWnd) || IsTrackBar(hWnd))
            {
                // static text and slider colours come from the parent
                ::SetWindowSubclass(hParent, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
            }
            else if (WantsDarkScrollBars(hWnd, static_cast<LONG>(pCreate->lpcs->style)))
            {
                ::SetWindowSubclass(hWnd, DarkScrollSubclassProc, c_darkScrollSubclassId, 0);
            }
            else if (IsButton(hWnd))
            {
                // whether it is painted dark is decided at paint time, as MFC
                // may later make it owner drawn (CMFCButton)
                ::SetWindowSubclass(hWnd, DarkButtonSubclassProc, c_darkButtonSubclassId, 0);
            }
        }
    }
    return ::CallNextHookEx(s_hComboCreationHook, nCode, wParam, lParam);
}

// EnumChildWindows callback: tell one descendant window that the theme changed
static BOOL CALLBACK NotifyChildOfThemeChange(HWND hWnd, LPARAM lParam)
{
    if (IsDialogWindow(hWnd))
    {
        // child dialogs: panes, property pages and dialogs embedded in dialogs
        if (CWnd::FromHandlePermanent(hWnd) != NULL)
        {
            SetupDialogForTheme(hWnd);
            // the scroll bars of scrolling panes and views
            ApplyThemeToScrollBars(hWnd, lParam != 0);
        }
    }
    else if (IsComboBox(hWnd))
    {
        SetupComboBoxForTheme(hWnd, lParam != 0);
    }
    else if (IsEditControl(hWnd) || IsListBox(hWnd))
    {
        HWND hParent = ::GetParent(hWnd);
        if (IsThemeableEdit(hParent)
                && CWnd::FromHandlePermanent(hParent) != NULL)
        {
            SetupEditForTheme(hWnd, hParent, lParam != 0);
        }
    }
    else if (IsListView(hWnd) || IsButton(hWnd) || IsTreeView(hWnd)
            || IsHeaderControl(hWnd) || IsStaticControl(hWnd) || IsTabControl(hWnd)
            || IsProgressBar(hWnd) || IsTrackBar(hWnd))
    {
        HWND hParent = ::GetParent(hWnd);
        if (hParent != NULL && CWnd::FromHandlePermanent(hParent) != NULL)
        {
            if (IsListView(hWnd))
            {
                SetupListViewForTheme(hWnd, lParam != 0);
            }
            else if (IsTreeView(hWnd))
            {
                SetupTreeViewForTheme(hWnd, lParam != 0);
            }
            else if (IsHeaderControl(hWnd))
            {
                SetupHeaderForTheme(hWnd);
            }
            else if (IsTabControl(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkTabSubclassProc, c_darkTabSubclassId, 0);
            }
            else if (IsProgressBar(hWnd))
            {
                ::SetWindowSubclass(hWnd, DarkProgressSubclassProc, c_darkProgressSubclassId, 0);
            }
            else if (IsStaticControl(hWnd) || IsTrackBar(hWnd))
            {
                ::SetWindowSubclass(hParent, DarkEditParentSubclassProc, c_darkEditParentSubclassId, 0);
            }
            else
            {
                ::SetWindowSubclass(hWnd, DarkButtonSubclassProc, c_darkButtonSubclassId, 0);
            }
        }
    }
    else if (WantsDarkScrollBars(hWnd, ::GetWindowLong(hWnd, GWL_STYLE)))
    {
        // scroll bar controls and our own scrolling custom controls
        HWND hParent = ::GetParent(hWnd);
        if (CWnd::FromHandlePermanent(hWnd) != NULL
                || (hParent != NULL && CWnd::FromHandlePermanent(hParent) != NULL))
        {
            ApplyThemeToScrollBars(hWnd, lParam != 0);
        }
    }
    ::SendMessage(hWnd, UWM_THEME_CHANGED, static_cast<WPARAM>(lParam), 0L);
    return TRUE;    // continue the enumeration
}

// Tell a window and every window below it (views, panes, dialogs and their
// controls) that the theme changed, then repaint the whole tree so controls
// that pick their colours at paint time update immediately
void NotifyWindowTreeOfThemeChange(HWND hWnd, BOOL bDark)
{
    if (IsTooltipWindow(hWnd))
    {
        // an existing native tooltip (they are owned top level windows)
        ApplyThemeToScrollBars(hWnd, bDark != FALSE);
    }
    if (IsDialogWindow(hWnd) && CWnd::FromHandlePermanent(hWnd) != NULL)
    {
        // an open modeless dialog: give it the dark background and title bar
        SetupDialogForTheme(hWnd);
        if (HasWindowsTitleBar(hWnd))
        {
            ApplyThemeToTitleBar(hWnd, bDark);
        }
    }
    ::SendMessage(hWnd, UWM_THEME_CHANGED, bDark, 0L);
    // EnumChildWindows visits all descendants, not just the immediate children
    ::EnumChildWindows(hWnd, NotifyChildOfThemeChange, bDark);
    ::RedrawWindow(
            hWnd,
            NULL,
            NULL,
            RDW_ALLCHILDREN | RDW_INVALIDATE | RDW_UPDATENOW | RDW_FRAME | RDW_ERASE);
}

struct OwnedWindowSearch
{
    HWND hOwner;
    std::vector<HWND> windows;
};

// Native Windows menus (the window system menu and the right click menu of
// edit boxes) are not drawn by the MFC visual manager. Windows 10 1903 and
// later can draw them dark through uxtheme functions that are exported by
// ordinal only (they are undocumented, so they are looked up at run time and
// skipped if not present or on older Windows).
static bool IsWindows10_1903OrLater()
{
    typedef LONG (WINAPI *RtlGetVersionFn)(PRTL_OSVERSIONINFOW);
    HMODULE hNtDll = ::GetModuleHandleW(L"ntdll.dll");
    if (hNtDll == NULL)
    {
        return false;
    }
    RtlGetVersionFn pRtlGetVersion = reinterpret_cast<RtlGetVersionFn>(::GetProcAddress(hNtDll, "RtlGetVersion"));
    if (pRtlGetVersion == NULL)
    {
        return false;
    }
    RTL_OSVERSIONINFOW version;
    memset(&version, 0, sizeof(version));
    version.dwOSVersionInfoSize = sizeof(version);
    if (pRtlGetVersion(&version) != 0)
    {
        return false;
    }
    return version.dwMajorVersion > 10
            || (version.dwMajorVersion == 10 && version.dwBuildNumber >= 18362);
}

void ApplyThemeToNativeMenus(bool bDark)
{
    if (!IsWindows10_1903OrLater())
    {
        return;
    }
    HMODULE hUxTheme = ::GetModuleHandleW(L"uxtheme.dll");
    if (hUxTheme == NULL)
    {
        return;
    }
    // ordinal 135: SetPreferredAppMode(0 = default, 2 = force dark)
    // ordinal 136: FlushMenuThemes()
    typedef int (WINAPI *SetPreferredAppModeFn)(int);
    typedef void (WINAPI *FlushMenuThemesFn)();
    SetPreferredAppModeFn pSetPreferredAppMode = reinterpret_cast<SetPreferredAppModeFn>(
            ::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(135)));
    FlushMenuThemesFn pFlushMenuThemes = reinterpret_cast<FlushMenuThemesFn>(
            ::GetProcAddress(hUxTheme, MAKEINTRESOURCEA(136)));
    if (pSetPreferredAppMode != NULL)
    {
        const int c_appModeDefault = 0;
        const int c_appModeForceDark = 2;
        pSetPreferredAppMode(bDark ? c_appModeForceDark : c_appModeDefault);
        if (pFlushMenuThemes != NULL)
        {
            pFlushMenuThemes();
        }
    }
}

// EnumThreadWindows callback: collect top level windows owned by the main
// frame, such as floating panes and modeless dialogs. These are not children
// of the frame so a redraw of the frame does not reach them.
static BOOL CALLBACK CollectOwnedWindow(HWND hWnd, LPARAM lParam)
{
    OwnedWindowSearch* pSearch = reinterpret_cast<OwnedWindowSearch*>(lParam);
    if (hWnd != pSearch->hOwner
            && ::GetAncestor(hWnd, GA_ROOTOWNER) == pSearch->hOwner)
    {
        pSearch->windows.push_back(hWnd);
    }
    return TRUE;    // continue the enumeration
}

//---------------------------------------------------------------------------
// Public functions (DarkModeSupport.h)
void InstallDarkModeSupport()
{
    if (s_hComboCreationHook == NULL)
    {
        s_hComboCreationHook = ::SetWindowsHookEx(
                WH_CBT,
                ComboCreationHook,
                NULL,
                ::GetCurrentThreadId());
    }
}

void RemoveDarkModeSupport()
{
    if (s_hComboCreationHook != NULL)
    {
        ::UnhookWindowsHookEx(s_hComboCreationHook);
        s_hComboCreationHook = NULL;
    }
}

void NotifyOwnedWindowsOfThemeChange(HWND hOwner, BOOL bDark)
{
    OwnedWindowSearch search;
    search.hOwner = hOwner;
    ::EnumThreadWindows(::GetCurrentThreadId(), CollectOwnedWindow, reinterpret_cast<LPARAM>(&search));
    for (auto&& hOwned : search.windows)
    {
        NotifyWindowTreeOfThemeChange(hOwned, bDark);
    }
}

//===========================================================================
// CMFCVisualManagerOffice2007DarkMode: the MFC visual manager used for all
// the Office 2007 looks. Its overrides draw the MFC parts of the UI (bars,
// menus, tabs, pane captions and the like) dark when DarkModeEnabled() is
// true, and otherwise leave the drawing to CMFCVisualManagerOffice2007.
//===========================================================================
IMPLEMENT_DYNCREATE(CMFCVisualManagerOffice2007DarkMode, CMFCVisualManagerOffice2007)

// dark mode tab colours
const COLORREF c_tabAreaDark = RGB(45, 45, 45);         // strip behind the tabs
const COLORREF c_tabActiveDark = RGB(83, 83, 83);       // matches the pane background
const COLORREF c_tabHighlightDark = RGB(70, 70, 70);    // mouse over an inactive tab
// c_tabInactiveDark is defined above (same colour)
const COLORREF c_tabBorderDark = RGB(110, 110, 110);
const COLORREF c_tabTextActiveDark = RGB(255, 255, 255);
const COLORREF c_tabTextInactiveDark = RGB(200, 200, 200);
const COLORREF c_tabButtonHotDark = RGB(90, 90, 90);
const COLORREF c_tabButtonPressedDark = RGB(110, 110, 110);

// dark mode tool bar and status bar colours
const COLORREF c_barDark = RGB(60, 60, 60);                 // bar and dock site background
const COLORREF c_barButtonHotDark = RGB(90, 90, 90);
const COLORREF c_barButtonPressedDark = RGB(110, 110, 110);
const COLORREF c_barButtonCheckedDark = RGB(0, 84, 153);
const COLORREF c_barButtonBorderDark = RGB(140, 140, 140);
const COLORREF c_barSeparatorDark = RGB(110, 110, 110);
const COLORREF c_barGripperDark = RGB(150, 150, 150);
const COLORREF c_barTextDark = RGB(255, 255, 255);
const COLORREF c_barTextDisabledDark = RGB(128, 128, 128);

// dark mode menu colours
const COLORREF c_menuDark = RGB(50, 50, 50);
const COLORREF c_menuHighlightDark = RGB(72, 72, 72);
const COLORREF c_menuHighlightDisabledDark = RGB(60, 60, 60);
const COLORREF c_menuCheckBoxDark = RGB(80, 80, 80);
const COLORREF c_menuBorderDark = RGB(100, 100, 100);
const COLORREF c_menuSeparatorDark = RGB(85, 85, 85);
const COLORREF c_menuTextDark = RGB(230, 230, 230);
const COLORREF c_menuTextHighlightedDark = RGB(255, 255, 255);
const COLORREF c_menuTextDisabledDark = RGB(128, 128, 128);

CMFCVisualManagerOffice2007DarkMode::CMFCVisualManagerOffice2007DarkMode()
{
    m_brDarkTabFace.CreateSolidBrush(c_tabActiveDark);
    m_brDarkTabBorder.CreateSolidBrush(c_tabBorderDark);

    // now override the colours used in the base class

    m_clrEditBorder = RGB(255, 255, 255);
    m_clrEditSelection = RGB(128, 128, 128);

    m_clrMainClientArea = RGB(0, 0, 0);
    m_clrMenuText = RGB(255, 255, 255);
}

void CMFCVisualManagerOffice2007DarkMode::UpdateColours()
{
    m_ToolTipParams.m_clrText = RGB(255, 255, 255);
    m_ToolTipParams.m_clrFill = RGB(83, 83, 83);

    m_clrMenuLight = RGB(222, 222, 222);
    m_clrHighlight = RGB(255, 0, 0);
    m_clrHighlightDn = RGB(255, 0, 0);
    m_clrMenuBorder = RGB(255, 255, 255);
    m_clrMenuItemBorder = RGB(255, 255, 255);

    // menu background color
    m_brMenuLight.DeleteObject();
    m_brMenuLight.CreateSolidBrush(RGB(83, 83, 83));

    m_brMainClientArea.DeleteObject();
    m_brMainClientArea.CreateSolidBrush(RGB(83, 83, 83));

    //m_brMenuRarelyUsed.DeleteObject();
    //m_brMenuRarelyUsed.CreateSolidBrush(RGB(83, 83, 83));

    //m_brHighlight.DeleteObject();
    //m_brHighlight.CreateSolidBrush(RGB(83, 83, 83));

    // toolbar background colors
    m_clrToolBarGradientDark = RGB(83, 83, 83);
    m_clrToolBarGradientLight = RGB(83, 83, 83);

    //m_clrToolBarGradientVertLight = RGB(255, 0, 0);
    //m_clrToolBarGradientVertDark = RGB(255, 0, 0);

    //m_clrHighlightMenuItem = RGB(255, 0, 0);
    //m_clrHighlightGradientLight = RGB(255, 0, 0);
    //m_clrHighlightGradientDark = RGB(255, 0, 0);

    //m_colorToolBarCornerTop = RGB(255, 0, 0);
    //m_colorToolBarCornerBottom = RGB(255, 0, 0);

    //m_clrHighlightGradientLight = RGB(255, 0, 0);
    //m_clrHighlightGradientDark = RGB(255, 0, 0);
    //m_clrAppCaptionActiveStart = RGB(255, 0, 0);
    //m_clrAppCaptionActiveFinish = RGB(255, 0, 0);
    //m_clrAppCaptionInactiveStart = RGB(255, 0, 0);
    //m_clrAppCaptionInactiveFinish = RGB(255, 0, 0);
    m_clrAppCaptionActiveText = RGB(255, 255, 255);
    m_clrAppCaptionInactiveText = RGB(222, 222, 222);
    //m_clrAppCaptionActiveTitleText = RGB(255, 0, 0);
    //m_clrAppCaptionInactiveTitleText = RGB(255, 0, 0);
    m_clrMainClientArea = RGB(83, 83, 83);
    //m_clrMenuBarGradientLight = RGB(255, 0, 0);
    //m_clrMenuBarGradientDark = RGB(255, 0, 0);
    //m_clrMenuBarGradientVertLight = RGB(255, 0, 0);
    //m_clrMenuBarGradientVertDark = RGB(255, 0, 0);
    m_clrMenuBarBtnText = RGB(222, 222, 222);
    m_clrMenuBarBtnTextHighlighted = RGB(255, 255, 255);
    m_clrMenuBarBtnTextDisabled = RGB(128, 128, 128);
    m_clrToolBarBtnText = RGB(255, 0, 0);
    m_clrToolBarBtnTextHighlighted = RGB(255, 0, 0);
    m_clrToolBarBtnTextDisabled = RGB(255, 0, 0);
    m_clrMenuText = RGB(222, 222, 222);
    m_clrMenuTextHighlighted = RGB(255, 255, 255);
    m_clrMenuTextDisabled = RGB(128, 128, 128);
    //m_clrStatusBarText = RGB(255, 0, 0);
    //m_clrStatusBarTextDisabled = RGB(255, 0, 0);
    //m_clrExtenedStatusBarTextDisabled = RGB(255, 0, 0);
    //m_clrEditBorder = RGB(255, 0, 0);
    //m_clrEditBorderDisabled = RGB(255, 0, 0);
    //m_clrEditBorderHighlighted = RGB(255, 0, 0);
    //m_clrEditSelection = RGB(255, 0, 0);
    m_clrComboBorder = RGB(255, 0, 0);
    m_clrComboBorderDisabled = RGB(255, 0, 0);
    m_clrComboBorderPressed = RGB(255, 0, 0);
    m_clrComboBorderHighlighted = RGB(255, 0, 0);
    m_clrComboBtnStart = RGB(255, 0, 0);
    m_clrComboBtnFinish = RGB(255, 0, 0);
    m_clrComboBtnBorder = RGB(255, 0, 0);
    m_clrComboBtnDisabledStart = RGB(255, 0, 0);
    m_clrComboBtnDisabledFinish = RGB(255, 0, 0);
    m_clrComboBtnBorderDisabled = RGB(255, 0, 0);
    m_clrComboBtnPressedStart = RGB(255, 0, 0);
    m_clrComboBtnPressedFinish = RGB(255, 0, 0);
    m_clrComboBtnBorderPressed = RGB(255, 0, 0);
    m_clrComboBtnHighlightedStart = RGB(255, 0, 0);
    m_clrComboBtnHighlightedFinish = RGB(255, 0, 0);
    m_clrComboBtnBorderHighlighted = RGB(255, 0, 0);
    m_clrComboSelection = RGB(255, 0, 0);
    //m_clrHeaderNormalStart = RGB(255, 0, 0);
    //m_clrHeaderNormalFinish = RGB(255, 0, 0);
    //m_clrHeaderNormalBorder = RGB(255, 0, 0);
    //m_clrHeaderHighlightedStart = RGB(255, 0, 0);
    //m_clrHeaderHighlightedFinish = RGB(255, 0, 0);
    //m_clrHeaderHighlightedBorder = RGB(255, 0, 0);
    //m_clrHeaderPressedStart = RGB(255, 0, 0);
    //m_clrHeaderPressedFinish = RGB(255, 0, 0);
    //m_clrHeaderPressedBorder = RGB(255, 0, 0);
    //m_clrBarCaption = RGB(255, 0, 0);
    //m_clrMiniFrameCaption = RGB(255, 0, 0);
    //m_clrSeparator1 = RGB(255, 0, 0);
    //m_clrSeparator2 = RGB(255, 0, 0);
    //m_clrGroupText = RGB(255, 255, 0);
    //m_clrCaptionBarText = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionHighDark = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionHighLight = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionHighSpecDark = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionHighSpecLight = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionTextSpec = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionTextHighSpec = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionText = RGB(255, 0, 0);
    m_clrTaskPaneGroupCaptionTextHigh = RGB(255, 0, 0);
    m_clrTabFlatBlack = RGB(255, 0, 0);
    m_clrTabFlatHighlight = RGB(255, 0, 0);
    m_clrTabTextActive = RGB(255, 0, 0);
    m_clrTabTextInactive = RGB(255, 0, 0);
    //m_clrOutlookPageTextNormal = RGB(255, 0, 0);
    //m_clrOutlookPageTextHighlighted = RGB(255, 0, 0);
    //m_clrOutlookPageTextPressed = RGB(255, 0, 0);
    //m_clrOutlookCaptionTextNormal = RGB(255, 0, 0);
    //m_clrPlannerTodayCaption[4] = RGB(255, 0, 0);
    //m_clrPlannerTodayBorder = RGB(255, 0, 0);
    //m_clrPlannerNcArea = RGB(255, 0, 0);
    //m_clrPlannerNcLine = RGB(255, 0, 0);
    //m_clrPlannerNcText = RGB(255, 0, 0);
    m_clrPopupGradientLight = RGB(83, 83, 83);
    m_clrPopupGradientDark = RGB(83, 83, 83);
    //m_clrRibbonHyperlinkInactive = RGB(255, 0, 0);
    //m_clrRibbonHyperlinkActive = RGB(255, 0, 0);
    //m_clrRibbonStatusbarHyperlinkInactive = RGB(255, 0, 0);
    //m_clrRibbonStatusbarHyperlinkActive = RGB(255, 0, 0);

    // Ribbon Bar properties
    //pDarkVisMan->SetClrRibbonBarBackground(RGB(60, 60, 60));
    //pDarkVisMan->SetClrRibbonBarTextPB(RGB(255, 255, 255));
    //pDarkVisMan->SetClrRibbonBarTextHighlightedPB(RGB(255, 255, 255));

    // Ribbon Category Properties
    //pDarkVisMan->SetClrRibbonCategoryBkTop(RGB(90, 90, 90));
    //pDarkVisMan->SetClrRibbonCategoryBkBottom(RGB(30, 30, 30));

    // Ribbon Panel Properties
    //pDarkVisMan->SetClrRibbonPanelBkTop(RGB(0, 0, 0));
    //pDarkVisMan->SetClrRibbonPanelBkBottom(RGB(90, 90, 90));
    //pDarkVisMan->SetClrRibbonPanelCaptionBk(RGB(0, 0, 0));
    //pDarkVisMan->SetClrRibbonPanelCaptionTextPB(RGB(255, 255, 255));
    //pDarkVisMan->SetClrRibbonPanelCaptionTextHighlightedPB(
     //m_clrRibbonPanelCaptionTextHighlighted = RGB(255, 255, 255);
    //pDarkVisMan->SetClrRibbonPanelTextPB(RGB(255, 255, 255));

    // Ribbon Panel outline colour
    //pDarkVisMan->SetClrRibbonPanelOutline(RGB(255, 255, 255));
    m_clrRibbonCategoryText= RGB(255, 0, 0);
    m_clrRibbonCategoryTextHighlighted= RGB(255, 0, 0);
    m_clrRibbonCategoryTextDisabled= RGB(255, 0, 0);
    m_clrRibbonPanelText= RGB(255, 0, 0);
    m_clrRibbonPanelTextHighlighted= RGB(255, 0, 0);
    m_clrRibbonPanelCaptionText= RGB(255, 0, 0);
    m_clrRibbonPanelCaptionTextHighlighted= RGB(255, 0, 0);
    m_clrRibbonKeyTipTextNormal= RGB(255, 0, 0);
    m_clrRibbonKeyTipTextDisabled= RGB(255, 0, 0);
    m_clrRibbonEdit= RGB(255, 0, 0);
    m_clrRibbonEditDisabled= RGB(255, 0, 0);
    m_clrRibbonEditHighlighted= RGB(255, 0, 0);
    m_clrRibbonEditPressed= RGB(255, 0, 0);
    m_clrRibbonEditBorder= RGB(255, 0, 0);
    m_clrRibbonEditBorderDisabled= RGB(255, 0, 0);
    m_clrRibbonEditBorderHighlighted= RGB(255, 0, 0);
    m_clrRibbonEditBorderPressed= RGB(255, 0, 0);
    m_clrRibbonEditSelection= RGB(255, 0, 0);
    m_clrRibbonComboBtnStart= RGB(255, 0, 0);
    m_clrRibbonComboBtnFinish= RGB(255, 0, 0);
    m_clrRibbonComboBtnBorder= RGB(255, 0, 0);
    m_clrRibbonComboBtnDisabledStart= RGB(255, 0, 0);
    m_clrRibbonComboBtnDisabledFinish= RGB(255, 0, 0);
    m_clrRibbonComboBtnBorderDisabled= RGB(255, 0, 0);
    m_clrRibbonComboBtnPressedStart= RGB(255, 0, 0);
    m_clrRibbonComboBtnPressedFinish= RGB(255, 0, 0);
    m_clrRibbonComboBtnBorderPressed= RGB(255, 0, 0);
    m_clrRibbonComboBtnHighlightedStart= RGB(255, 0, 0);
    m_clrRibbonComboBtnHighlightedFinish= RGB(255, 0, 0);
    m_clrRibbonComboBtnBorderHighlighted= RGB(255, 0, 0);
    m_clrRibbonContextPanelText= RGB(255, 0, 0);
    m_clrRibbonContextPanelTextHighlighted= RGB(255, 0, 0);
    m_clrRibbonContextPanelCaptionText= RGB(255, 0, 0);
    m_clrRibbonContextPanelCaptionTextHighlighted= RGB(255, 0, 0);


    m_clrTabFlatBlack = RGB(255, 0, 0);
    m_clrTabFlatHighlight = RGB(255, 0, 0);
    m_clrTabTextActive = RGB(255, 0, 0);
    m_clrTabTextInactive = RGB(255, 0, 0);
    m_clrOutlookPageTextNormal = RGB(255, 0, 0);
    m_clrOutlookPageTextHighlighted = RGB(255, 0, 0);
    m_clrOutlookPageTextPressed = RGB(255, 0, 0);
    m_clrOutlookCaptionTextNormal = RGB(255, 0, 0);
}

//---------------------------------------------------------------------------
// Tab drawing
void CMFCVisualManagerOffice2007DarkMode::OnEraseTabsArea(
        CDC* pDC,
        CRect rect,
        const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnEraseTabsArea(pDC, rect, pTabWnd);
        return;
    }
    pDC->FillSolidRect(rect, c_tabAreaDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawTab(
        CDC* pDC,
        CRect rectTab,
        int iTab,
        BOOL bIsActive,
        const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawTab(pDC, rectTab, iTab, bIsActive, pTabWnd);
        return;
    }
    const BOOL bBottom = pTabWnd->GetLocation() == CMFCBaseTabCtrl::LOCATION_BOTTOM;
    const BOOL bIsHighlight = (iTab == pTabWnd->GetHighlightedTab());

    // flat tab: the active tab joins the content area, the others sit back
    COLORREF face = c_tabInactiveDark;
    if (bIsActive)
    {
        face = c_tabActiveDark;
    }
    else if (bIsHighlight)
    {
        face = c_tabHighlightDark;
    }
    CRect rectFace(rectTab);
    if (!bIsActive)
    {
        // inactive tabs are slightly shorter, away from the content area
        if (bBottom)
        {
            rectFace.bottom -= 2;
        }
        else
        {
            rectFace.top += 2;
        }
    }
    pDC->FillSolidRect(rectFace, face);

    // border on the three sides away from the content
    CPen pen(PS_SOLID, 1, c_tabBorderDark);
    CPen* pOldPen = pDC->SelectObject(&pen);
    if (bBottom)
    {
        pDC->MoveTo(rectFace.left, rectFace.top);
        pDC->LineTo(rectFace.left, rectFace.bottom - 1);
        pDC->LineTo(rectFace.right - 1, rectFace.bottom - 1);
        pDC->LineTo(rectFace.right - 1, rectFace.top - 1);
    }
    else
    {
        pDC->MoveTo(rectFace.left, rectFace.bottom);
        pDC->LineTo(rectFace.left, rectFace.top);
        pDC->LineTo(rectFace.right - 1, rectFace.top);
        pDC->LineTo(rectFace.right - 1, rectFace.bottom);
    }
    pDC->SelectObject(pOldPen);

    // icon and label, as the standard drawing does them
    COLORREF clrText = pTabWnd->GetTabTextColor(iTab);
    if (clrText == (COLORREF)-1)
    {
        clrText = GetTabTextColor(pTabWnd, iTab, bIsActive);
    }
    OnDrawTabContent(pDC, rectTab, iTab, bIsActive, pTabWnd, clrText);
}

void CMFCVisualManagerOffice2007DarkMode::OnFillTab(
        CDC* pDC,
        CRect rectFill,
        CBrush* pbrFill,
        int iTab,
        BOOL bIsActive,
        const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnFillTab(pDC, rectFill, pbrFill, iTab, bIsActive, pTabWnd);
        return;
    }
    COLORREF face = bIsActive ? c_tabActiveDark : c_tabInactiveDark;
    if (!bIsActive && iTab == pTabWnd->GetHighlightedTab())
    {
        face = c_tabHighlightDark;
    }
    pDC->FillSolidRect(rectFill, face);
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetTabTextColor(
        const CMFCBaseTabCtrl* pTabWnd,
        int iTab,
        BOOL bIsActive)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::GetTabTextColor(pTabWnd, iTab, bIsActive);
    }
    return bIsActive ? c_tabTextActiveDark : c_tabTextInactiveDark;
}

BOOL CMFCVisualManagerOffice2007DarkMode::OnEraseTabsFrame(
        CDC* pDC,
        CRect rect,
        const CMFCBaseTabCtrl* pTabWnd)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::OnEraseTabsFrame(pDC, rect, pTabWnd);
    }
    pDC->FillSolidRect(rect, c_tabActiveDark);
    return TRUE;
}

void CMFCVisualManagerOffice2007DarkMode::OnEraseTabsButton(
        CDC* pDC,
        CRect rect,
        CMFCButton* pButton,
        CMFCBaseTabCtrl* pWndTab)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnEraseTabsButton(pDC, rect, pButton, pWndTab);
        return;
    }
    // the scroll / close buttons on the tab strip
    COLORREF face = c_tabAreaDark;
    if (pButton->IsPressed())
    {
        face = c_tabButtonPressedDark;
    }
    else if (pButton->IsHighlighted())
    {
        face = c_tabButtonHotDark;
    }
    pDC->FillSolidRect(rect, face);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawTabsButtonBorder(
        CDC* pDC,
        CRect& rect,
        CMFCButton* pButton,
        UINT uiState,
        CMFCBaseTabCtrl* pWndTab)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawTabsButtonBorder(pDC, rect, pButton, uiState, pWndTab);
        return;
    }
    if (pButton->IsPressed() || pButton->IsHighlighted())
    {
        pDC->FrameRect(rect, &m_brDarkTabBorder);
    }
}

void CMFCVisualManagerOffice2007DarkMode::GetTabFrameColors(
        const CMFCBaseTabCtrl* pTabWnd,
        COLORREF& clrDark,
        COLORREF& clrBlack,
        COLORREF& clrHighlight,
        COLORREF& clrFace,
        COLORREF& clrDarkShadow,
        COLORREF& clrLight,
        CBrush*& pbrFace,
        CBrush*& pbrBlack)
{
    CMFCVisualManagerOffice2007::GetTabFrameColors(
            pTabWnd,
            clrDark,
            clrBlack,
            clrHighlight,
            clrFace,
            clrDarkShadow,
            clrLight,
            pbrFace,
            pbrBlack);
    if (DarkModeEnabled())
    {
        // used for the frame around the tab content and any tab styles
        // not drawn by the overrides above
        clrDark = c_tabBorderDark;
        clrBlack = c_tabBorderDark;
        clrHighlight = c_tabBorderDark;
        clrFace = c_tabActiveDark;
        clrDarkShadow = c_tabAreaDark;
        clrLight = c_tabActiveDark;
        pbrFace = &m_brDarkTabFace;
        pbrBlack = &m_brDarkTabBorder;
    }
}

//---------------------------------------------------------------------------
// Tool bar, menu bar, dock site and status bar drawing
bool CMFCVisualManagerOffice2007DarkMode::IsDarkToolBar(CBasePane* pBar) const
{
    // tool bars and the menu bar, but not drop down menus (drawn as menus)
    return DarkModeEnabled()
            && pBar != NULL
            && !pBar->IsDialogControl()
            && pBar->IsKindOf(RUNTIME_CLASS(CMFCToolBar))
            && !pBar->IsKindOf(RUNTIME_CLASS(CMFCPopupMenuBar));
}

bool CMFCVisualManagerOffice2007DarkMode::IsDarkMenu(CBasePane* pBar) const
{
    // the item list inside a drop down or context menu
    return DarkModeEnabled()
            && pBar != NULL
            && !pBar->IsDialogControl()
            && pBar->IsKindOf(RUNTIME_CLASS(CMFCPopupMenuBar));
}

bool CMFCVisualManagerOffice2007DarkMode::IsDarkMenuButton(CMFCToolBarButton* pButton) const
{
    if (pButton == NULL)
    {
        return false;
    }
    CBasePane* pBar = DYNAMIC_DOWNCAST(CBasePane, pButton->GetParentWnd());
    return IsDarkMenu(pBar);
}

bool CMFCVisualManagerOffice2007DarkMode::IsDarkToolBarButton(CMFCToolBarButton* pButton) const
{
    if (pButton == NULL)
    {
        return false;
    }
    CBasePane* pBar = DYNAMIC_DOWNCAST(CBasePane, pButton->GetParentWnd());
    return IsDarkToolBar(pBar);
}

void CMFCVisualManagerOffice2007DarkMode::OnFillBarBackground(
        CDC* pDC,
        CBasePane* pBar,
        CRect rectClient,
        CRect rectClip,
        BOOL bNCArea)
{
    if (DarkModeEnabled()
            && pBar != NULL
            && !pBar->IsDialogControl()
            && (IsDarkToolBar(pBar)
                || pBar->IsKindOf(RUNTIME_CLASS(CDockSite))
                || pBar->IsKindOf(RUNTIME_CLASS(CMFCStatusBar))))
    {
        pDC->FillSolidRect(rectClient, c_barDark);
        return;
    }
    if (IsDarkMenu(pBar))
    {
        // flat menu background, no separate image column
        pDC->FillSolidRect(rectClip.IsRectEmpty() ? rectClient : rectClip, c_menuDark);
        return;
    }
    CMFCVisualManagerOffice2007::OnFillBarBackground(pDC, pBar, rectClient, rectClip, bNCArea);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawBarGripper(
        CDC* pDC,
        CRect rectGripper,
        BOOL bHorz,
        CBasePane* pBar)
{
    if (!IsDarkToolBar(pBar))
    {
        CMFCVisualManagerOffice2007::OnDrawBarGripper(pDC, rectGripper, bHorz, pBar);
        return;
    }
    // a line of small dots along the gripper
    const int c_dot = 2;
    const int c_step = 4;
    if (bHorz)
    {
        int x = rectGripper.CenterPoint().x - c_dot / 2;
        for (int y = rectGripper.top + 3; y + c_dot <= rectGripper.bottom - 3; y += c_step)
        {
            pDC->FillSolidRect(x, y, c_dot, c_dot, c_barGripperDark);
        }
    }
    else
    {
        int y = rectGripper.CenterPoint().y - c_dot / 2;
        for (int x = rectGripper.left + 3; x + c_dot <= rectGripper.right - 3; x += c_step)
        {
            pDC->FillSolidRect(x, y, c_dot, c_dot, c_barGripperDark);
        }
    }
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawSeparator(
        CDC* pDC,
        CBasePane* pBar,
        CRect rect,
        BOOL bIsHoriz)
{
    if (IsDarkMenu(pBar))
    {
        // menu separator: a line across the menu, starting after the image column
        CRect rectBar;
        pBar->GetClientRect(rectBar);
        int left = rect.left + CMFCToolBar::GetMenuImageSize().cx + GetMenuImageMargin() + 1;
        pDC->FillSolidRect(left, rect.CenterPoint().y, rectBar.right - left - 2, 1, c_menuSeparatorDark);
        return;
    }
    if (!IsDarkToolBar(pBar))
    {
        CMFCVisualManagerOffice2007::OnDrawSeparator(pDC, pBar, rect, bIsHoriz);
        return;
    }
    // a single line across the middle of the separator space
    if (bIsHoriz)
    {
        // horizontal bar, vertical line
        int inset = rect.Height() / 5;
        pDC->FillSolidRect(rect.CenterPoint().x, rect.top + inset, 1, rect.Height() - 2 * inset, c_barSeparatorDark);
    }
    else
    {
        int inset = rect.Width() / 5;
        pDC->FillSolidRect(rect.left + inset, rect.CenterPoint().y, rect.Width() - 2 * inset, 1, c_barSeparatorDark);
    }
}

void CMFCVisualManagerOffice2007DarkMode::OnFillButtonInterior(
        CDC* pDC,
        CMFCToolBarButton* pButton,
        CRect rect,
        CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (IsDarkMenuButton(pButton))
    {
        // the image box of a menu item: shaded when the item is checked
        const bool bMenuChecked = (pButton->m_nStyle & TBBS_CHECKED) != 0;
        if (bMenuChecked)
        {
            pDC->FillSolidRect(rect, c_menuCheckBoxDark);
        }
        else if (state == ButtonsIsPressed || state == ButtonsIsHighlighted)
        {
            pDC->FillSolidRect(rect, c_menuHighlightDark);
        }
        return;
    }
    if (!IsDarkToolBarButton(pButton))
    {
        CMFCVisualManagerOffice2007::OnFillButtonInterior(pDC, pButton, rect, state);
        return;
    }
    const bool bChecked = (pButton->m_nStyle & TBBS_CHECKED) != 0;
    const bool bCustomize = pButton->IsKindOf(RUNTIME_CLASS(CMFCCustomizeButton)) != FALSE;
    COLORREF face = CLR_NONE;
    if (state == ButtonsIsPressed || pButton->IsDroppedDown())
    {
        face = c_barButtonPressedDark;
    }
    else if (state == ButtonsIsHighlighted)
    {
        face = bChecked ? c_barButtonCheckedDark : c_barButtonHotDark;
    }
    else if (bChecked)
    {
        face = c_barButtonCheckedDark;
    }
    else if (bCustomize)
    {
        // the customize drop down at the end of the bar is always shaded
        face = RGB(75, 75, 75);
    }
    if (face != CLR_NONE)
    {
        pDC->FillSolidRect(rect, face);
    }
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawButtonBorder(
        CDC* pDC,
        CMFCToolBarButton* pButton,
        CRect rect,
        CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (IsDarkMenuButton(pButton))
    {
        if ((pButton->m_nStyle & TBBS_CHECKED) != 0)
        {
            CBrush border(c_menuBorderDark);
            pDC->FrameRect(rect, &border);
        }
        return;
    }
    if (!IsDarkToolBarButton(pButton))
    {
        CMFCVisualManagerOffice2007::OnDrawButtonBorder(pDC, pButton, rect, state);
        return;
    }
    const bool bChecked = (pButton->m_nStyle & TBBS_CHECKED) != 0;
    if (state != ButtonsIsRegular || bChecked || pButton->IsDroppedDown())
    {
        CBrush border(c_barButtonBorderDark);
        pDC->FrameRect(rect, &border);
    }
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetToolbarButtonTextColor(
        CMFCToolBarButton* pButton,
        CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (!IsDarkToolBarButton(pButton))
    {
        return CMFCVisualManagerOffice2007::GetToolbarButtonTextColor(pButton, state);
    }
    const bool bDisabled = (CMFCToolBar::IsCustomizeMode() && !pButton->IsEditable())
            || (!CMFCToolBar::IsCustomizeMode() && (pButton->m_nStyle & TBBS_DISABLED) != 0);
    return bDisabled ? c_barTextDisabledDark : c_barTextDark;
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawStatusBarPaneBorder(
        CDC* pDC,
        CMFCStatusBar* pBar,
        CRect rectPane,
        UINT uiID,
        UINT nStyle)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawStatusBarPaneBorder(pDC, pBar, rectPane, uiID, nStyle);
        return;
    }
    // a divider line at the right of each pane
    pDC->FillSolidRect(rectPane.right, rectPane.top + 2, 1, rectPane.Height() - 4, c_barSeparatorDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawStatusBarSizeBox(
        CDC* pDC,
        CMFCStatusBar* pStatBar,
        CRect rectSizeBox)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawStatusBarSizeBox(pDC, pStatBar, rectSizeBox);
        return;
    }
    // the usual triangle of dots in the bottom right corner
    const int c_dot = 2;
    const int c_step = 4;
    // a 3 x 3 grid of dot positions, filled on and below the diagonal that runs
    // from the top right to the bottom left
    for (int row = 0; row < 3; ++row)
    {
        for (int col = 0; col < 3; ++col)
        {
            if (row + col >= 2)
            {
                int x = rectSizeBox.right - 2 - (3 - col) * c_step;
                int y = rectSizeBox.bottom - 2 - (3 - row) * c_step;
                pDC->FillSolidRect(x, y, c_dot, c_dot, c_barGripperDark);
            }
        }
    }
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetStatusBarPaneTextColor(
        CMFCStatusBar* pStatusBar,
        CMFCStatusBarPaneInfo* pPane)
{
    if (!DarkModeEnabled() || pPane == NULL)
    {
        return CMFCVisualManagerOffice2007::GetStatusBarPaneTextColor(pStatusBar, pPane);
    }
    if ((pPane->nStyle & SBPS_DISABLED) != 0)
    {
        return c_barTextDisabledDark;
    }
    return (pPane->clrText == (COLORREF)-1) ? c_barTextDark : pPane->clrText;
}

//---------------------------------------------------------------------------
// Menu drawing
void CMFCVisualManagerOffice2007DarkMode::OnDrawMenuBorder(
        CDC* pDC,
        CMFCPopupMenu* pMenu,
        CRect rect)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMenuBorder(pDC, pMenu, rect);
        return;
    }
    // a thin light outline, with the rest of the border in the menu colour
    CBrush border(c_menuBorderDark);
    pDC->FrameRect(rect, &border);
    CBrush face(c_menuDark);
    CRect rectInner(rect);
    for (int i = 0; i < 3; ++i)
    {
        rectInner.DeflateRect(1, 1);
        pDC->FrameRect(rectInner, &face);
    }
}

void CMFCVisualManagerOffice2007DarkMode::OnHighlightMenuItem(
        CDC* pDC,
        CMFCToolBarMenuButton* pButton,
        CRect rect,
        COLORREF& clrText)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnHighlightMenuItem(pDC, pButton, rect, clrText);
        return;
    }
    const bool bDisabled = (pButton->m_nStyle & TBBS_DISABLED) != 0;
    pDC->FillSolidRect(rect, bDisabled ? c_menuHighlightDisabledDark : c_menuHighlightDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnHighlightRarelyUsedMenuItems(
        CDC* pDC,
        CRect rectRarelyUsed)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnHighlightRarelyUsedMenuItems(pDC, rectRarelyUsed);
        return;
    }
    rectRarelyUsed.left--;
    rectRarelyUsed.right = rectRarelyUsed.left + CMFCToolBar::GetMenuImageSize().cx + 2 * GetMenuImageMargin() + 2;
    pDC->FillSolidRect(rectRarelyUsed, c_menuHighlightDisabledDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawMenuCheck(
        CDC* pDC,
        CMFCToolBarMenuButton* pButton,
        CRect rect,
        BOOL bHighlight,
        BOOL bIsRadio)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMenuCheck(pDC, pButton, rect, bHighlight, bIsRadio);
        return;
    }
    // a light tick or dot, as the standard check images are dark
    const bool bDisabled = (pButton->m_nStyle & TBBS_DISABLED) != 0;
    COLORREF colour = bDisabled ? c_menuTextDisabledDark : c_menuTextHighlightedDark;
    int size = min(rect.Width(), rect.Height()) / 2;
    CPoint centre = rect.CenterPoint();
    if (bIsRadio)
    {
        int radius = max(2, size / 3);
        CBrush brush(colour);
        CPen pen(PS_SOLID, 1, colour);
        CBrush* pOldBrush = pDC->SelectObject(&brush);
        CPen* pOldPen = pDC->SelectObject(&pen);
        pDC->Ellipse(centre.x - radius, centre.y - radius, centre.x + radius + 1, centre.y + radius + 1);
        pDC->SelectObject(pOldPen);
        pDC->SelectObject(pOldBrush);
    }
    else
    {
        POINT tick[3] =
        {
            {centre.x - size / 2, centre.y},
            {centre.x - size / 6, centre.y + size / 3},
            {centre.x + size / 2, centre.y - size / 3}
        };
        CPen pen(PS_SOLID, max(2, size / 5), colour);
        CPen* pOldPen = pDC->SelectObject(&pen);
        pDC->Polyline(tick, 3);
        pDC->SelectObject(pOldPen);
    }
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawMenuItemButton(
        CDC* pDC,
        CMFCToolBarMenuButton* pButton,
        CRect rectButton,
        BOOL bHighlight,
        BOOL bDisabled)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMenuItemButton(pDC, pButton, rectButton, bHighlight, bDisabled);
        return;
    }
    // the divider before the sub menu arrow of a split menu item
    pDC->FillSolidRect(rectButton.left - 1, rectButton.top + 3, 1, rectButton.Height() - 6, c_menuSeparatorDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawMenuScrollButton(
        CDC* pDC,
        CRect rect,
        BOOL bIsScrollDown,
        BOOL bIsHighlited,
        BOOL bIsPressed,
        BOOL bIsDisabled)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMenuScrollButton(pDC, rect, bIsScrollDown, bIsHighlited, bIsPressed, bIsDisabled);
        return;
    }
    pDC->FillSolidRect(rect, (bIsHighlited || bIsPressed) ? c_menuHighlightDark : c_menuDark);
    CMenuImages::Draw(
            pDC,
            bIsScrollDown ? CMenuImages::IdArrowDown : CMenuImages::IdArrowUp,
            rect,
            bIsDisabled ? CMenuImages::ImageGray : CMenuImages::ImageWhite);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawMenuResizeBar(
        CDC* pDC,
        CRect rect,
        int nResizeFlags)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMenuResizeBar(pDC, rect, nResizeFlags);
        return;
    }
    pDC->FillSolidRect(rect, c_menuHighlightDisabledDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawShowAllMenuItems(
        CDC* pDC,
        CRect rect,
        CMFCVisualManager::AFX_BUTTON_STATE state)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawShowAllMenuItems(pDC, rect, state);
        return;
    }
    // the "show all items" chevron at the bottom of a shortened menu
    pDC->FillSolidRect(rect, state == ButtonsIsHighlighted ? c_menuHighlightDark : c_menuDark);
    CMenuImages::Draw(pDC, CMenuImages::IdArrowShowAll, rect, CMenuImages::ImageWhite);
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetMenuItemTextColor(
        CMFCToolBarMenuButton* pButton,
        BOOL bHighlighted,
        BOOL bDisabled)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::GetMenuItemTextColor(pButton, bHighlighted, bDisabled);
    }
    if (bDisabled)
    {
        return c_menuTextDisabledDark;
    }
    return bHighlighted ? c_menuTextHighlightedDark : c_menuTextDark;
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetHighlightedMenuItemTextColor(
        CMFCToolBarMenuButton* pButton)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::GetHighlightedMenuItemTextColor(pButton);
    }
    return c_menuTextHighlightedDark;
}

//---------------------------------------------------------------------------
// Tooltips
BOOL CMFCVisualManagerOffice2007DarkMode::GetToolTipInfo(
        CMFCToolTipInfo& params,
        UINT nType)
{
    BOOL bResult = CMFCVisualManagerOffice2007::GetToolTipInfo(params, nType);
    if (DarkModeEnabled())
    {
        // flat dark tooltip with light text (the tooltip asks for these each
        // time it is shown, so they follow a change of style)
        params.m_clrFill = RGB(43, 43, 43);
        params.m_clrFillGradient = (COLORREF)-1;    // solid fill
        params.m_clrText = RGB(240, 240, 240);
        params.m_clrBorder = RGB(100, 100, 100);
        bResult = TRUE;
    }
    return bResult;
}

//---------------------------------------------------------------------------
// Docking pane captions and floating pane frames
const COLORREF c_captionActiveDark = RGB(0, 90, 158);       // the pane with focus
const COLORREF c_captionInactiveDark = RGB(64, 64, 64);
const COLORREF c_captionTextActiveDark = RGB(255, 255, 255);
const COLORREF c_captionTextInactiveDark = RGB(220, 220, 220);
const COLORREF c_frameBorderDark = RGB(100, 100, 100);

COLORREF CMFCVisualManagerOffice2007DarkMode::OnDrawPaneCaption(
        CDC* pDC,
        CDockablePane* pBar,
        BOOL bActive,
        CRect rectCaption,
        CRect rectButtons)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::OnDrawPaneCaption(pDC, pBar, bActive, rectCaption, rectButtons);
    }
    // flat caption, accent coloured for the active pane
    rectCaption.bottom += 2;    // as the standard drawing does, to meet the pane content
    pDC->FillSolidRect(rectCaption, bActive ? c_captionActiveDark : c_captionInactiveDark);
    return bActive ? c_captionTextActiveDark : c_captionTextInactiveDark;
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawCaptionButton(
        CDC* pDC,
        CMFCCaptionButton* pButton,
        BOOL bActive,
        BOOL bHorz,
        BOOL bMaximized,
        BOOL bDisabled,
        int nImageID)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawCaptionButton(pDC, pButton, bActive, bHorz, bMaximized, bDisabled, nImageID);
        return;
    }
    CRect rc = pButton->GetRect();
    if (!bDisabled && (pButton->m_bPushed || pButton->m_bFocused || pButton->m_bDroppedDown))
    {
        // lighten the caption colour behind the button: more when pressed
        COLORREF base = bActive ? c_captionActiveDark : c_captionInactiveDark;
        int amount = (pButton->m_bPushed && (pButton->m_bFocused || pButton->m_bDroppedDown)) ? 70 : 40;
        // mix towards white by amount / 255
        int red = GetRValue(base) + (255 - GetRValue(base)) * amount / 255;
        int green = GetGValue(base) + (255 - GetGValue(base)) * amount / 255;
        int blue = GetBValue(base) + (255 - GetBValue(base)) * amount / 255;
        COLORREF face = RGB(static_cast<BYTE>(red), static_cast<BYTE>(green), static_cast<BYTE>(blue));
        pDC->FillSolidRect(rc, face);
    }
    CMenuImages::IMAGES_IDS id = (nImageID != -1)
            ? (CMenuImages::IMAGES_IDS)nImageID
            : pButton->GetIconID(bHorz, bMaximized);
    if (id != (CMenuImages::IMAGES_IDS)-1)
    {
        CSize sizeImage = CMenuImages::Size();
        CPoint ptImage(rc.left + (rc.Width() - sizeImage.cx) / 2, rc.top + (rc.Height() - sizeImage.cy) / 2);
        CMenuImages::Draw(pDC, id, ptImage, bDisabled ? CMenuImages::ImageGray : CMenuImages::ImageWhite);
    }
}

COLORREF CMFCVisualManagerOffice2007DarkMode::OnFillMiniFrameCaption(
        CDC* pDC,
        CRect rectCaption,
        CPaneFrameWnd* pFrameWnd,
        BOOL bActive)
{
    if (!DarkModeEnabled())
    {
        return CMFCVisualManagerOffice2007::OnFillMiniFrameCaption(pDC, rectCaption, pFrameWnd, bActive);
    }
    if (DYNAMIC_DOWNCAST(CMFCBaseToolBar, pFrameWnd->GetPane()) != NULL)
    {
        bActive = FALSE;    // floating tool bars never show as active
    }
    pDC->FillSolidRect(rectCaption, bActive ? c_captionActiveDark : c_captionInactiveDark);
    return bActive ? c_captionTextActiveDark : c_captionTextInactiveDark;
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawMiniFrameBorder(
        CDC* pDC,
        CPaneFrameWnd* pFrameWnd,
        CRect rectBorder,
        CRect rectBorderSize)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawMiniFrameBorder(pDC, pFrameWnd, rectBorder, rectBorderSize);
        return;
    }
    // fill the four border strips in the caption colour, with a light outline
    pDC->FillSolidRect(rectBorder.left, rectBorder.top, rectBorderSize.left, rectBorder.Height(), c_captionInactiveDark);
    pDC->FillSolidRect(rectBorder.left, rectBorder.top, rectBorder.Width(), rectBorderSize.top, c_captionInactiveDark);
    pDC->FillSolidRect(rectBorder.right - rectBorderSize.right, rectBorder.top, rectBorderSize.right, rectBorder.Height(), c_captionInactiveDark);
    pDC->FillSolidRect(rectBorder.left, rectBorder.bottom - rectBorderSize.bottom, rectBorder.Width(), rectBorderSize.bottom, c_captionInactiveDark);
    CBrush outline(c_frameBorderDark);
    pDC->FrameRect(rectBorder, &outline);
}

//---------------------------------------------------------------------------
// Pane dividers
void CMFCVisualManagerOffice2007DarkMode::OnDrawPaneDivider(
        CDC* pDC,
        CPaneDivider* pSlider,
        CRect rect,
        BOOL bAutoHideMode)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawPaneDivider(pDC, pSlider, rect, bAutoHideMode);
        return;
    }
    // a flat strip a little darker than the panes either side of it
    pDC->FillSolidRect(rect, RGB(40, 40, 40));
}

//---------------------------------------------------------------------------
// Auto-hide pane tabs (CMFCAutoHideButton). The strip behind them is a
// CAutoHideDockSite, which OnFillBarBackground already fills dark.
const COLORREF c_autoHideTabDark = RGB(75, 75, 75);
const COLORREF c_autoHideTabActiveDark = RGB(0, 90, 158);   // its pane is showing
const COLORREF c_autoHideBorderDark = RGB(110, 110, 110);
const COLORREF c_autoHideTextDark = RGB(230, 230, 230);
const COLORREF c_autoHideTextActiveDark = RGB(255, 255, 255);

void CMFCVisualManagerOffice2007DarkMode::OnFillAutoHideButtonBackground(
        CDC* pDC,
        CRect rect,
        CMFCAutoHideButton* pButton)
{
    if (!DarkModeEnabled() || pButton == NULL)
    {
        CMFCVisualManagerOffice2007::OnFillAutoHideButtonBackground(pDC, rect, pButton);
        return;
    }
    pDC->FillSolidRect(rect, pButton->IsActive() ? c_autoHideTabActiveDark : c_autoHideTabDark);
}

void CMFCVisualManagerOffice2007DarkMode::OnDrawAutoHideButtonBorder(
        CDC* pDC,
        CRect rectBounds,
        CRect rectBorderSize,
        CMFCAutoHideButton* pButton)
{
    if (!DarkModeEnabled())
    {
        CMFCVisualManagerOffice2007::OnDrawAutoHideButtonBorder(pDC, rectBounds, rectBorderSize, pButton);
        return;
    }
    // rectBorderSize gives the width of the border on each side; a side
    // with no border (the edge against the frame) has 0
    if (rectBorderSize.left > 0)
    {
        pDC->FillSolidRect(rectBounds.left, rectBounds.top, rectBorderSize.left, rectBounds.Height(), c_autoHideBorderDark);
    }
    if (rectBorderSize.top > 0)
    {
        pDC->FillSolidRect(rectBounds.left, rectBounds.top, rectBounds.Width(), rectBorderSize.top, c_autoHideBorderDark);
    }
    if (rectBorderSize.right > 0)
    {
        pDC->FillSolidRect(rectBounds.right - rectBorderSize.right, rectBounds.top, rectBorderSize.right, rectBounds.Height(), c_autoHideBorderDark);
    }
    if (rectBorderSize.bottom > 0)
    {
        pDC->FillSolidRect(rectBounds.left, rectBounds.bottom - rectBorderSize.bottom, rectBounds.Width(), rectBorderSize.bottom, c_autoHideBorderDark);
    }
}

COLORREF CMFCVisualManagerOffice2007DarkMode::GetAutoHideButtonTextColor(
        CMFCAutoHideButton* pButton)
{
    if (!DarkModeEnabled() || pButton == NULL)
    {
        return CMFCVisualManagerOffice2007::GetAutoHideButtonTextColor(pButton);
    }
    return pButton->IsActive() ? c_autoHideTextActiveDark : c_autoHideTextDark;
}

//---------------------------------------------------------------------------
// CMFCButton push buttons. With Windows theming on (it is, as the program has
// a common controls 6 manifest) MFC asks the visual manager to draw the button
// face and border; the base class uses the Windows button theme, which is
// light. In dark mode draw a flat dark button instead, matching the plain
// buttons painted in MainFrm.cpp. The text and image are drawn afterwards by
// the button itself (CMFCButtonEx uses light text in dark mode).
const COLORREF c_pushFaceDark = RGB(65, 65, 65);
const COLORREF c_pushFaceHotDark = RGB(90, 90, 90);
const COLORREF c_pushFacePushedDark = RGB(45, 45, 45);
const COLORREF c_pushFaceCheckedDark = RGB(0, 84, 153);
const COLORREF c_pushFaceDisabledDark = RGB(60, 60, 60);
const COLORREF c_pushBorderDark = RGB(130, 130, 130);
const COLORREF c_pushBorderFocusDark = RGB(200, 200, 200);
const COLORREF c_pushBorderDisabledDark = RGB(95, 95, 95);

BOOL CMFCVisualManagerOffice2007DarkMode::DrawPushButtonWinXP(
        CDC* pDC,
        CRect rect,
        CMFCButton* pButton,
        UINT uiState)
{
    if (!DarkModeEnabled() || pButton == NULL)
    {
        return CMFCVisualManagerOffice2007::DrawPushButtonWinXP(pDC, rect, pButton, uiState);
    }
    COLORREF face = c_pushFaceDark;
    COLORREF border = c_pushBorderDark;
    if (!pButton->IsWindowEnabled())
    {
        face = c_pushFaceDisabledDark;
        border = c_pushBorderDisabledDark;
    }
    else if (pButton->IsPressed() || (uiState & ODS_SELECTED) != 0)
    {
        face = c_pushFacePushedDark;
    }
    else if (pButton->GetCheck())
    {
        face = c_pushFaceCheckedDark;
    }
    else if (pButton->IsHighlighted())
    {
        face = c_pushFaceHotDark;
    }
    if (pButton->IsWindowEnabled() && CWnd::GetFocus() == pButton)
    {
        border = c_pushBorderFocusDark;
    }
    pDC->FillSolidRect(rect, face);
    pDC->Draw3dRect(rect, border, border);
    return TRUE;
}
