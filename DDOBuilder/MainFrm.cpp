// MainFrm.cpp : implementation of the CMainFrame class
//

#include "stdafx.h"
#include "MainFrm.h"
#include "DarkModeSupport.h"
#include "DDOBuilder.h"
#include "DDOBuilderDoc.h"
#include "DDOBuilderView.h"
#include "CustomDockablePane.h"
#include "CustomMultiPaneFrameWnd.h"
#include "GlobalSupportFunctions.h"
#include "WikiDownloader.h"
#include "WikiItemFileProcessor.h"
#include <HtmlHelp.h>

#include "AutomaticFeatsPane.h"
#include "BonusesPane.h"
#include "BreakdownsPane.h"
#include "BuildsPane.h"
#include "ClassAndFeatPane.h"
#include "ContentPane.h"
#include "DCPane.h"
#include "DestinyPane.h"
#include "DPSPane.h"
#include "EquipmentPane.h"
#include "EnhancementsPane.h"
#include "FavorPane.h"
#include "GrantedFeatsPane.h"
#include "LogPane.h"
#include "NotesPane.h"
#include "ReaperEnhancementsPane.h"
#include "SelfAndPartyBuffsPane.h"
#include "SkillsPane.h"
#include "SpecialFeatsPane.h"
#include "SpellsPane.h"
#include "StancesPane.h"
#include "CItemImageDialog.h"
#include "CWeaponImageDialog.h"
#include "WikiLinkDlg.h"
#include "CFeatImageDialog.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

// CMainFrame

IMPLEMENT_DYNCREATE(CMainFrame, CFrameWndEx)

const int  iMaxUserToolbars = 10;
const UINT uiFirstUserToolBarId = AFX_IDW_CONTROLBAR_FIRST + 40;
const UINT uiLastUserToolBarId = uiFirstUserToolBarId + iMaxUserToolbars - 1;

BEGIN_MESSAGE_MAP(CMainFrame, CFrameWndEx)
    ON_UPDATE_COMMAND_UI_RANGE(IDC_FILIGREE_MENU_IDS_START_HERE, IDC_FILIGREE_MENU_IDS_START_HERE + c_maxFiligreeCount, &CMainFrame::OnUpdateFiligree)
    ON_COMMAND_RANGE(IDC_FILIGREE_MENU_IDS_START_HERE, IDC_FILIGREE_MENU_IDS_START_HERE + c_maxFiligreeCount, &CMainFrame::OnFiligree)
    ON_WM_CREATE()
    ON_WM_SIZE()
    // Global help commands
    ON_COMMAND(ID_HELP_FINDER, &CFrameWndEx::OnHelpFinder)
    ON_COMMAND(ID_HELP, &CMainFrame::OnHelp)
    ON_COMMAND(ID_CONTEXT_HELP, &CMainFrame::OnContextHelp)
    ON_COMMAND(ID_DEFAULT_HELP, &CFrameWndEx::OnHelpFinder)
    ON_COMMAND(ID_VIEW_CUSTOMIZE, &CMainFrame::OnViewCustomize)
    ON_REGISTERED_MESSAGE(AFX_WM_CREATETOOLBAR, &CMainFrame::OnToolbarCreateNew)
    ON_COMMAND_RANGE(ID_VIEW_APPLOOK_WIN_2000, ID_VIEW_APPLOOK_WINDOWS_7, &CMainFrame::OnApplicationLook)
    ON_UPDATE_COMMAND_UI_RANGE(ID_VIEW_APPLOOK_WIN_2000, ID_VIEW_APPLOOK_WINDOWS_7, &CMainFrame::OnUpdateApplicationLook)
    ON_WM_SETTINGCHANGE()
    ON_UPDATE_COMMAND_UI_RANGE(ID_DOCKING_WINDOWS_START, ID_DOCKING_WINDOWS_END, OnUpdateDockPane)
    ON_COMMAND_RANGE(ID_DOCKING_WINDOWS_START, ID_DOCKING_WINDOWS_END, OnDockPane)
    ON_COMMAND(ID_DEVELOPMENT_SHOW0VALUEBREAKDOWNENTRIES, &CMainFrame::OnDevelopmentShow0ValueBreakdowns)
    ON_COMMAND(ID_DEVELOPMENT_RUNWIKIITEMCRAWLER, &CMainFrame::OnDevelopmentRunwWikiItemCrawler)
    ON_COMMAND(ID_DEVELOPMENT_CRAWLSPECIFICWIKILINK, &CMainFrame::OnDevelopmentCrawlSpecificWikiLink)
    ON_COMMAND(ID_DEVELOPMENT_PROCESSWIKIFILES, &CMainFrame::OnDevelopmentProcessWikiFiles)
    ON_COMMAND(ID_DEVELOPMENT_PROCESSSPECIFICWIKIFILE, &CMainFrame::OnDevelopmentProcessSpecificWikiFile)
    ON_COMMAND(ID_DEVELOPMENT_UPDATEITEMIMAGES, &CMainFrame::OnDevelopmentUpdateItemImages)
    ON_COMMAND(ID_DEVELOPMENT_UPDATEWEAPONITEMIMAGES, &CMainFrame::OnDevelopmentUpdateWeaponImages)
    ON_COMMAND(ID_DEVELOPMENT_UPDATEFEATTRANSPARENCY, &CMainFrame::OnDevelopmentUpdateFeatTransparency)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_SHOW0VALUEBREAKDOWNENTRIES, &CMainFrame::OnUpdateDevelopmentShow0ValueBreakdowns)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_RUNWIKIITEMCRAWLER, &CMainFrame::OnUpdateDevelopmentRunwWikiItemCrawler)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_CRAWLSPECIFICWIKILINK, &CMainFrame::OnUpdateDevelopmentCrawlSpecificWikiLink)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_PROCESSWIKIFILES, &CMainFrame::OnUpdateDevelopmentProcessWikiFiles)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_PROCESSSPECIFICWIKIFILE, &CMainFrame::OnUpdateDevelopmentProcessWikiFiles)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_UPDATEITEMIMAGES, &CMainFrame::OnUpdateDevelopmentUpdateItemImages)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_UPDATEWEAPONITEMIMAGES, &CMainFrame::OnUpdateDevelopmentUpdateWeaponImages)
    ON_UPDATE_COMMAND_UI(ID_DEVELOPMENT_UPDATEFEATTRANSPARENCY, &CMainFrame::OnUpdateDevelopmentUpdateFeatTransparency)
    ON_COMMAND(ID_EDIT_IGNORELIST_ACTIVE, &CMainFrame::OnEditIgnorelistActive)
    ON_UPDATE_COMMAND_UI(ID_EDIT_IGNORELIST_ACTIVE, &CMainFrame::OnUpdateEditIgnorelistActive)
    ON_COMMAND(ID_VIEW_RESETSCREENLAYOUT, OnResetScreenLayout)
    ON_REGISTERED_MESSAGE(UWM_STARTPROGRESS, OnStartProgress)
    ON_REGISTERED_MESSAGE(UWM_SETPROGRESS, OnSetProgress)
    ON_REGISTERED_MESSAGE(UWM_ENDPROGRESS, OnEndProgress)
    ON_REGISTERED_MESSAGE(UWM_LOAD_COMPLETE, OnLoadComplete)
    ON_REGISTERED_MESSAGE(UWM_LOG_MESSAGE, OnLogMessage)
    ON_WM_MENUSELECT()
    ON_UPDATE_COMMAND_UI(ID_SETTINGS_ALLOWDPISCALING, &CMainFrame::OnUpdateEnableDPIScaling)
    ON_COMMAND(ID_SETTINGS_ALLOWDPISCALING, &CMainFrame::OnEnableDPIScaling)
END_MESSAGE_MAP()

static UINT indicators[] =
{
    ID_SEPARATOR,           // status line indicator
    ID_INDICATOR_CAPS,
    ID_INDICATOR_NUM,
    ID_INDICATOR_SCRL,
};

// CMainFrame construction/destruction

CMainFrame::CMainFrame() :
    m_bLoadComplete(false),
    m_bWikiProcessing(false),
    m_bLogAutoShown(false),
    m_bInContextHelp(false)
{
    CopyDefaultIniToDDOBuilderIni();
    theApp.m_nAppLook = theApp.GetInt(
            _T("ApplicationLook"),
            ID_VIEW_APPLOOK_OFF_2007_BLUE);
    // installed here so it is in place before the main view and its controls
    // are created (that happens inside CFrameWndEx::OnCreate)
    InstallDarkModeSupport();
}

CMainFrame::~CMainFrame()
{
    RemoveDarkModeSupport();
    for (size_t x = 0; x < m_dockablePanes.size(); x++)
    {
        delete m_dockablePanes[x];
    }
    m_dockablePanes.clear();
}

int CMainFrame::OnCreate(LPCREATESTRUCT lpCreateStruct)
{
    if (CFrameWndEx::OnCreate(lpCreateStruct) == -1)
        return -1;

    AfxGetApp()->m_pMainWnd = this;

    BOOL bNameValid;
    // set the visual manager and style based on persisted value
    OnApplicationLook(theApp.m_nAppLook);

    if (!m_wndMenuBar.Create(this))
    {
        TRACE0("Failed to create menu bar\n");
        return -1;      // fail to create
    }

    m_wndMenuBar.SetPaneStyle(m_wndMenuBar.GetPaneStyle() | CBRS_SIZE_DYNAMIC | CBRS_TOOLTIPS | CBRS_FLYBY);

    // prevent the menu bar from taking the focus on activation
    CMFCPopupMenu::SetForceMenuFocus(FALSE);

    if (!m_wndToolBar.CreateEx(this, TBSTYLE_FLAT, WS_CHILD | WS_VISIBLE | CBRS_TOP | CBRS_GRIPPER | CBRS_TOOLTIPS | CBRS_FLYBY | CBRS_SIZE_DYNAMIC) ||
        !m_wndToolBar.LoadToolBar(theApp.m_bHiColorIcons ? IDR_MAINFRAME_256 : IDR_MAINFRAME))
    {
        TRACE0("Failed to create tool bar\n");
        return -1;      // fail to create
    }

    CString strToolBarName;
    bNameValid = strToolBarName.LoadString(IDS_TOOLBAR_STANDARD);
    ASSERT(bNameValid);
    m_wndToolBar.SetWindowText(strToolBarName);

    CString strCustomize;
    bNameValid = strCustomize.LoadString(IDS_TOOLBAR_CUSTOMIZE);
    ASSERT(bNameValid);
    m_wndToolBar.EnableCustomizeButton(TRUE, ID_VIEW_CUSTOMIZE, strCustomize);

    // Allow user-defined tool bars operations:
    InitUserToolbars(NULL, uiFirstUserToolBarId, uiLastUserToolBarId);

    if (!m_wndStatusBar.Create(this))
    {
        TRACE0("Failed to create status bar\n");
        return -1;      // fail to create
    }
    m_wndStatusBar.SetIndicators(indicators, sizeof(indicators)/sizeof(UINT));

    // TODO: Delete these five lines if you don't want the tool bar and menu bar to be dockable
    m_wndMenuBar.EnableDocking(CBRS_ALIGN_ANY);
    m_wndToolBar.EnableDocking(CBRS_ALIGN_ANY);
    EnableDocking(CBRS_ALIGN_ANY);
    DockPane(&m_wndMenuBar);
    DockPane(&m_wndToolBar);

    // enable Visual Studio 2005 style docking window behavior
    CDockingManager::SetDockingMode(DT_SMART);
    // enable Visual Studio 2005 style docking window auto-hide behavior
    EnableAutoHidePanes(CBRS_ALIGN_ANY);

    // Navigation pane will be created at left, so temporary disable docking at the left side:
    EnableDocking(CBRS_ALIGN_TOP | CBRS_ALIGN_BOTTOM | CBRS_ALIGN_RIGHT);

    // Outlook bar is created and docking on the left side should be allowed.
    EnableDocking(CBRS_ALIGN_LEFT);
    EnableAutoHidePanes(CBRS_ALIGN_RIGHT);

    // create docking windows
    if (!CreateDockingWindows())
    {
        TRACE0("Failed to create docking windows\n");
        return -1;
    }

    // Enable tool bar and docking window menu replacement
    EnablePaneMenu(TRUE, ID_VIEW_CUSTOMIZE, strCustomize, ID_VIEW_TOOLBAR);

    // enable quick (Alt+drag) tool bar customization
    CMFCToolBar::EnableQuickCustomization();

    if (CMFCToolBar::GetUserImages() == NULL)
    {
        // load user-defined tool bar toolbarImages
        if (m_UserImages.Load(_T(".\\UserImages.bmp")))
        {
            CMFCToolBar::SetUserImages(&m_UserImages);
        }
    }
    CMFCPopupMenu::SetSendMenuSelectMsg(TRUE);
    return 0;
}

void CMainFrame::OnSize(UINT nType, int cx, int cy)
{
    CFrameWndEx::OnSize(nType, cx, cy);
    // re-position progress control if it exists
    if (IsWindow(m_ctlProgress.GetSafeHwnd()))
    {
        CRect wndRect;
        m_ctlProgress.GetWindowRect(&wndRect);
        m_wndStatusBar.ScreenToClient(&wndRect);
        CRect rc;
        m_wndStatusBar.GetItemRect(0, &rc);
        rc.left += wndRect.left;
        m_ctlProgress.MoveWindow(rc, TRUE);
    }
}

BOOL CMainFrame::PreCreateWindow(CREATESTRUCT& cs)
{
    if( !CFrameWndEx::PreCreateWindow(cs) )
        return FALSE;
    // TODO: Modify the Window class or styles here by modifying
    //  the CREATESTRUCT cs

    cs.style = WS_OVERLAPPED | WS_CAPTION | FWS_ADDTOTITLE
         | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_MAXIMIZE | WS_SYSMENU;

    return TRUE;
}

BOOL CMainFrame::CreateDockingWindows()
{
    // create the floating views
    CCustomDockablePane* pLogPane = CreateDockablePane(
            "Log",
            GetActiveDocument(),
            RUNTIME_CLASS(CLogPane),
            ID_DOCK_LOG);
    pLogPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    // has to be created before builds bane for correct operation
    // on build switch/load
    CCustomDockablePane* pBreakdownsPane = CreateDockablePane(
            "Breakdowns",
            GetActiveDocument(),
            RUNTIME_CLASS(CBreakdownsPane),
            ID_DOCK_BREAKDOWNS);
    pBreakdownsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pStancesPane = CreateDockablePane(
            "Stances",
            GetActiveDocument(),
            RUNTIME_CLASS(CStancesPane),
            ID_DOCK_STANCES);
    pStancesPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pClassAndLevel = CreateDockablePane(
            "Class and Levels",
            GetActiveDocument(),
            RUNTIME_CLASS(CClassAndFeatPane),
            ID_DOCK_CLASSFEATS);
    pClassAndLevel->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pSkills = CreateDockablePane(
            "Skills",
            GetActiveDocument(),
            RUNTIME_CLASS(CSkillsPane),
            ID_DOCK_SKILLS);
    pSkills->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pSpecialFeats = CreateDockablePane(
            "Past Lives and Special Feats",
            GetActiveDocument(),
            RUNTIME_CLASS(CSpecialFeatPane),
            ID_DOCK_SPECIALFEATS);
    pSpecialFeats->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pEnhancementsPane = CreateDockablePane(
            "Enhancements",
            GetActiveDocument(),
            RUNTIME_CLASS(CEnhancementsPane),
            ID_DOCK_ENHANCEMENTS);
    pEnhancementsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pDestinyPane = CreateDockablePane(
            "Epic Destinies",
            GetActiveDocument(),
            RUNTIME_CLASS(CDestinyPane),
            ID_DOCK_DESTINY);
    pDestinyPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pAutomaticFeatsPane = CreateDockablePane(
            "Automatic Feats",
            GetActiveDocument(),
            RUNTIME_CLASS(CAutomaticFeatsPane),
            ID_DOCK_AUTOMATICFEATS);
    pAutomaticFeatsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pGrantedFeatsPane = CreateDockablePane(
            "Granted Feats",
            GetActiveDocument(),
            RUNTIME_CLASS(CGrantedFeatsPane),
            ID_DOCK_GRANTEDFEATS);
    pGrantedFeatsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pReaperEnhancementsPane = CreateDockablePane(
            "Reaper Enhancements",
            GetActiveDocument(),
            RUNTIME_CLASS(CReaperEnhancementsPane),
            ID_DOCK_REAPERENHANCEMENTS);
    pReaperEnhancementsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pDCsPane = CreateDockablePane(
            "DCs",
            GetActiveDocument(),
            RUNTIME_CLASS(CDCPane),
            ID_DOCK_DCS);
    pDCsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pEquipmentPane = CreateDockablePane(
            "Gear and Filigrees",
            GetActiveDocument(),
            RUNTIME_CLASS(CEquipmentPane),
            ID_DOCK_EQUIPMENT);
    pEquipmentPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pSpellsPane = CreateDockablePane(
            "Spells and SLAs",
            GetActiveDocument(),
            RUNTIME_CLASS(CSpellsPane),
            ID_DOCK_SPELLS);
    pSpellsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pFavorPane = CreateDockablePane(
            "Quests and Favor",
            GetActiveDocument(),
            RUNTIME_CLASS(CFavorPane),
            ID_DOCK_FAVOR);
    pFavorPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pNotesPane = CreateDockablePane(
            "Notes",
            GetActiveDocument(),
            RUNTIME_CLASS(CNotesPane),
            ID_DOCK_NOTES);
    pNotesPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pSelfAndPartyBuffsPane = CreateDockablePane(
            "Self and Party Buffs",
            GetActiveDocument(),
            RUNTIME_CLASS(CSelfAndPartyBuffsPane),
            ID_DOCK_SELFANDPARTYBUFFS);
    pSelfAndPartyBuffsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pDPSPane = CreateDockablePane(
            "DPS",
            GetActiveDocument(),
            RUNTIME_CLASS(CDPSPane),
            ID_DOCK_DPS);
    pDPSPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pContentPane = CreateDockablePane(
            "Content I Own",
            GetActiveDocument(),
            RUNTIME_CLASS(CContentPane),
            ID_DOCK_CONTENT);
    pContentPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    CCustomDockablePane* pBonusesPane = CreateDockablePane(
            "Bonuses",
            GetActiveDocument(),
            RUNTIME_CLASS(CBonusesPane),
            ID_DOCK_BONUSES);
    pBonusesPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    // Builds pane must be created last, so that panes are initialised
    // correctly in order after a file load event
    CCustomDockablePane* pBuildsPane = CreateDockablePane(
            "Builds",
            GetActiveDocument(),
            RUNTIME_CLASS(CBuildsPane),
            ID_DOCK_BUILDS);
    pBuildsPane->SetDocumentAndCharacter(GetActiveDocument(), NULL);

    return TRUE;
}

// CMainFrame message handlers

void CMainFrame::OnViewCustomize()
{
    CMFCToolBarsCustomizeDialog* pDlgCust = new CMFCToolBarsCustomizeDialog(this, TRUE /* scan menus */);
    pDlgCust->EnableUserDefinedToolbars();
    pDlgCust->Create();
}

LRESULT CMainFrame::OnToolbarCreateNew(WPARAM wp,LPARAM lp)
{
    LRESULT lres = CFrameWndEx::OnToolbarCreateNew(wp,lp);
    if (lres == 0)
    {
        return 0;
    }

    CMFCToolBar* pUserToolbar = (CMFCToolBar*)lres;
    ASSERT_VALID(pUserToolbar);

    BOOL bNameValid;
    CString strCustomize;
    bNameValid = strCustomize.LoadString(IDS_TOOLBAR_CUSTOMIZE);
    ASSERT(bNameValid);

    pUserToolbar->EnableCustomizeButton(TRUE, ID_VIEW_CUSTOMIZE, strCustomize);
    return lres;
}

void CMainFrame::OnApplicationLook(UINT id)
{
    CWaitCursor wait;
    BOOL bDark = FALSE;

    theApp.m_nAppLook = id;

    switch (theApp.m_nAppLook)
    {
    case ID_VIEW_APPLOOK_WIN_2000:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManager));
        break;

    case ID_VIEW_APPLOOK_OFF_XP:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerOfficeXP));
        break;

    case ID_VIEW_APPLOOK_WIN_XP:
        CMFCVisualManagerWindows::m_b3DTabsXPTheme = TRUE;
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerWindows));
        break;

    case ID_VIEW_APPLOOK_OFF_2003:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerOffice2003));
        CDockingManager::SetDockingMode(DT_SMART);
        break;

    case ID_VIEW_APPLOOK_VS_2005:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerVS2005));
        CDockingManager::SetDockingMode(DT_SMART);
        break;

    case ID_VIEW_APPLOOK_VS_2008:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerVS2008));
        CDockingManager::SetDockingMode(DT_SMART);
        break;

    case ID_VIEW_APPLOOK_WINDOWS_7:
        CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerWindows7));
        CDockingManager::SetDockingMode(DT_SMART);
        break;

    default:
        {
            switch (theApp.m_nAppLook)
            {
            case ID_VIEW_APPLOOK_OFF_2007_BLUE:
                CMFCVisualManagerOffice2007::SetStyle(CMFCVisualManagerOffice2007::Office2007_LunaBlue);
                break;

            case ID_VIEW_APPLOOK_OFF_2007_BLACK:
                CMFCVisualManagerOffice2007::SetStyle(CMFCVisualManagerOffice2007::Office2007_ObsidianBlack);
                bDark = TRUE;
                break;

            case ID_VIEW_APPLOOK_OFF_2007_SILVER:
                CMFCVisualManagerOffice2007::SetStyle(CMFCVisualManagerOffice2007::Office2007_Silver);
                break;

            case ID_VIEW_APPLOOK_OFF_2007_AQUA:
                CMFCVisualManagerOffice2007::SetStyle(CMFCVisualManagerOffice2007::Office2007_Aqua);
                break;
            }

            CMFCVisualManager::SetDefaultManager(RUNTIME_CLASS(CMFCVisualManagerOffice2007DarkMode));
            CDockingManager::SetDockingMode(DT_SMART);
            if (bDark == TRUE)
            {
                CMFCVisualManager* pVisMan = CMFCVisualManager::GetInstance();
                CMFCVisualManagerOffice2007DarkMode* pDarkVisMan = dynamic_cast<CMFCVisualManagerOffice2007DarkMode*>(pVisMan);
                pDarkVisMan->UpdateColours();
            }
        }
    }
    // dark or light title bar to match the selected look. This is done for every
    // look so that leaving the dark style returns the title bar to normal.
    HWND hWnd = GetSafeHwnd();
    if (hWnd != NULL)
    {
        ApplyThemeToTitleBar(hWnd, bDark);
    }
    // MFC's black arrow glyphs (sub menu, drop down and customize arrows) are
    // drawn light on the dark menus and bars; -1 restores the standard black
    CMenuImages::SetColor(CMenuImages::ImageBlack, bDark ? RGB(220, 220, 220) : (COLORREF)-1);
    // native Windows menus (system menu, edit box right click menu)
    ApplyThemeToNativeMenus(bDark != FALSE);
    // hyperlink controls
    ApplyThemeToLinkColours(bDark != FALSE);
    // notify every window that the theme has changed: the main view, docked and
    // tabbed panes and all their child controls are descendants of the frame
    if (hWnd != NULL)
    {
        NotifyWindowTreeOfThemeChange(hWnd, bDark);
        // floating panes and modeless dialogs are separate top level windows
        NotifyOwnedWindowsOfThemeChange(hWnd, bDark);
    }

    theApp.WriteInt(_T("ApplicationLook"), theApp.m_nAppLook);
}

void CMainFrame::OnUpdateApplicationLook(CCmdUI* pCmdUI)
{
    pCmdUI->SetRadio(theApp.m_nAppLook == pCmdUI->m_nID);
}

BOOL CMainFrame::LoadFrame(UINT nIDResource, DWORD dwDefaultStyle, CWnd* pParentWnd, CCreateContext* pContext) 
{
    // base class does the real work
    if (!CFrameWndEx::LoadFrame(nIDResource, dwDefaultStyle, pParentWnd, pContext))
    {
        return FALSE;
    }
    // floating panes from the saved layout need to show their icons too
    CCustomMultiPaneFrameWnd::UpgradeLoadedFloatingFrames();

    // enable customization button for all user tool bars
    BOOL bNameValid;
    CString strCustomize;
    bNameValid = strCustomize.LoadString(IDS_TOOLBAR_CUSTOMIZE);
    ASSERT(bNameValid);

    for (int i = 0; i < iMaxUserToolbars; i ++)
    {
        CMFCToolBar* pUserToolbar = GetUserToolBarByIndex(i);
        if (pUserToolbar != NULL)
        {
            pUserToolbar->EnableCustomizeButton(TRUE, ID_VIEW_CUSTOMIZE, strCustomize);
        }
    }

    // ensure log window is visible during the data load. If the loaded state
    // had it hidden, remember that so it can be hidden again once the load
    // has completed (see OnLoadComplete)
    int logIndex = ID_DOCK_LOG - ID_DOCKING_WINDOWS_START;
    CCustomDockablePane* pLogPane = m_dockablePanes[logIndex];
    m_bLogAutoShown = (pLogPane->GetRecentVisibleState() == FALSE)
            && (pLogPane->IsVisible() == FALSE);
    pLogPane->ShowPane(TRUE, FALSE, TRUE);

    return TRUE;
}

void CMainFrame::OnSettingChange(UINT uFlags, LPCTSTR lpszSection)
{
    CFrameWndEx::OnSettingChange(uFlags, lpszSection);
    // do the same for all docked windows also
    for (size_t i = 0; i < m_dockablePanes.size(); ++i)
    {
        //CView* pView = m_dockablePanes[i]->GetView();
        //pView->SendMessage(WM_SETTINGCHANGE, uFlags, lpszSection);
    }
}

void CMainFrame::NewDocument(CDDOBuilderDoc* pDoc)
{
    // make sure all the windows know who is the active document
    // there is always a document as this is an SDI application
    POSITION pos = pDoc->GetFirstViewPosition();
    while (pos != NULL)
    {
        CView* pView = pDoc->GetNextView(pos);
        if (pView != NULL)
        {
            pView->SendMessage(UWM_NEW_DOCUMENT, (WPARAM)pDoc, (LPARAM)pDoc->GetCharacter());
        }
    }
}

CCustomDockablePane* CMainFrame::CreateDockablePane(
        const char* paneTitle, 
        CDocument* doc, 
        CRuntimeClass* runtimeClass,
        UINT viewID)
{
    CCreateContext createContext;
    createContext.m_pCurrentDoc = doc;
    createContext.m_pNewViewClass = runtimeClass;

    CCustomDockablePane* pane = new CCustomDockablePane(viewID);
    // Assorted functionality is applied to all panes
    m_dockablePanes.push_back(pane);

    pane->Create(
            _T(paneTitle),
            this,
            CRect(0,0,400,400),
            TRUE,
            viewID,
            WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN | CBRS_BOTTOM | CBRS_FLOAT_MULTI, 
            32UL,
            15UL,
            &createContext);
    pane->EnableDocking(CBRS_ALIGN_ANY);
    DockPane(pane);

    return pane;
}

CLogPane& CMainFrame::GetLog()
{
    CView* pView = m_dockablePanes[0]->GetView();
    CLogPane* pLogPane = dynamic_cast<CLogPane*>(pView);
    return *pLogPane;
}

//---------------------------------------------------------------------------
// Context sensitive help
//
// MFC on its own shows the main window topic for F1 wherever the focus is,
// and for a context help click it uses the first window in the clicked
// window's parent chain that answers WM_HELPHITTEST. That gives the wrong
// topic for a pane's caption or tab (non-client hit codes), for the dialogs
// embedded in some panes (their own unmapped dialog ids) and for the main
// view (the main window topic). These map a window to the help topic of the
// pane (or main view) it is part of instead.

DWORD CMainFrame::HelpContextForWnd(
        CWnd* pWnd,
        CPoint ptScreen,
        bool bUsePoint) const
{
    DWORD dwContext = 0;
    CCustomDockablePane* pPane = dynamic_cast<CCustomDockablePane*>(pWnd);
    CBaseTabbedPane* pTabbedPane = dynamic_cast<CBaseTabbedPane*>(pWnd);
    CPaneFrameWnd* pFloatingFrame = dynamic_cast<CPaneFrameWnd*>(pWnd);
    if (pPane != NULL)
    {
        dwContext = pPane->HelpContextId();
    }
    else if (pTabbedPane != NULL)
    {
        // a group of tabbed panes, use the tab clicked on, else the active tab
        CMFCBaseTabCtrl* pTabWnd = pTabbedPane->GetUnderlyingWindow();
        if (pTabWnd != NULL && pTabWnd->GetSafeHwnd() != NULL)
        {
            int iTab = -1;
            if (bUsePoint)
            {
                CPoint ptTab(ptScreen);
                pTabWnd->ScreenToClient(&ptTab);
                iTab = pTabWnd->GetTabFromPoint(ptTab);
            }
            if (iTab < 0)
            {
                iTab = pTabWnd->GetActiveTab();
            }
            if (iTab >= 0)
            {
                dwContext = HelpContextForWnd(pTabWnd->GetTabWnd(iTab), ptScreen, false);
            }
        }
    }
    else if (pFloatingFrame != NULL)
    {
        // a floating frame (its caption), use the pane it holds
        dwContext = HelpContextForWnd(pFloatingFrame->GetFirstVisiblePane(), ptScreen, false);
    }
    else if (dynamic_cast<CDDOBuilderView*>(pWnd) != NULL)
    {
        dwContext = HID_BASE_COMMAND + CDDOBuilderView::IDD;   // HIDD2_DDOBUILDER_FORM
    }
    return dwContext;
}

DWORD CMainFrame::HelpContextFromWindow(
        HWND hWnd,
        CPoint ptScreen,
        bool bUsePoint) const
{
    DWORD dwContext = 0;
    while (dwContext == 0 && hWnd != NULL && hWnd != m_hWnd)
    {
        dwContext = HelpContextForWnd(CWnd::FromHandlePermanent(hWnd), ptScreen, bUsePoint);
        if ((::GetWindowLong(hWnd, GWL_STYLE) & WS_CHILD) == 0)
        {
            // stop at a top level window (a floating frame or a dialog), don't
            // follow it to its owner so dialogs keep their own help
            break;
        }
        hWnd = ::GetParent(hWnd);
    }
    return dwContext;
}

void CMainFrame::OnHelp()
{
    // F1: show the topic for the pane (or main view) that has the focus
    HWND hWndFocus = ::GetFocus();
    if (hWndFocus != NULL && ::GetAncestor(hWndFocus, GA_ROOTOWNER) != m_hWnd)
    {
        // The focus is in a window that is not ours, normally the HTML help
        // viewer. One F1 press can deliver ID_HELP a second time after the
        // help viewer has opened and taken the focus; showing help then would
        // replace the pane's topic with the main window topic.
        return;
    }
    DWORD dwContext = 0;
    if (m_dwPromptContext == 0 && !IsTracking())
    {
        dwContext = HelpContextFromWindow(hWndFocus, CPoint(0, 0), false);
    }
    if (dwContext != 0)
    {
        AfxGetApp()->WinHelpInternal(dwContext);
    }
    else
    {
        CFrameWndEx::OnHelp();
    }
}

void CMainFrame::OnContextHelp()
{
    // the context help mode loop runs inside this call (MFC posts
    // ID_CONTEXT_HELP to itself on the first call and runs it on the second)
    m_bInContextHelp = true;
    CFrameWndEx::OnContextHelp();
    m_bInContextHelp = false;
}

void CMainFrame::HtmlHelp(DWORD_PTR dwData, UINT nCmd)
{
    // A context help click shows the topic of the pane (or main view) under
    // the click. Command ids (menu items, toolbar buttons and the panes' own
    // answers) are already correct and are left alone.
    CPoint ptScreen;
    ::GetCursorPos(&ptScreen);
    HWND hWndHit = ::WindowFromPoint(ptScreen);
    // MFC answers a click on a tab group's tab strip with an id from its tool
    // hit test, which is in the command range but is not a help topic
    CWnd* pHit = CWnd::FromHandlePermanent(hWndHit);
    const bool bOnTabStrip = dynamic_cast<CMFCBaseTabCtrl*>(pHit) != NULL
            && dynamic_cast<CBaseTabbedPane*>(pHit->GetParent()) != NULL;
    if (m_bInContextHelp
            && (dwData < HID_BASE_COMMAND || dwData >= HID_BASE_RESOURCE || bOnTabStrip))
    {
        DWORD dwContext = HelpContextFromWindow(hWndHit, ptScreen, true);
        if (dwContext != 0)
        {
            dwData = dwContext;
            nCmd = HH_HELP_CONTEXT;
        }
    }
    CFrameWndEx::HtmlHelp(dwData, nCmd);
}

BOOL CMainFrame::OnCmdMsg(
        UINT nID,
        int nCode,
        void* pExtra,
        AFX_CMDHANDLERINFO* pHandlerInfo)
{
    BOOL bReturn = FALSE;

    // offer the message to any views for the active open document
    POSITION pos = AfxGetApp()->m_pDocManager->GetFirstDocTemplatePosition();
    CDocTemplate* pTemplate = AfxGetApp()->m_pDocManager->GetNextDocTemplate(pos);
    pos = pTemplate->GetFirstDocPosition();
    CDocument* pDoc = pTemplate->GetNextDoc(pos);

    if (pDoc != NULL)
    {
        pos = pDoc->GetFirstViewPosition();
        while (pos != NULL && bReturn == FALSE)
        {
            CView* pView = pDoc->GetNextView(pos);
            if (pView != NULL)
            {
                bReturn = pView->OnCmdMsg(nID, nCode, pExtra, pHandlerInfo);
            }
        }
    }

    // try to handle the message ourselves
    if (FALSE == bReturn)
    {
        bReturn = CFrameWndEx::OnCmdMsg(nID, nCode, pExtra, pHandlerInfo);
    }

    return bReturn;
}

void CMainFrame::OnUpdateDockPane(CCmdUI* pCmdUI)
{
    CCustomDockablePane* pPane = GetPane(pCmdUI->m_nID);
    pCmdUI->SetCheck(pPane->IsVisible());
    pCmdUI->Enable(TRUE);           // always enabled
}

void CMainFrame::OnDockPane(UINT nID)
{
    CCustomDockablePane* pPane = GetPane(nID);
    pPane->ShowPane(!pPane->IsVisible(), FALSE, TRUE);
}

// Returns a new 32bpp premultiplied alpha DIB section copy of hSource. If the
// source already has an alpha channel that is used, else every pixel of colour
// clrTransparent becomes fully transparent and all others fully opaque.
// The menu image collection is drawn with AlphaBlend once it is 32bpp, which
// makes MFC ignore its transparent colour (which CMFCToolBar resets to
// clrBtnFace on every draw, so it cannot be used for our RGB(192,192,192) key).
static HBITMAP CreateMenuImage32(HBITMAP hSource, COLORREF clrTransparent)
{
    BITMAP bm;
    if (hSource == NULL || ::GetObject(hSource, sizeof(bm), &bm) == 0)
    {
        return NULL;
    }
    const int width = bm.bmWidth;
    const int height = abs(bm.bmHeight);

    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = height;    // bottom up, as MFC uses
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = NULL;
    HBITMAP hResult = ::CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &pBits, NULL, 0);
    if (hResult == NULL || pBits == NULL)
    {
        return NULL;
    }
    HDC hdc = ::GetDC(NULL);
    int lines = ::GetDIBits(hdc, hSource, 0, height, pBits, &bmi, DIB_RGB_COLORS);
    ::ReleaseDC(NULL, hdc);
    if (lines != height)
    {
        ::DeleteObject(hResult);
        return NULL;
    }

    BYTE* pPixel = static_cast<BYTE*>(pBits);   // BGRA
    const size_t pixelCount = static_cast<size_t>(width) * height;
    bool bHasAlpha = false;
    if (bm.bmBitsPixel == 32)
    {
        for (size_t i = 0; i < pixelCount && !bHasAlpha; ++i)
        {
            bHasAlpha = (pPixel[i * 4 + 3] != 0);
        }
    }
    for (size_t i = 0; i < pixelCount; ++i, pPixel += 4)
    {
        if (bHasAlpha)
        {
            // premultiply, as required by AlphaBlend
            const BYTE alpha = pPixel[3];
            pPixel[0] = static_cast<BYTE>(pPixel[0] * alpha / 255);
            pPixel[1] = static_cast<BYTE>(pPixel[1] * alpha / 255);
            pPixel[2] = static_cast<BYTE>(pPixel[2] * alpha / 255);
        }
        else if (clrTransparent != (COLORREF)-1
                && pPixel[0] == GetBValue(clrTransparent)
                && pPixel[1] == GetGValue(clrTransparent)
                && pPixel[2] == GetRValue(clrTransparent))
        {
            pPixel[0] = pPixel[1] = pPixel[2] = pPixel[3] = 0;
        }
        else
        {
            pPixel[3] = 255;
        }
    }
    return hResult;
}

// Adds a 32bpp copy of hSource to the menu images, returns its index or -1
static int AddMenuImage32(
        CMFCToolBarImages* pImages,
        HBITMAP hSource,
        COLORREF clrTransparent)
{
    int index = -1;
    HBITMAP hImage = CreateMenuImage32(hSource, clrTransparent);
    if (hImage != NULL)
    {
        // when the images are scaled and the bitmap is not already the scaled
        // height, AddImage resizes it and deletes the bitmap it is given
        BITMAP bm;
        ::GetObject(hImage, sizeof(bm), &bm);
        const bool bDeletedByAddImage = (pImages->IsScaled() != FALSE)
                && (bm.bmHeight != pImages->GetImageSize().cy);
        index = pImages->AddImage(hImage, TRUE);
        if (!bDeletedByAddImage)
        {
            ::DeleteObject(hImage);
        }
    }
    return index;
}

void CMainFrame::AddSmallClassImageMenuIcons()
{
    // make sure the images in the tool bar match the lookups for the menus
    // as we add the class images dynamically later, we end up replacing the tool bar
    // menu commands images as they use the same index otherwise
    // All images are added as 32bpp alpha images so that the RGB(192,192,192)
    // background of Toolbar256.bmp is drawn transparent in the menus.
    CMFCToolBarImages* toolbarImages = CMFCToolBar::GetMenuImages();
    {
        CBitmap bitmap;
        bitmap.LoadBitmap(IDR_MAINFRAME_256);
        AddMenuImage32(toolbarImages, (HBITMAP)bitmap, RGB(192, 192, 192));
    }

    // add all the class images to the available tool bar toolbarImages
    // so they show correctly in drop menus
    const std::list<Class>& classes = Classes();
    // load all the small images for each class
    CCommandManager* commandManager = GetCmdMgr(); 
    const CSize menuimgsize = CMFCToolBar::GetMenuImageSize(); 
    ASSERT(menuimgsize.cx == 16 && menuimgsize.cy == 15);

    std::list<Class>::const_iterator it = classes.begin();
    UINT classCommandId = ID_CLASS_PROMPT1;
    while (it != classes.end())
    {
        int classImageIndex = commandManager->GetCmdImage(classCommandId, FALSE);
        ASSERT(classImageIndex == -1); // should not exist
        CImage classImage;
        HRESULT result = LoadImageFile(
                "DataFiles\\ClassImages\\",
                (*it).SmallIcon(),
                &classImage,
                menuimgsize);
        if (result == S_OK)
        {
            // class icons have no transparent areas, so no colour key
            classImageIndex = AddMenuImage32(
                    toolbarImages,
                    (HBITMAP)classImage,
                    (COLORREF)-1);
            if (classImageIndex >= 0)
            {
                commandManager->SetCmdImage(classCommandId, classImageIndex, FALSE);
            }
        }
        ++classCommandId;
        ++it;
    }
}

CCustomDockablePane* CMainFrame::GetPane(UINT nID)
{
    CRuntimeClass* pRTC = NULL;
    switch (nID)
    {
        case ID_DOCK_LOG:               pRTC = RUNTIME_CLASS(CLogPane); break;
        case ID_DOCK_BREAKDOWNS:        pRTC = RUNTIME_CLASS(CBreakdownsPane); break;
        case ID_DOCK_STANCES:           pRTC = RUNTIME_CLASS(CStancesPane); break;
        case ID_DOCK_BUILDS:            pRTC = RUNTIME_CLASS(CBuildsPane); break;
        case ID_DOCK_CLASSFEATS:        pRTC = RUNTIME_CLASS(CClassAndFeatPane); break;
        case ID_DOCK_SKILLS:            pRTC = RUNTIME_CLASS(CSkillsPane); break;
        case ID_DOCK_SPECIALFEATS:      pRTC = RUNTIME_CLASS(CSpecialFeatPane); break;
        case ID_DOCK_ENHANCEMENTS:      pRTC = RUNTIME_CLASS(CEnhancementsPane); break;
        case ID_DOCK_DESTINY:           pRTC = RUNTIME_CLASS(CDestinyPane); break;
        case ID_DOCK_AUTOMATICFEATS:    pRTC = RUNTIME_CLASS(CAutomaticFeatsPane); break;
        case ID_DOCK_GRANTEDFEATS:      pRTC = RUNTIME_CLASS(CGrantedFeatsPane); break;
        case ID_DOCK_REAPERENHANCEMENTS:pRTC = RUNTIME_CLASS(CReaperEnhancementsPane); break;
        case ID_DOCK_DCS:               pRTC = RUNTIME_CLASS(CDCPane); break;
        case ID_DOCK_EQUIPMENT:         pRTC = RUNTIME_CLASS(CEquipmentPane); break;
        case ID_DOCK_SPELLS:            pRTC = RUNTIME_CLASS(CSpellsPane); break;
        case ID_DOCK_FAVOR:             pRTC = RUNTIME_CLASS(CFavorPane); break;
        case ID_DOCK_NOTES:             pRTC = RUNTIME_CLASS(CNotesPane); break;
        case ID_DOCK_SELFANDPARTYBUFFS: pRTC = RUNTIME_CLASS(CSelfAndPartyBuffsPane); break;
        case ID_DOCK_DPS:               pRTC = RUNTIME_CLASS(CDPSPane); break;
        case ID_DOCK_CONTENT:           pRTC = RUNTIME_CLASS(CContentPane); break;
        case ID_DOCK_BONUSES:           pRTC = RUNTIME_CLASS(CBonusesPane); break;
        case ID_DOCK_UNUSED20:          break;
    }
    CCustomDockablePane* pPane = NULL;
    for (size_t i = 0; i < m_dockablePanes.size(); ++i)
    {
        const CRuntimeClass* pPaneRTC = m_dockablePanes[i]->GetView()->GetRuntimeClass();
        if (strcmp(pPaneRTC->m_lpszClassName, pRTC->m_lpszClassName) == 0)
        {
            pPane = m_dockablePanes[i];
            break;
        }
    }
    return pPane;
}

void CMainFrame::CopyDefaultIniToDDOBuilderIni()
{
    // before any settings are read from the ini file, we need to check to see if it
    // exists or not. If it does not exist, we copy the "Default.ini" file as
    // the ini file to be used. This allows new and existing users to get good
    // default settings on startup (new users get the defaults, old users get
    // their previous settings)
    char fullPath[MAX_PATH];
    ::GetModuleFileName(
            NULL,
            fullPath,
            MAX_PATH);

    char drive[_MAX_DRIVE];
    char folder[_MAX_PATH];
    _splitpath_s(fullPath,
            drive, _MAX_DRIVE,
            folder, _MAX_PATH,
            NULL, 0,        // filename
            NULL, 0);       // extension

    char path[_MAX_PATH];
    _makepath_s(path, _MAX_PATH, drive, folder, NULL, NULL);
    std::string filename = path;
    filename += "DDOBuilder.ini";
    bool exists = false;
    WIN32_FIND_DATA findFileData1;
    HANDLE hFind = FindFirstFile(filename.c_str(), &findFileData1);
    if (hFind != INVALID_HANDLE_VALUE)
    {
        FindClose(hFind);
        exists = true;
    }
    if (!exists)
    {
        // copy the "Default.ini" file to "DDOBuilder.ini"
        std::string defaultIni = path;
        defaultIni += "Default.ini";
        // does Default.ini file exist?
        WIN32_FIND_DATA findFileData2;
        hFind = FindFirstFile(defaultIni.c_str(), &findFileData2);
        if (hFind != INVALID_HANDLE_VALUE)
        {
            FindClose(hFind);
            exists = true;
        }
        if (exists)
        {
            // we can do the copy step
            ::CopyFile(defaultIni.c_str(), filename.c_str(), TRUE);
        }
    }
}

void CMainFrame::LoadComplete()
{
    AddSmallClassImageMenuIcons();

    // do the documents views (usually only 1)
    CDocument* pDoc = GetActiveDocument();
    if (pDoc != NULL)
    {
        POSITION pos = pDoc->GetFirstViewPosition();
        while (pos != NULL)
        {
            CView* pView = pDoc->GetNextView(pos);
            pView->SendMessage(UWM_LOAD_COMPLETE, 0, 0L);
        }
    }
    // do the same for all docked windows also
    // Except the Inventory Pane which is done after the Item load step completes
    for (size_t i = 0; i < m_dockablePanes.size(); ++i)
    {
        CView* pView = m_dockablePanes[i]->GetView();
        pDoc->AddView(pView);
        if (RUNTIME_CLASS(CEquipmentPane) != pView->GetRuntimeClass())
        {
            pView->SendMessage(UWM_LOAD_COMPLETE, 0, 0L);
        }
    }
    m_bLoadComplete = true;
    CDDOBuilderDoc* pDDODoc = dynamic_cast<CDDOBuilderDoc*>(pDoc);
    NewDocument(pDDODoc);   // ensure all views have the doc pointers etc
}

MouseHook* CMainFrame::GetMouseHook()
{
    return &m_mouseHook;
}

BreakdownItem* CMainFrame::FindBreakdown(BreakdownType type)
{
    BreakdownItem* pItem = NULL;
    for (auto&& pit: m_dockablePanes)
    {
        CWnd* pWnd = pit->GetView();
        CBreakdownsPane* pView = dynamic_cast<CBreakdownsPane*>(pWnd);
        if (pView != NULL)
        {
            pItem = pView->FindBreakdown(type);
        }
    }
    return pItem;
}

CFormView* CMainFrame::GetPaneView(const CRuntimeClass* c)
{
    CFormView* pView = NULL;
    for (size_t i = 0; pView == NULL && i < m_dockablePanes.size(); ++i)
    {
        const CRuntimeClass* pPaneRTC = m_dockablePanes[i]->GetView()->GetRuntimeClass();
        if (strcmp(pPaneRTC->m_lpszClassName, c->m_lpszClassName) == 0)
        {
            // this it the pane we want
            pView = dynamic_cast<CFormView*>(m_dockablePanes[i]->GetView());
        }
    }
    return pView;
}

void CMainFrame::OnDevelopmentRunwWikiItemCrawler()
{
    UINT ret = AfxMessageBox(
        "This will start a process that will crawl the DDO Wiki and enumerate all the pages with item data.\r\n"
        "The downloaded files can later be processed using other Development command options.\r\n"
        "\r\n"
        "Are you sure you wish to do this?", MB_ICONEXCLAMATION | MB_YESNO);
    if (ret == IDYES)
    {
        WikiDownloader wiki;
        wiki.Start();
    }
}

void CMainFrame::OnDevelopmentCrawlSpecificWikiLink()
{
    CWikiLinkDlg dlg;
    if (IDOK == dlg.DoModal())
    {
        CString link = dlg.GetLink();
        WikiDownloader wiki;
        wiki.Start(link);
    }
}

void CMainFrame::OnDevelopmentProcessWikiFiles()
{
    UINT ret = AfxMessageBox(
        "This will start a process that will process all the DDO Wiki item html files, extracting\r\n"
        "the data and either creating or updating the existing .item files.\r\n"
        "On completion you will have to restart the software to pick up the new/updated items.\r\n"
        "\r\n"
        "Are you sure you wish to do this?", MB_ICONEXCLAMATION | MB_YESNO);
    if (ret == IDYES)
    {
        WikiItemFileProcessor fileProcessor;
        fileProcessor.Start();
    }
}

void CMainFrame::OnDevelopmentProcessSpecificWikiFile()
{
    WikiItemFileProcessor fileProcessor;
    fileProcessor.ProcessSpecificFile();
}

void CMainFrame::OnDevelopmentUpdateItemImages()
{
    CItemImageDialog dlg(this);
    dlg.DoModal();
}

void CMainFrame::OnDevelopmentUpdateWeaponImages()
{
    CWeaponImageDialog dlg(this);
    dlg.DoModal();
}

void CMainFrame::OnDevelopmentUpdateFeatTransparency()
{
    CFeatImageDialog dlg(this);
    dlg.DoModal();
}

void CMainFrame::OnUpdateDevelopmentRunwWikiItemCrawler(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnUpdateDevelopmentCrawlSpecificWikiLink(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnUpdateDevelopmentProcessWikiFiles(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnUpdateDevelopmentUpdateItemImages(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnUpdateDevelopmentUpdateWeaponImages(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnUpdateDevelopmentUpdateFeatTransparency(CCmdUI* pCmdUI)
{
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

void CMainFrame::OnEditIgnorelistActive()
{
    g_bShowIgnoredItems = !g_bShowIgnoredItems;
}


void CMainFrame::OnUpdateEditIgnorelistActive(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(g_bShowIgnoredItems);
    pCmdUI->Enable(m_bLoadComplete && !m_bWikiProcessing);
}

/////////////////////////////////////////////////////////////////////////////
// ProgressBar operations

void CMainFrame::BeginProgress(const CString& fixedText)
{
    // find the rectangle of the pane where we want the status bar
    CRect rc;

    if (m_wndStatusBar.m_hWnd != NULL)
    {
        CDC* pDC = GetDC();
        ASSERT(pDC);
        pDC->SaveDC();
        pDC->SelectObject(m_wndStatusBar.GetFont());
        CSize size = pDC->GetTextExtent(fixedText);
        VERIFY(pDC->RestoreDC(-1));
        VERIFY(ReleaseDC(pDC));

        m_wndStatusBar.GetItemRect(0, &rc);
        rc.left += size.cx + c_controlSpacing;
        m_wndStatusBar.SetPaneText(0, fixedText);
        m_wndStatusBar.SetPaneTextLockState(true);
        VERIFY(m_ctlProgress.Create(WS_CHILD | WS_VISIBLE | PBS_SMOOTH, rc, &m_wndStatusBar, 1));
        m_ctlProgress.SetRange(0, 100);
        m_ctlProgress.SetPos(0);
    }
}

// Set progress bar
void CMainFrame::SetProgress(int nProg)
{
    if (m_ctlProgress.m_hWnd != NULL)
    {
        m_ctlProgress.SetPos(nProg);
    }
}

// Clear up progress bar
void CMainFrame::EndProgress()
{
    if (m_ctlProgress.m_hWnd != NULL)
    {
        m_ctlProgress.DestroyWindow();
        m_wndStatusBar.SetPaneTextLockState(false);
        m_wndStatusBar.SetPaneText(0, "Ready");
    }
}

LRESULT CMainFrame::OnStartProgress(WPARAM wp, LPARAM)
{
    CString* pText = reinterpret_cast<CString*>(wp);
    BeginProgress(*pText);
    delete pText;
    pText = nullptr;
    return 0;
}

LRESULT CMainFrame::OnSetProgress(WPARAM wp, LPARAM)
{
    int nPos = static_cast<int>(wp);
    SetProgress(nPos);
    return 0;
}

LRESULT CMainFrame::OnEndProgress(WPARAM, LPARAM)
{
    EndProgress();
    return 0;
}

LRESULT CMainFrame::OnLoadComplete(WPARAM, LPARAM)
{
    // let the Equipment Pane know the load has completed
    CCustomDockablePane* pPane = GetPane(ID_DOCK_EQUIPMENT);
    CView* pView = pPane->GetView();
    pView->SendMessage(UWM_LOAD_COMPLETE, 0, 0L);
    // a file opened while the items were loading waits until now
    theApp.OpenFileAfterItemLoad();
    // the log was only shown for the data load, restore its hidden state
    if (m_bLogAutoShown)
    {
        m_bLogAutoShown = false;
        CCustomDockablePane* pLogPane = GetPane(ID_DOCK_LOG);
        if (pLogPane->IsVisible())
        {
            pLogPane->ShowPane(FALSE, FALSE, FALSE);
        }
    }
    return 0;
}

LRESULT CMainFrame::OnLogMessage(WPARAM wp, LPARAM)
{
    CString* pText = reinterpret_cast<CString*>(wp);
    GetLog().AddLogEntry(*pText);
    delete pText;
    pText = nullptr;
    return 0;
}

void CMainFrame::OnDevelopmentShow0ValueBreakdowns()
{
    g_bShowZeroBreakdown = !g_bShowZeroBreakdown;
    CBreakdownsPane* pBreakdownsPane = dynamic_cast<CBreakdownsPane*>(GetPaneView(RUNTIME_CLASS(CBreakdownsPane)));
    pBreakdownsPane->UpdateBreakdown();
}

void CMainFrame::OnUpdateDevelopmentShow0ValueBreakdowns(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(g_bShowZeroBreakdown);
}

void CMainFrame::OnResetScreenLayout()
{
    // if the user has messed up their screen layout and lost windows of the
    // sides they need to be able to recover these. We need to do a layout reset
    // of all window locations. This is done by loading the layout profile
    // from "DefaultWorkspace" in the DDOBuilder.ini file
    CWinApp* pApp = AfxGetApp();
    CWinAppEx* pAppEx = dynamic_cast<CWinAppEx*>(pApp);
    if (pApp != NULL)
    {
        ShowWindow(SW_HIDE);    // hide windows while update occurs
        pAppEx->LoadState(this, "DefaultWorkspace");
        CCustomMultiPaneFrameWnd::UpgradeLoadedFloatingFrames();
        ShowWindow(SW_SHOW);
        pAppEx->SaveState(this, "Workspace");
    }
}

void CMainFrame::ResizeWindows()
{
    for (auto&& pane: m_dockablePanes)
    {
        if (pane->IsWindowVisible())
        {
            CRect rect;
            pane->GetWindowRect(rect);
            pane->GetView()->PostMessage(WM_SIZE, SIZE_RESTORED, MAKELONG(rect.Width(), rect.Height()));
        }
    }
}

void CMainFrame::OnMenuSelect(UINT nItemID, UINT nFlags, HMENU hSysMenu)
{
    CFrameWndEx::OnMenuSelect(nItemID, nFlags, hSysMenu);
    for (size_t i = 0; i < m_dockablePanes.size(); ++i)
    {
        CView* pView = m_dockablePanes[i]->GetView();
        pView->PostMessage(UWM_MENUSELECT, nItemID, nFlags);
    }
}

void CMainFrame::OnUpdateEnableDPIScaling(CCmdUI* pCmdUI)
{
    pCmdUI->SetCheck(g_bAllowDPIScaling ? TRUE : FALSE);
    pCmdUI->Enable(m_bLoadComplete);
}

void CMainFrame::OnEnableDPIScaling()
{
    g_bAllowDPIScaling = !g_bAllowDPIScaling;
    AfxGetApp()->WriteProfileInt("Settings", "DPIScalingEnabled", g_bAllowDPIScaling ? TRUE : FALSE);
    // once changed, send an OnSize to every dock window
    for (auto&& it: m_dockablePanes)
    {
        CRect rct;
        CView* pView = it->GetView();
        pView->GetClientRect(&rct);
        pView->PostMessage(WM_SIZE, SIZE_RESTORED, MAKELONG(rct.Width(), rct.Height()));
        pView->Invalidate();    // and force a redraw
    }
}

void CMainFrame::OnUpdateFiligree(CCmdUI* pCmdUI)
{
    CEquipmentPane* pPane = dynamic_cast<CEquipmentPane*>(GetPaneView(RUNTIME_CLASS(CEquipmentPane)));
    pPane->OnUpdateFiligree(pCmdUI);
}

void CMainFrame::OnFiligree(UINT id)
{
    CEquipmentPane* pPane = dynamic_cast<CEquipmentPane*>(GetPaneView(RUNTIME_CLASS(CEquipmentPane)));
    pPane->OnFiligree(id);
}

void CMainFrame::GetMessageString(UINT nID, CString& rMessage) const
{
    rMessage = "";
    CFrameWndEx::GetMessageString(nID, rMessage);
    CMainFrame* pNonConst = const_cast<CMainFrame*>(this);
    CEquipmentPane* pPane = dynamic_cast<CEquipmentPane*>(pNonConst->GetPaneView(RUNTIME_CLASS(CEquipmentPane)));
    pPane->OnFiligreeSelect(nID);
}
