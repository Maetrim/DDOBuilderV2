// DarkModeSupport.h
//
// Dark mode support for the standard Windows controls, dialogs, title bars and
// native menus used by the program. The MFC drawn parts of the UI (bars, panes,
// menus, tabs) are handled by the visual manager, CMFCVisualManagerOffice2007DarkMode,
// declared at the end of this file.
//
// A thread hook catches each control as it is created and subclasses it (or its
// parent) so that it draws dark while DarkModeEnabled() is true. Only controls
// whose parent is one of our MFC windows are changed, which leaves system
// dialogs such as the file dialogs as Windows draws them.
#pragma once
#include <afxvisualmanageroffice2007.h>

// install the control creation hook for the current (UI) thread. Must be done
// before any windows are created, so it is called from the CMainFrame constructor.
void InstallDarkModeSupport();
// remove the hook again, when the main frame is destroyed
void RemoveDarkModeSupport();

// dark or light Windows title bar for a top level window
void ApplyThemeToTitleBar(HWND hWnd, BOOL bDark);
// dark or light native Windows menus (system menu, edit box right click menu)
void ApplyThemeToNativeMenus(bool bDark);
// hyperlink colours used by CMFCLinkCtrl
void ApplyThemeToLinkColours(bool bDark);

// tell a window and every window below it that the theme has changed, apply
// the theme to the controls found, then repaint the whole tree
void NotifyWindowTreeOfThemeChange(HWND hWnd, BOOL bDark);
// as NotifyWindowTreeOfThemeChange, for every top level window owned by
// hOwner (floating panes and modeless dialogs)
void NotifyOwnedWindowsOfThemeChange(HWND hOwner, BOOL bDark);

// The MFC visual manager used for all the Office 2007 looks. In dark mode its
// overrides draw the MFC parts of the UI dark, otherwise the Office 2007
// drawing is used.
class CMFCVisualManagerOffice2007DarkMode :
    public CMFCVisualManagerOffice2007
{
    DECLARE_DYNCREATE(CMFCVisualManagerOffice2007DarkMode)

    CMFCVisualManagerOffice2007DarkMode();
public:
    void UpdateColours();

    // tab drawing (tabbed and docked panes). In dark mode the tabs are drawn
    // flat in dark colours, otherwise the Office 2007 drawing is used.
    virtual void OnEraseTabsArea(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd) override;
    virtual void OnDrawTab(CDC* pDC, CRect rectTab, int iTab, BOOL bIsActive, const CMFCBaseTabCtrl* pTabWnd) override;
    virtual void OnFillTab(CDC* pDC, CRect rectFill, CBrush* pbrFill, int iTab, BOOL bIsActive, const CMFCBaseTabCtrl* pTabWnd) override;
    virtual COLORREF GetTabTextColor(const CMFCBaseTabCtrl* pTabWnd, int iTab, BOOL bIsActive) override;
    virtual BOOL OnEraseTabsFrame(CDC* pDC, CRect rect, const CMFCBaseTabCtrl* pTabWnd) override;
    virtual void OnEraseTabsButton(CDC* pDC, CRect rect, CMFCButton* pButton, CMFCBaseTabCtrl* pWndTab) override;
    virtual void OnDrawTabsButtonBorder(CDC* pDC, CRect& rect, CMFCButton* pButton, UINT uiState, CMFCBaseTabCtrl* pWndTab) override;
    virtual void GetTabFrameColors(const CMFCBaseTabCtrl* pTabWnd, COLORREF& clrDark, COLORREF& clrBlack, COLORREF& clrHighlight,
            COLORREF& clrFace, COLORREF& clrDarkShadow, COLORREF& clrLight, CBrush*& pbrFace, CBrush*& pbrBlack) override;

    // tool bar, menu bar, dock site and status bar drawing. In dark mode these
    // are drawn flat in dark colours, otherwise the Office 2007 drawing is used.
    virtual void OnFillBarBackground(CDC* pDC, CBasePane* pBar, CRect rectClient, CRect rectClip, BOOL bNCArea = FALSE) override;
    virtual void OnDrawBarGripper(CDC* pDC, CRect rectGripper, BOOL bHorz, CBasePane* pBar) override;
    virtual void OnDrawSeparator(CDC* pDC, CBasePane* pBar, CRect rect, BOOL bIsHoriz) override;
    virtual void OnFillButtonInterior(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    virtual void OnDrawButtonBorder(CDC* pDC, CMFCToolBarButton* pButton, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    virtual COLORREF GetToolbarButtonTextColor(CMFCToolBarButton* pButton, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    virtual void OnDrawStatusBarPaneBorder(CDC* pDC, CMFCStatusBar* pBar, CRect rectPane, UINT uiID, UINT nStyle) override;
    virtual void OnDrawStatusBarSizeBox(CDC* pDC, CMFCStatusBar* pStatBar, CRect rectSizeBox) override;
    virtual COLORREF GetStatusBarPaneTextColor(CMFCStatusBar* pStatusBar, CMFCStatusBarPaneInfo* pPane) override;

    // drop down and context menus. In dark mode these are drawn flat in dark
    // colours, otherwise the Office 2007 drawing is used.
    virtual void OnDrawMenuBorder(CDC* pDC, CMFCPopupMenu* pMenu, CRect rect) override;
    virtual void OnHighlightMenuItem(CDC* pDC, CMFCToolBarMenuButton* pButton, CRect rect, COLORREF& clrText) override;
    virtual void OnHighlightRarelyUsedMenuItems(CDC* pDC, CRect rectRarelyUsed) override;
    virtual void OnDrawMenuCheck(CDC* pDC, CMFCToolBarMenuButton* pButton, CRect rect, BOOL bHighlight, BOOL bIsRadio) override;
    virtual void OnDrawMenuItemButton(CDC* pDC, CMFCToolBarMenuButton* pButton, CRect rectButton, BOOL bHighlight, BOOL bDisabled) override;
    virtual void OnDrawMenuScrollButton(CDC* pDC, CRect rect, BOOL bIsScrollDown, BOOL bIsHighlited, BOOL bIsPressed, BOOL bIsDisabled) override;
    virtual void OnDrawMenuResizeBar(CDC* pDC, CRect rect, int nResizeFlags) override;
    virtual void OnDrawShowAllMenuItems(CDC* pDC, CRect rect, CMFCVisualManager::AFX_BUTTON_STATE state) override;
    virtual COLORREF GetMenuItemTextColor(CMFCToolBarMenuButton* pButton, BOOL bHighlighted, BOOL bDisabled) override;
    virtual COLORREF GetHighlightedMenuItemTextColor(CMFCToolBarMenuButton* pButton) override;

    // docking pane captions, their buttons, and floating pane frames
    virtual COLORREF OnDrawPaneCaption(CDC* pDC, CDockablePane* pBar, BOOL bActive, CRect rectCaption, CRect rectButtons) override;
    virtual void OnDrawCaptionButton(CDC* pDC, CMFCCaptionButton* pButton, BOOL bActive, BOOL bHorz, BOOL bMaximized, BOOL bDisabled, int nImageID = -1) override;
    virtual COLORREF OnFillMiniFrameCaption(CDC* pDC, CRect rectCaption, CPaneFrameWnd* pFrameWnd, BOOL bActive) override;
    virtual void OnDrawMiniFrameBorder(CDC* pDC, CPaneFrameWnd* pFrameWnd, CRect rectBorder, CRect rectBorderSize) override;

    // the dividers between docked panes
    virtual void OnDrawPaneDivider(CDC* pDC, CPaneDivider* pSlider, CRect rect, BOOL bAutoHideMode) override;

    // CMFCButton push buttons (drawn with the Windows theme, which is always light)
    virtual BOOL DrawPushButtonWinXP(CDC* pDC, CRect rect, CMFCButton* pButton, UINT uiState) override;

    // the tabs of auto-hidden panes along the frame edges
    virtual void OnFillAutoHideButtonBackground(CDC* pDC, CRect rect, CMFCAutoHideButton* pButton) override;
    virtual void OnDrawAutoHideButtonBorder(CDC* pDC, CRect rectBounds, CRect rectBorderSize, CMFCAutoHideButton* pButton) override;
    virtual COLORREF GetAutoHideButtonTextColor(CMFCAutoHideButton* pButton) override;

    // tooltips (CMFCToolTipCtrl): dark colours in dark mode
    virtual BOOL GetToolTipInfo(CMFCToolTipInfo& params, UINT nType = (UINT)(-1)) override;

private:
    bool IsDarkMenu(CBasePane* pBar) const;
    bool IsDarkMenuButton(CMFCToolBarButton* pButton) const;
    bool IsDarkToolBar(CBasePane* pBar) const;
    bool IsDarkToolBarButton(CMFCToolBarButton* pButton) const;

    CBrush m_brDarkTabFace;
    CBrush m_brDarkTabBorder;
};
