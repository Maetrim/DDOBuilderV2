// FeatsClassControl.cpp : implementation file
//
#include "stdafx.h"
#include "FeatsClassControl.h"

#include "AutomaticFeatsPane.h"
#include "GlobalSupportFunctions.h"
#include <algorithm>
#include "Class.h"
#include "Feat.h"
#include "Race.h"
#include "Resource.h"
#include "SkillsPane.h"
#include "MainFrm.h"

// CFeatsClassControl
namespace
{
    const int c_FeatColumnWidth = 200;      // pixels
    const int c_dudLevel = MAX_BUILDER_LEVEL + 1;
    COLORREF f_selectedColour = ::GetSysColor(COLOR_HIGHLIGHT);
    COLORREF f_backgroundColour = ::GetSysColor(COLOR_BTNFACE); // grey
    COLORREF f_backgroundColourDark = RGB(83, 83, 83);
    COLORREF f_white = RGB(255, 255, 255);                      // white
    COLORREF f_black = RGB(0, 0, 0);                            // black
    const int c_NumComboItems = 28;                             // seems to show 27 items at this setting

    // Sizes shared by RequiredSize() and the draw code so that the measured
    // size always matches what is drawn. Each column/row after the first is
    // separated from the previous one by a 1 pixel gap.
    LONG ClassColumnWidth(double dScaleFactor)
    {
        return static_cast<LONG>(32 * dScaleFactor) + 3;
    }

    LONG FeatColumnWidth(double dScaleFactor)
    {
        return static_cast<LONG>(c_FeatColumnWidth * dScaleFactor);
    }

    LONG FeatRowHeight(double dScaleFactor)
    {
        // large class icon + border
        return max(36, static_cast<LONG>(32 * dScaleFactor) + 4);
    }

    CSize LevelColumnSize(CDC* pDC, double dScaleFactor)
    {
        CSize levelCol = pDC->GetTextExtent(" 30 ");
        levelCol.cy = max(static_cast<LONG>(16 * dScaleFactor) + 4, levelCol.cy); // min height required for icon + border
        return levelCol;
    }

    CString StatColumnText(size_t stats)
    {
        CString strText;
        if (stats != Ability_Unknown)
        {
            strText.Format(" %3.3s ",
                    (LPCTSTR)EnumEntryText((AbilityType)stats, abilityTypeMap));
        }
        else
        {
            strText = " BAB ";
        }
        strText = " " + strText + " ";
        return strText;
    }

    CString SpellColumnText(size_t spellLevel)
    {
        CString strText;
        strText.Format(" %d ", spellLevel + 1);
        return strText;
    }

    CString SpellSlotColumnText(size_t slotIndex)
    {
        CString strText;
        strText.Format(" Spell %d ", slotIndex + 1);
        return strText;
    }

    LONG SpellSlotColumnWidth(CDC* pDC, double dScaleFactor, size_t slotIndex)
    {
        // at least a spell slot icon wide, wider if the header text needs it
        CSize csText = pDC->GetTextExtent(SpellSlotColumnText(slotIndex));
        return max(FeatRowHeight(dScaleFactor), csText.cx);
    }

    CImage& SpellSlotImage()
    {
        // the empty trainable spell slot frame, as used in the spells control
        static CImage s_spellSlotImage;
        static bool s_loaded = false;
        if (!s_loaded)
        {
            LoadImageFile("DataFiles\\UIImages\\", "SpellSlotTrainable", &s_spellSlotImage, CSize(34, 34));
            s_spellSlotImage.SetTransparentColor(c_transparentColour);
            s_loaded = true;
        }
        return s_spellSlotImage;
    }
}

IMPLEMENT_DYNAMIC(CFeatsClassControl, CWnd)

CFeatsClassControl::CFeatsClassControl() :
    m_pCharacter(NULL),
    m_bMenuDisplayed(false),
    m_maxRequiredFeats(0),
    m_numClassColumns(0),
    m_numSpellSlotColumns(0),
    m_bUpdatePending(false),
    m_highlightedLevelLine(c_dudLevel),         // starts invalid
    m_lastNotifiedLevelLine(c_dudLevel),        // starts invalid
    m_alternateHighlightedLevelLine(c_dudLevel),// starts invalid
    m_selectedLevelLine(c_dudLevel),            // starts invalid
    m_showingTip(false),
    m_tipCreated(false),
    m_tooltipItem(HT_None, CRect(0, 0, 0, 0), 0, 0),
    m_featSelectItem(HT_None, CRect(0, 0, 0, 0), 0, 0),
    m_bAlternateFeat(false),
    m_bToggleSpell(false)
{
}

CFeatsClassControl::~CFeatsClassControl()
{
}

void CFeatsClassControl::SetCharacter(Character* pCharacter)
{
    m_hitChecks.clear();
    if (m_pCharacter != NULL)
    {
        m_pCharacter->DetachObserver(this);
    }
    m_pCharacter = pCharacter;
    if (m_pCharacter != NULL)
    {
        m_pCharacter->AttachObserver(this);
        // also need to know about any life changes
        Life* pLife = m_pCharacter->ActiveLife();
        if (pLife != NULL)
        {
            pLife->AttachObserver(this);
        }
        // also need to know about any build changes
        Build* pBuild = m_pCharacter->ActiveBuild();
        if (pBuild != NULL)
        {
            pBuild->AttachObserver(this);
        }
    }
    m_defaultFont.DeleteObject();
    DefaultFont(m_defaultFont);
    SetupControl();
}

#pragma warning(push)
#pragma warning(disable: 4407) // warning C4407: cast between different pointer to member representations, compiler may generate incorrect code
BEGIN_MESSAGE_MAP(CFeatsClassControl, CWnd)
    ON_WM_PAINT()
    ON_MESSAGE(WM_MOUSELEAVE, OnMouseLeave)
    ON_WM_SIZE()
    ON_WM_MOUSEMOVE()
    ON_WM_LBUTTONUP()
    ON_WM_RBUTTONUP()
    ON_WM_MBUTTONUP()
    ON_REGISTERED_MESSAGE(UWM_UPDATE, UpdateControl)
    ON_CBN_SELENDOK(IDC_COMBO_FEATSELECT, OnFeatSelectOk)
    ON_CBN_SELENDCANCEL(IDC_COMBO_FEATSELECT, OnFeatSelectCancel)
    ON_CBN_SELENDOK(IDC_COMBO_SPELLSELECT, OnSpellSelectOk)
    ON_CBN_SELENDCANCEL(IDC_COMBO_SPELLSELECT, OnSpellSelectCancel)
    ON_MESSAGE(WM_MOUSEHOVER, OnHoverComboBox)
    ON_REGISTERED_MESSAGE(UWM_TOGGLE_INCLUDED, OnToggleFeatIgnore)
END_MESSAGE_MAP()
#pragma warning(pop)

// CFeatsClassControl message handlers
void CFeatsClassControl::OnSize(UINT nType, int cx, int cy)
{
    m_defaultFont.DeleteObject();
    DefaultFont(m_defaultFont);
    CWnd::OnSize(nType, cx, cy);
}

CSize CFeatsClassControl::RequiredSize()
{
    double dScaleFactor = GetDPIMultiplier(GetSafeHwnd());
    CSize requiredSize(0, 0);
    if (m_pCharacter != NULL)
    {
        SetupControl();

        CDC screenDC;
        screenDC.Attach(::GetDC(NULL));
        screenDC.SaveDC();
        screenDC.SelectObject(m_defaultFont);

        // calculate the width of the control required, this must match the
        // column layout in DrawTopLine
        CSize levelCol = LevelColumnSize(&screenDC, dScaleFactor);
        // blank item in top left
        CRect rctItem(0, 0, levelCol.cx, levelCol.cy);
        m_levelRect = rctItem;
        int width = m_levelRect.Width();
        for (size_t i = 0; i < m_numClassColumns; ++i)
        {
            width += 1 + ClassColumnWidth(dScaleFactor);
        }
        for (size_t i = 0; i < m_maxRequiredFeats; ++i)
        {
            width += 1 + FeatColumnWidth(dScaleFactor);
        }
        if (!m_bToggleSpell)
        {
            // additional columns for stats [bab][str][dex][con][int][wis][cha]
            for (size_t stats = Ability_Unknown; stats < Ability_Count; ++stats)
            {
                CSize csText = screenDC.GetTextExtent(StatColumnText(stats));
                width += 1 + csText.cx;
            }
        }
        else
        {
            // additional columns for number of spells [1][2][3][4][5][6][7][8][9]
            for (size_t spellLevel = 0; spellLevel < MAX_SPELL_LEVEL; ++spellLevel)
            {
                CSize csText = screenDC.GetTextExtent(SpellColumnText(spellLevel));
                width += 1 + csText.cx;
            }
            // additional columns for the spells selected at each level [Spell 1]..[Spell n]
            for (size_t sc = 0; sc < m_numSpellSlotColumns; ++sc)
            {
                width += 1 + SpellSlotColumnWidth(&screenDC, dScaleFactor, sc);
            }
        }
        // the height must match the row layout in DrawTopLine/DrawLevelLine
        int height = m_levelRect.Height() + 1;
        size_t maxLevel = (m_pCharacter->ActiveBuild() != NULL)
                ? m_pCharacter->ActiveBuild()->Level()
                : 0;
        for (size_t level = 0; level < maxLevel && level < m_availableFeats.size(); ++level)
        {
            if (RowIsTall(level))
            {
                height += FeatRowHeight(dScaleFactor) + 1;
            }
            else
            {
                height += m_levelRect.Height() + 1;
            }
        }
        requiredSize.cx = width;
        requiredSize.cy = height;
        screenDC.RestoreDC(-1);
        ::ReleaseDC(NULL, screenDC.Detach());
    }
    return requiredSize;
}

void CFeatsClassControl::SetupControl()
{
    if (!m_tipCreated)
    {
        m_tooltip.Create(this);
        m_tooltip2.Create(this, true);
        m_tipCreated = true;
    }
    if (!IsWindow(m_featSelector.GetSafeHwnd()))
    {
        m_featSelector.Create(
                WS_CHILD | WS_VSCROLL | WS_TABSTOP
                | CBS_DROPDOWNLIST | CBS_OWNERDRAWVARIABLE | CBS_HASSTRINGS,
                CRect(77,36,119,250),
                this,
                IDC_COMBO_FEATSELECT);
        m_featSelector.SetFont(&m_defaultFont, TRUE);
    }
    if (!IsWindow(m_spellSelector.GetSafeHwnd()))
    {
        m_spellSelector.Create(
                WS_CHILD | WS_VSCROLL | WS_TABSTOP
                | CBS_DROPDOWNLIST | CBS_OWNERDRAWVARIABLE | CBS_HASSTRINGS,
                CRect(77,36,119,250),
                this,
                IDC_COMBO_SPELLSELECT);
        m_spellSelector.SetFont(&m_defaultFont, TRUE);
        m_spellSelector.SetCanRemoveItems();
    }
    m_availableFeats.clear();
    m_maxRequiredFeats = 0;
    m_numClassColumns = 0;
    m_numSpellSlotColumns = 0;
    if (m_pCharacter != NULL)
    {
        Build* pBuild = m_pCharacter->ActiveBuild();
        if (pBuild != NULL)
        {
            // work out how many class select columns we need
            m_numClassColumns++;    // always at least 1 class column
            if (pBuild->Class1() != Class_Unknown)
            {
                m_numClassColumns++;        // need to show class 2 column
                if (pBuild->Class2() != Class_Unknown)
                {
                    m_numClassColumns++;        // need to show class 3 column
                }
            }
            // work out the available feat slots at each level
            size_t maxLevel = (m_pCharacter->ActiveBuild() != NULL)
                    ? m_pCharacter->ActiveBuild()->Level()
                    : 0;
            for (size_t level = 0; level < maxLevel; ++level)
            {
                std::vector<FeatSlot> availableFeatSlots =
                        pBuild->TrainableFeatTypeAtLevel(level);
                m_availableFeats.push_back(availableFeatSlots);
                m_maxRequiredFeats = max(m_maxRequiredFeats, availableFeatSlots.size());
                // only show as many spell columns as the most spell slots
                // gained at any one level of this build
                m_numSpellSlotColumns = max(m_numSpellSlotColumns, SpellSlotsForLevel(level).size());
            }
        }
    }

    // cause a resize
    static bool bSent = false;
    if (!bSent)
    {
        bSent = true;
        CRect rect;
        GetParent()->GetClientRect(&rect);
        GetParent()->SendMessage(WM_SIZE, SIZE_RESTORED, MAKELONG(rect.Width(), rect.Height()));
        bSent = false;
    }
    Invalidate(TRUE);
}

void CFeatsClassControl::OnPaint()
{
    bool bDarkMode = DarkModeEnabled();
    CPaintDC dc(this);
    CRect rctWindow;
    GetWindowRect(rctWindow);
    ScreenToClient(rctWindow);

    // double buffer drawing to avoid flickering
    CBitmap bitmap;
    bitmap.CreateCompatibleBitmap(
            &dc,
            rctWindow.Width(),
            rctWindow.Height());
    // draw to a compatible device context and then splat to screen
    // to avoid flickering of the control
    CDC memoryDc;
    memoryDc.CreateCompatibleDC(&dc);
    memoryDc.SaveDC();
    memoryDc.SelectObject(&bitmap);
    memoryDc.SelectObject(m_defaultFont);
    memoryDc.SetBkMode(TRANSPARENT);

    CDC cdc;
    cdc.CreateCompatibleDC(&memoryDc);
    CBrush selectedBackgroundBrush;
    CBrush normalBackgroundBrush;
    selectedBackgroundBrush.CreateSolidBrush(f_selectedColour);
    normalBackgroundBrush.CreateSolidBrush(bDarkMode ? f_backgroundColourDark : f_backgroundColour);

    // fill background
    memoryDc.FillRect(rctWindow, &normalBackgroundBrush);
    memoryDc.Draw3dRect(
            rctWindow,
            bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
            bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
    memoryDc.SetTextColor(bDarkMode ? f_white : f_black);

    if (m_pCharacter != NULL)
    {
        // the height of all other items depends on whether there are feat
        // selections available for that level.
        size_t top = DrawTopLine(&memoryDc);
        size_t maxLevel = (m_pCharacter->ActiveBuild() != NULL)
                ? m_pCharacter->ActiveBuild()->Level()
                : 0;
        for (size_t level = 0; level < maxLevel; ++level)
        {
            if (m_availableFeats.size() > level)
            {
                m_levelRects[level] = CRect(0, top, rctWindow.right, top);
                top = DrawLevelLine(&memoryDc, top, level);
                m_levelRects[level].bottom = top - 1;
            }
        }
    }
    // now draw to display
    dc.BitBlt(
            0,
            0,
            rctWindow.Width(),
            rctWindow.Height(),
            &memoryDc,
            0,
            0,
            SRCCOPY);
    memoryDc.RestoreDC(-1);
    memoryDc.DeleteDC();
    cdc.DeleteDC();
}

size_t CFeatsClassControl::DrawTopLine(CDC* pDC)
{
    double dScaleFactor = GetDPIMultiplier(GetSafeHwnd());
    bool bDarkMode = DarkModeEnabled();
    m_hitChecks.clear();

    CBrush selectedBackgroundBrush;
    CBrush normalBackgroundBrush;
    selectedBackgroundBrush.CreateSolidBrush(f_selectedColour);
    normalBackgroundBrush.CreateSolidBrush(bDarkMode ? f_backgroundColourDark : f_backgroundColour);

    // [][class1^][class2^][class3^][Feat1    ][Feat2    ][Feat3    ][str][dex][con][int][wis][cha][BAB]
    // level column, get its max width
    CSize levelCol = pDC->GetTextExtent(" 30 ");
    levelCol.cy = max(static_cast<LONG>(16 * dScaleFactor) + 4, levelCol.cy); // min height required for icon + border
    // blank item in top left
    CRect rctItem(0, 0, levelCol.cx, levelCol.cy);
    m_levelRect = rctItem;
    CPoint pos(rctItem.right + 4, 2);
    // class columns (variable)
    for (size_t cc = 0; cc < m_numClassColumns; ++cc)
    {
        rctItem.left = rctItem.right + 1;
        rctItem.right = rctItem.left + static_cast<LONG>(32 * dScaleFactor) + 3;
        pDC->Draw3dRect(
                rctItem,
                bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
        const std::string& ct = (m_pCharacter->ActiveBuild() != NULL)
                ? m_pCharacter->ActiveBuild()->Class(cc)
                : "Unknown";
        CBitmap bitmap;
        ExtractImage(Class::SmallClassImageList(), ClassIndex(ct), pDC, bitmap);
        CDC cdc;
        cdc.CreateCompatibleDC(pDC);
        int cdcSave = cdc.SaveDC();
        cdc.SelectObject(bitmap);
        pDC->StretchBlt(pos.x, pos.y, static_cast<LONG>(16 * dScaleFactor), static_cast<LONG>(15 * dScaleFactor), &cdc, 0, 0, 16, 15, SRCCOPY);
        cdc.RestoreDC(cdcSave);
        cdc.DeleteDC();
        CRect rctDropArrow(pos.x - 1, pos.y - 2, pos.x + static_cast<LONG>(16 * dScaleFactor) - 2, pos.y + static_cast<LONG>(16 * dScaleFactor) - 2);
        rctDropArrow += CPoint(static_cast<LONG>(16 * dScaleFactor) + 2, 2);
        if (bDarkMode)
        {
            // DrawFrameControl always draws in the light system colours,
            // so draw a dark themed drop button instead
            COLORREF oldBkColour = pDC->GetBkColor(); // FillSolidRect changes it
            pDC->FillSolidRect(rctDropArrow, f_backgroundColourDark);
            pDC->Draw3dRect(
                    rctDropArrow,
                    ::GetSysColor(COLOR_BTNSHADOW),
                    ::GetSysColor(COLOR_BTNHIGHLIGHT));
            CMenuImages::Draw(
                    pDC,
                    CMenuImages::IdArrowDown,
                    rctDropArrow,
                    CMenuImages::ImageWhite);
            pDC->SetBkColor(oldBkColour);
        }
        else
        {
            pDC->DrawFrameControl(rctDropArrow, DFC_SCROLL, DFCS_SCROLLDOWN);
        }
        HitCheckItem classDropArrow((HitType)(HT_Class1 + cc), rctItem, 0, 0);
        m_hitChecks.push_back(classDropArrow);
        pos.x += rctItem.Width();
        m_classRects[cc] = rctItem; // copy for later use
    }
    // feat columns (variable)
    for (size_t fc = 0; fc < m_maxRequiredFeats; ++fc)
    {
        rctItem.left = rctItem.right + 1;
        rctItem.right = rctItem.left + static_cast<int>(c_FeatColumnWidth * dScaleFactor);
        pDC->Draw3dRect(
                rctItem,
                bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
        CSize csText = pDC->GetTextExtent("1"); // just need the height of text
        pDC->TextOut(
                rctItem.left,
                rctItem.top + (rctItem.Height() - csText.cy) / 2,
                " Feat Selection");
        pos.x += rctItem.Width();
        m_featRects[fc] = rctItem;      // copy for later use
    }
    if (!m_bToggleSpell)
    {
        // additional columns for stats [bab][str][dex][con][int][wis][cha][bab]
        for (size_t stats = Ability_Unknown; stats < Ability_Count; ++stats)
        {
            CString strText;
            if (stats != Ability_Unknown)
            {
                strText.Format(" %3.3s ",
                        (LPCTSTR)EnumEntryText((AbilityType)stats, abilityTypeMap));
            }
            else
            {
                strText = " BAB ";
            }
            strText = " " + strText + " ";
            CSize csText = pDC->GetTextExtent(strText);
            rctItem.left = rctItem.right + 1;
            rctItem.right = rctItem.left + csText.cx;
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            pDC->TextOut(
                    rctItem.left,
                    rctItem.top + (rctItem.Height() - csText.cy) / 2,
                    strText);
            pos.x += rctItem.Width();
            m_statRects[stats] = rctItem;      // copy for later use
        }
    }
    else
    {
        // additional columns for number of spells [1][2][3][4][5][6][7][8][9]
        for (size_t spellLevel = 0; spellLevel < MAX_SPELL_LEVEL; ++spellLevel)
        {
            CString strText;
            strText.Format(" %d ", spellLevel + 1);
            CSize csText = pDC->GetTextExtent(strText);
            rctItem.left = rctItem.right + 1;
            rctItem.right = rctItem.left + csText.cx;
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            pDC->TextOut(
                    rctItem.left,
                    rctItem.top + (rctItem.Height() - csText.cy) / 2,
                    strText);
            pos.x += rctItem.Width();
            m_statRects[spellLevel] = rctItem;      // copy for later use
        }
        // additional columns for the spells selected at each level [Spell 1]..[Spell n]
        m_spellSlotRects.resize(m_numSpellSlotColumns);
        for (size_t sc = 0; sc < m_numSpellSlotColumns; ++sc)
        {
            CString strText = SpellSlotColumnText(sc);
            CSize csText = pDC->GetTextExtent(strText);
            rctItem.left = rctItem.right + 1;
            rctItem.right = rctItem.left + SpellSlotColumnWidth(pDC, dScaleFactor, sc);
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            pDC->TextOut(
                    rctItem.left + (rctItem.Width() - csText.cx) / 2,
                    rctItem.top + (rctItem.Height() - csText.cy) / 2,
                    strText);
            pos.x += rctItem.Width();
            m_spellSlotRects[sc] = rctItem;      // copy for later use
        }
    }
    return levelCol.cy + 1;
}

size_t CFeatsClassControl::DrawLevelLine(
        CDC* pDC,
        size_t top,
        size_t level)
{
    // switch the fill colour and text colour if this is the highlighted line
    double dScaleFactor = GetDPIMultiplier(GetSafeHwnd());
    CBrush fillBrush;
    bool bDarkMode = DarkModeEnabled();
    if (true == bDarkMode)
    {
        if (level == m_highlightedLevelLine
            || level == m_selectedLevelLine)
        {
            pDC->SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
            fillBrush.CreateSolidBrush(::GetSysColor(COLOR_HIGHLIGHT));
        }
        else if (level == m_alternateHighlightedLevelLine)
        {
            pDC->SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
            fillBrush.CreateSolidBrush(RGB(0xFF, 0xB6, 0xC1)); // light pink
        }
        else
        {
            pDC->SetTextColor(f_white);  // white text
            fillBrush.CreateSolidBrush(f_backgroundColourDark);
        }
    }
    else
    {
        if (level == m_highlightedLevelLine
            || level == m_selectedLevelLine)
        {
            pDC->SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
            fillBrush.CreateSolidBrush(::GetSysColor(COLOR_HIGHLIGHT));
        }
        else if (level == m_alternateHighlightedLevelLine)
        {
            pDC->SetTextColor(::GetSysColor(COLOR_HIGHLIGHTTEXT));
            fillBrush.CreateSolidBrush(RGB(0xFF, 0xB6, 0xC1)); // light pink
        }
        else
        {
            pDC->SetTextColor(f_black);  // black text
            fillBrush.CreateSolidBrush(f_backgroundColour);
        }
    }
    CRect rctItem = m_levelRect;
    // tall rows have feat selections or spell slots (spells view only)
    bool bTallRow = RowIsTall(level);
    rctItem.top = top;
    if (bTallRow)
    {
        // 36 pixels for height for this item
        int height2 = static_cast<LONG>(32 * dScaleFactor) + 4;
        height2 = max(36, height2);
        rctItem.bottom = top + height2;
    }
    else
    {
        rctItem.bottom = top + m_levelRect.Height();
    }
    pDC->Draw3dRect(
            rctItem,
            bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
            bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
    {
        CRect rctFill(rctItem);
        rctFill.DeflateRect(1, 1, 1, 1);
        pDC->FillRect(rctFill, &fillBrush);
    }
    CString text;
    text.Format("%d", level + 1);
    CSize csText = pDC->GetTextExtent(text);
    pDC->TextOut(
            rctItem.left + (rctItem.Width() - csText.cx) / 2,
            rctItem.top + (rctItem.Height() - csText.cy) / 2,
            text);
    HitCheckItem classLevelNumber(HT_LevelNumber, rctItem, level, 0);
    m_hitChecks.push_back(classLevelNumber);
    // draw the selected class icon
    const std::string& classSelection = m_pCharacter->ActiveBuild()->LevelData(level).HasClass()
            ? m_pCharacter->ActiveBuild()->LevelData(level).Class()
            : Class_Unknown;
    for (size_t cc = 0; cc < m_numClassColumns; ++cc)
    {
        rctItem.left = m_classRects[cc].left;
        rctItem.right = m_classRects[cc].right;
        pDC->Draw3dRect(
                rctItem,
                bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
        CRect rctFill(rctItem);
        rctFill.DeflateRect(1, 1, 1, 1);
        pDC->FillRect(rctFill, &fillBrush);
        const std::string& ct = m_pCharacter->ActiveBuild()->Class(cc);
        // only drawn if it matches current class selection
        if (ct == classSelection
                || (classSelection == Class_Unknown && m_numClassColumns == 1)
                || (classSelection == Class_Epic && cc == 0)
                || (classSelection == Class_Legendary && cc == 0))
        {
            CDC cdc;
            cdc.CreateCompatibleDC(pDC);
            int cdcSave = cdc.SaveDC();
            if (bTallRow)
            {
                int imageSize = static_cast<LONG>(32 * dScaleFactor);
                // draw the class using the large icon
                CPoint pos = rctItem.TopLeft();
                pos.x += (rctItem.Width() - imageSize) / 2;    // centre it
                pos.y += (rctItem.Height() - imageSize) / 2;    // centre it
                CBitmap bitmap;
                ExtractImage(Class::LargeClassImageList(), ClassIndex(classSelection), pDC, bitmap);
                cdc.SelectObject(bitmap);
                pDC->StretchBlt(pos.x, pos.y, imageSize, imageSize, &cdc, 0, 0, 32, 32, SRCCOPY);
                cdc.RestoreDC(cdcSave);
            }
            else
            {
                // draw class using the small icon
                CPoint pos = rctItem.TopLeft();
                pos.x += (rctItem.Width() - static_cast<LONG>(16 * dScaleFactor)) / 2;    // centre it
                pos.y += (rctItem.Height() - static_cast<LONG>(15 * dScaleFactor)) / 2;    // centre it
                CBitmap bitmap;
                ExtractImage(Class::SmallClassImageList(), ClassIndex(classSelection), pDC, bitmap);
                cdc.SelectObject(bitmap);
                pDC->StretchBlt(pos.x, pos.y, static_cast<LONG>(16 * dScaleFactor), static_cast<LONG>(15 * dScaleFactor), &cdc, 0, 0, 16, 15, SRCCOPY);
                cdc.RestoreDC(cdcSave);
            }
            cdc.DeleteDC();
        }
        // add the hit check for this item
        HitCheckItem classSelect((HitType)(HT_LevelClass1 + cc), rctItem, level, 0);
        m_hitChecks.push_back(classSelect);
    }
    // draw the feat selections (if any)
    for (size_t fc = 0; fc < m_maxRequiredFeats; ++fc)
    {
        rctItem.left = m_featRects[fc].left;
        rctItem.right = m_featRects[fc].right;
        pDC->Draw3dRect(
                rctItem,
                bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
        CRect rctFill(rctItem);
        rctFill.DeflateRect(1, 1, 1, 1);
        pDC->FillRect(rctFill, &fillBrush);
        DrawFeat(pDC, rctItem, fc, level);
    }
    if (!m_bToggleSpell)
    {
        // additional columns for stats [str][dex][con][int][wis][cha][bab]
        for (size_t stats = Ability_Unknown; stats < Ability_Count; ++stats)
        {
            rctItem.left = m_statRects[stats].left;
            rctItem.right = m_statRects[stats].right;
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            CRect rctFill(rctItem);
            rctFill.DeflateRect(1, 1, 1, 1);
            pDC->FillRect(rctFill, &fillBrush);
            CString strText;
            size_t value = 0;
            switch (stats)
            {
            case Ability_Unknown:       value = m_pCharacter->ActiveBuild()->BaseAttackBonus(level); break;
            case Ability_Strength:      value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Strength, level, true); break;
            case Ability_Dexterity:     value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Dexterity, level, true); break;
            case Ability_Constitution:  value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Constitution, level, true); break;
            case Ability_Intelligence:  value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Intelligence, level, true); break;
            case Ability_Wisdom:        value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Wisdom, level, true); break;
            case Ability_Charisma:      value = m_pCharacter->ActiveBuild()->AbilityAtLevel(Ability_Charisma, level, true); break;
            }
            strText.Format("%d", value);
            csText = pDC->GetTextExtent(strText);
            pDC->TextOut(
                    rctItem.left + (rctItem.Width() - csText.cx) / 2,
                    rctItem.top + (rctItem.Height() - csText.cy) / 2,
                    strText);
        }
    }
    else
    {
        // additional columns for number of spells [1][2][3][4][5][6][7][8][9]
        for (size_t spellLevel = 0; spellLevel < MAX_SPELL_LEVEL; ++spellLevel)
        {
            rctItem.left = m_statRects[spellLevel].left;
            rctItem.right = m_statRects[spellLevel].right;
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            CRect rctFill(rctItem);
            rctFill.DeflateRect(1, 1, 1, 1);
            pDC->FillRect(rctFill, &fillBrush);
            std::string strClass = m_pCharacter->ActiveBuild()->ClassAtLevel(level);
            size_t classLevels = m_pCharacter->ActiveBuild()->ClassLevels(strClass, level);
            const Class& c = FindClass(strClass);
            std::vector<size_t> numSpells = c.SpellSlotsAtLevel(classLevels);
            if (spellLevel < numSpells.size())
            {
                CString strText;
                size_t value = numSpells[spellLevel];
                if (value != 0)
                {
                    strText.Format("%d", value);
                    csText = pDC->GetTextExtent(strText);
                    pDC->TextOut(
                            rctItem.left + (rctItem.Width() - csText.cx) / 2,
                            rctItem.top + (rctItem.Height() - csText.cy) / 2,
                            strText);
                }
            }
        }
        // spell slots gained at this level and any spells selected in them
        std::vector<LevelSpellSlot> slots = SpellSlotsForLevel(level);
        for (size_t sc = 0; sc < m_spellSlotRects.size(); ++sc)
        {
            rctItem.left = m_spellSlotRects[sc].left;
            rctItem.right = m_spellSlotRects[sc].right;
            pDC->Draw3dRect(
                    rctItem,
                    bDarkMode ? ::GetSysColor(COLOR_BTNSHADOW) : ::GetSysColor(COLOR_BTNHIGHLIGHT),
                    bDarkMode ? ::GetSysColor(COLOR_BTNHIGHLIGHT) : ::GetSysColor(COLOR_BTNSHADOW));
            CRect rctFill(rctItem);
            rctFill.DeflateRect(1, 1, 1, 1);
            pDC->FillRect(rctFill, &fillBrush);
            if (sc < slots.size())
            {
                DrawSpellSlot(pDC, rctItem, slots[sc]);
                HitCheckItem spellLocation(HT_Spell, rctItem, level, sc);
                m_hitChecks.push_back(spellLocation);
            }
        }
    }
    // set top of next item
    top = rctItem.bottom + 1;
    return top;
}

std::vector<LevelSpellSlot> CFeatsClassControl::SpellSlotsForLevel(size_t level) const
{
    // returns the spell slots gained by taking the class at this level, in
    // spell level order, along with any spell trained in each slot
    std::vector<LevelSpellSlot> slots;
    Build* pBuild = (m_pCharacter != NULL) ? m_pCharacter->ActiveBuild() : NULL;
    if (pBuild != NULL && level < MAX_CLASS_LEVEL && level < pBuild->Level())
    {
        std::string ct = pBuild->ClassAtLevel(level);
        if (ct != Class_Unknown)
        {
            size_t classLevel = pBuild->ClassLevels(ct, level);
            const ::Class& c = FindClass(ct);
            std::vector<size_t> gained = c.SpellSlotsGainedAtLevel(classLevel);
            std::list<TrainedSpell> trained = pBuild->TrainedSpellsAtClassLevel(ct, classLevel);
            for (size_t sl = 0; sl < gained.size(); ++sl)
            {
                // spells trained at this spell level for this class level
                std::vector<std::string> names;
                for (auto&& ts : trained)
                {
                    if (ts.Level() == sl + 1)
                    {
                        names.push_back(ts.SpellName());
                    }
                }
                for (size_t i = 0; i < gained[sl]; ++i)
                {
                    LevelSpellSlot slot;
                    slot.className = ct;
                    slot.classLevel = classLevel;
                    slot.spellLevel = sl + 1;
                    slot.spellName = (i < names.size()) ? names[i] : "";
                    slots.push_back(slot);
                }
            }
        }
    }
    return slots;
}

bool CFeatsClassControl::RowIsTall(size_t level) const
{
    // rows are tall enough for a large icon if they have feat selections or
    // in the spells view if they have any spell slots
    bool bTall = (level < m_availableFeats.size() && m_availableFeats[level].size() > 0);
    if (!bTall && m_bToggleSpell)
    {
        bTall = !SpellSlotsForLevel(level).empty();
    }
    return bTall;
}

void CFeatsClassControl::DrawSpellSlot(
        CDC* pDC,
        CRect rctItem,
        const LevelSpellSlot& slot)
{
    double dScaleFactor = GetDPIMultiplier(GetSafeHwnd());
    // draw the empty slot frame centred in the item
    int slotSize = static_cast<int>(34 * dScaleFactor);
    CPoint pos = rctItem.TopLeft();
    pos.x += (rctItem.Width() - slotSize) / 2;
    pos.y += (rctItem.Height() - slotSize) / 2;
    CImage& slotImage = SpellSlotImage();
    if (!slotImage.IsNull())
    {
        slotImage.TransparentBlt(
                pDC->GetSafeHdc(),
                pos.x,
                pos.y,
                slotSize,
                slotSize);
    }
    if (slot.spellName != "")
    {
        // draw the selected spells icon inside the slot frame
        Spell spell = FindClassSpellByName(m_pCharacter->ActiveBuild(), slot.className, slot.spellName);
        CImage spellImage;
        HRESULT result = LoadImageFile(
                "DataFiles\\SpellImages\\",
                spell.Icon().c_str(),
                &spellImage,
                CSize(32, 32),
                false);
        if (result != S_OK)
        {
            result = LoadImageFile(
                    "DataFiles\\UIImages\\",
                    "NoImage",
                    &spellImage,
                    CSize(32, 32));
        }
        if (result == S_OK)
        {
            int imageSize = static_cast<int>(32 * dScaleFactor);
            spellImage.TransparentBlt(
                    pDC->GetSafeHdc(),
                    rctItem.left + (rctItem.Width() - imageSize) / 2,
                    rctItem.top + (rctItem.Height() - imageSize) / 2,
                    imageSize,
                    imageSize);
        }
    }
}

void CFeatsClassControl::DrawFeat(
        CDC* pDC,
        CRect rctItem,
        size_t featIndex,
        size_t level)
{
    // if there an actual feat in this slot?
    // if there an actual feat in this slot?
    std::vector<FeatSlot> tfts = m_availableFeats[level];
    if (tfts.size() > featIndex)
    {
        CDC cdc;
        cdc.CreateCompatibleDC(pDC);
        int cdcSave = cdc.SaveDC();
        double dScaleFactor = GetDPIMultiplier(GetSafeHwnd());
        int imageSize = static_cast<int>(32 * dScaleFactor);
        // add the hit check location for this feat
        HitCheckItem featLocation(HT_Feat, rctItem, level, featIndex);
        m_hitChecks.push_back(featLocation);

        // if we have an actual trained feat, draw it
        TrainedFeat tf = m_pCharacter->ActiveBuild()->GetTrainedFeat(
                level,
                tfts[featIndex].FeatType());
        // name is blank if no feat currently trained
        if (tf.FeatName() != "")
        {
            // does this trained feat have an alternate?
            if (tf.HasAlternateFeatName())
            {
                // draw the alternate and the main feat item
                const Feat& altFoundFeat = FindFeat(tf.AlternateFeatName());
                int imageIndex = altFoundFeat.FeatImageIndex();
                CBitmap bitmap;
                ExtractImage(Feat::FeatImageList(), imageIndex, pDC, bitmap);
                CPoint pos = rctItem.TopLeft();
                pos.x += 2;
                pos.y += (rctItem.Height() - imageSize) / 2;    // centre it
                cdc.SelectObject(bitmap);
                pDC->StretchBlt(pos.x, pos.y, imageSize, imageSize, &cdc, 0, 0, 32, 32, SRCCOPY);
                cdc.RestoreDC(cdcSave);

                // now draw the main feat icon
                const Feat& feat = FindFeat(tf.FeatName());
                imageIndex = feat.FeatImageIndex();
                pos = rctItem.TopLeft();
                pos.x += (2 + imageSize / 2);        // half way across previous icon
                pos.y += (rctItem.Height() - imageSize) / 2;    // centre it
                CBitmap bitmap2;
                ExtractImage(Feat::FeatImageList(), imageIndex, pDC, bitmap2);
                cdc.SelectObject(bitmap2);
                pDC->StretchBlt(pos.x, pos.y, imageSize, imageSize, &cdc, 0, 0, 32, 32, SRCCOPY);
                cdc.RestoreDC(cdcSave);

                CString text = tfts[featIndex].FeatType().c_str();
                CString displayText = feat.Name().c_str();
                displayText += "\r\n";
                displayText += text;
                displayText += " Alternate: ";
                displayText += altFoundFeat.Name().c_str();
                // show the feat name
                rctItem.left += (imageSize * 3 / 2) + 4; // space away from the icon
                CRect rctDummy(rctItem);
                int height = pDC->DrawText(displayText, rctDummy, DT_END_ELLIPSIS | DT_CALCRECT);
                rctItem.top += (rctItem.Height() - height) / 2; // center vertically
                pDC->DrawText(displayText, rctItem, DT_END_ELLIPSIS);
            }
            else
            {
                // draw the selected feat
                // first draw its icon
                const Feat& foundFeat = FindFeat(tf.FeatName());
                int imageIndex = foundFeat.FeatImageIndex();
                CBitmap bitmap;
                ExtractImage(Feat::FeatImageList(), imageIndex, pDC, bitmap);
                CPoint pos = rctItem.TopLeft();
                pos.x += 2;
                pos.y += (rctItem.Height() - imageSize) / 2;    // centre it
                cdc.SelectObject(bitmap);
                pDC->StretchBlt(pos.x, pos.y, imageSize, imageSize, &cdc, 0, 0, 32, 32, SRCCOPY);
                cdc.RestoreDC(cdcSave);

                CString displayText = tf.FeatName().c_str();
                displayText += "\r\n";
                displayText += tfts[featIndex].FeatType().c_str();
                // show the feat name
                rctItem.left += imageSize + 4; // space away from the icon
                CRect rctDummy(rctItem);
                int height = pDC->DrawText(displayText, rctDummy, DT_END_ELLIPSIS | DT_CALCRECT);
                rctItem.top += (rctItem.Height() - height) / 2; // center vertically
                pDC->DrawText(displayText, rctItem, DT_END_ELLIPSIS);
            }
        }
        else
        {
            // draw a feat that needs to be selected.
            // we can re-use the class [?] unknown icon
            CBitmap bitmap;
            ExtractImage(Class::LargeClassImageList(), ClassIndex(Class_Unknown), pDC, bitmap);
            CPoint pos = rctItem.TopLeft();
            pos.x += 2;
            pos.y += (rctItem.Height() - imageSize) / 2;    // centre it
            cdc.SelectObject(bitmap);
            pDC->StretchBlt(pos.x, pos.y, imageSize, imageSize, &cdc, 0, 0, 32, 32, SRCCOPY);
            cdc.RestoreDC(cdcSave);

            CString displayText = "Click to select a feat\r\n";
            displayText += tfts[featIndex].FeatType().c_str();
            // show the feat name
            rctItem.left += imageSize + 4; // space away from the icon
            CRect rctDummy(rctItem);
            int height = pDC->DrawText(displayText, rctDummy, DT_END_ELLIPSIS | DT_CALCRECT);
            rctItem.top += (rctItem.Height() - height) / 2; // center vertically
            pDC->DrawText(displayText, rctItem, DT_END_ELLIPSIS);
        }
        cdc.DeleteDC();
    }
    else
    {
        // no trainable feat, leave the position blank
    }
}

LRESULT CFeatsClassControl::OnMouseLeave(WPARAM, LPARAM)
{
    // if the menu is being displayed, leave the item highlighted in the control
    // gets re-drawn when menu is dismissed/closed
    if (!m_bMenuDisplayed)
    {
        m_highlightedLevelLine = c_dudLevel;
        Invalidate();
    }
    if (m_lastNotifiedLevelLine != c_dudLevel
        && m_selectedLevelLine == c_dudLevel)
    {
        CWnd* pWnd = AfxGetApp()->m_pMainWnd;
        CMainFrame* pMainWnd = dynamic_cast<CMainFrame*>(pWnd);
        CSkillsPane* pSkillsPane = dynamic_cast<CSkillsPane*>(
                pMainWnd->GetPaneView(RUNTIME_CLASS(CSkillsPane)));
        pSkillsPane->PostMessage(UWM_UPDATE, c_dudLevel, 0L); // wParam is level to display for
    }
    if (m_showingTip)
    {
        HideTip();
        m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
    }
    return 0;
}


void CFeatsClassControl::OnMouseMove(UINT nFlags, CPoint point)
{
    // determine which row the mouse is over, and change highlight if required
    if (m_pCharacter != NULL)
    {
        size_t overLevel = c_dudLevel;
        size_t maxLevel = (m_pCharacter->ActiveBuild() != NULL)
                ? m_pCharacter->ActiveBuild()->Level()
                : 0;
        for (size_t level = 0; level < maxLevel; ++level)
        {
            if (m_levelRects[level].PtInRect(point))
            {
                overLevel = level;
                break;
            }
        }
        if (overLevel != m_highlightedLevelLine)
        {
            m_highlightedLevelLine = overLevel;
            Invalidate();
            if (m_selectedLevelLine >= 0 && m_selectedLevelLine < MAX_GAME_LEVEL)
            {
                m_lastNotifiedLevelLine = m_selectedLevelLine;
                // let the automatic feats view know about the selection change
                CWnd* pWnd = AfxGetApp()->m_pMainWnd;
                CMainFrame* pMainWnd = dynamic_cast<CMainFrame*>(pWnd);
                CAutomaticFeatsPane* pPane = dynamic_cast<CAutomaticFeatsPane*>(
                        pMainWnd->GetPaneView(RUNTIME_CLASS(CAutomaticFeatsPane)));
                pPane->PostMessage(UWM_UPDATE, m_lastNotifiedLevelLine, 0L); // wParam is level to display for
                CSkillsPane* pSkillsPane = dynamic_cast<CSkillsPane*>(
                        pMainWnd->GetPaneView(RUNTIME_CLASS(CSkillsPane)));
                pSkillsPane->PostMessage(UWM_UPDATE, m_lastNotifiedLevelLine, 0L); // wParam is level to display for
            }
            else if (m_highlightedLevelLine >= 0 && m_highlightedLevelLine < MAX_GAME_LEVEL)
            {
                m_lastNotifiedLevelLine = m_highlightedLevelLine;
                // let the automatic feats view know about the selection change
                CWnd* pWnd = AfxGetApp()->m_pMainWnd;
                CMainFrame* pMainWnd = dynamic_cast<CMainFrame*>(pWnd);
                CAutomaticFeatsPane* pPane = dynamic_cast<CAutomaticFeatsPane*>(
                        pMainWnd->GetPaneView(RUNTIME_CLASS(CAutomaticFeatsPane)));
                pPane->PostMessage(UWM_UPDATE, m_lastNotifiedLevelLine, 0L); // wParam is level to display for
                CSkillsPane* pSkillsPane = dynamic_cast<CSkillsPane*>(
                        pMainWnd->GetPaneView(RUNTIME_CLASS(CSkillsPane)));
                pSkillsPane->PostMessage(UWM_UPDATE, m_lastNotifiedLevelLine, 0L); // wParam is level to display for
            }
        }
        // hit check the mouse location and display feat tooltips if required
        if (m_pCharacter->ActiveBuild() != NULL)
        {
            HitCheckItem ht = HitCheck(point);
            if (ht.Type() == HT_Feat)
            {
                // mouse is over a feat, display tooltip if its a trained feat
                if (m_showingTip
                        && ht.Type() == m_tooltipItem.Type()
                        && ht.Level() == m_tooltipItem.Level()
                        && ht.Data() == m_tooltipItem.Data())
                {
                    // already showing the right tip, do nothing
                }
                else
                {
                    HideTip();
                    m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
                    // get the selected feat name (if there is one)
                    std::vector<FeatSlot> tfts = m_availableFeats[ht.Level()];
                    if (tfts.size() > ht.Data())
                    {
                        // if we have an actual trained feat, draw it
                        TrainedFeat tf = m_pCharacter->ActiveBuild()->GetTrainedFeat(
                                ht.Level(),
                                tfts[ht.Data()].FeatType());
                        std::string featName = tf.FeatName();
                        if (featName != "")
                        {
                            const Feat& feat = FindFeat(tf.FeatName());
                            // determine whether there is a feat swap warning if training at level 1
                            bool warn = false;
                            if (ht.Level() == 0
                                    && tfts[ht.Data()].FeatType() != Feat_Automatic
                                    && tfts[ht.Data()].FeatType() != Feat_Granted
                                    && featName != " No Selection")
                            {
                                warn = !m_pCharacter->ActiveBuild()->IsFeatTrainable(
                                        ht.Level(),
                                        tfts[ht.Data()].FeatType(),
                                        feat,
                                        false,
                                        true);
                            }
                            CPoint tipTopLeft(ht.Rect().left, ht.Rect().bottom);
                            CPoint tipAlternate(ht.Rect().left, ht.Rect().top);
                            ClientToScreen(&tipTopLeft);
                            ClientToScreen(&tipAlternate);
                            m_tooltip.SetOrigin(tipTopLeft, tipAlternate, false);
                            m_tooltip.SetFeatItem(*m_pCharacter->ActiveBuild(), &feat, warn, ht.Level(), false);
                            m_tooltip.Show();
                            m_showingTip = true;
                            m_tooltipItem = ht;
                            if (tf.HasAlternateFeatName())
                            {
                                CDC* pDC = GetDC();
                                CSize windowSize;
                                m_tooltip.GetWindowSize(pDC, &windowSize);
                                ReleaseDC(pDC);
                                const Feat& altfeat = FindFeat(tf.AlternateFeatName());
                                tipTopLeft += CPoint(0, windowSize.cy + 5);
                                tipAlternate -= CPoint(0, windowSize.cy + 5);
                                m_tooltip2.SetOrigin(tipTopLeft, tipAlternate, false);
                                m_tooltip2.SetFeatItem(*m_pCharacter->ActiveBuild(), &altfeat, false, ht.Level(), false);
                                m_tooltip2.Show();
                            }
                        }
                    }
                }
            }
            else if (ht.Type() == HT_LevelClass1
                    || ht.Type() == HT_LevelClass2
                    || ht.Type() == HT_LevelClass3)
            {
                // look up the selected class
                const LevelTraining& levelData = m_pCharacter->ActiveBuild()->LevelData(ht.Level());
                std::string expectedClass = levelData.HasClass() ? levelData.Class() : Class_Unknown;
                if (ht.Level() == 0)
                {
                    ::Race race = FindRace(m_pCharacter->ActiveBuild()->Race());
                    if (race.HasIconicClass())
                    {
                        expectedClass = race.IconicClass();
                    }
                }
                CPoint tipTopLeft(ht.Rect().left, ht.Rect().bottom);
                CPoint tipAlternate(ht.Rect().left, ht.Rect().top);
                ClientToScreen(&tipTopLeft);
                ClientToScreen(&tipAlternate);
                m_tooltip.SetOrigin(tipTopLeft, tipAlternate, false);
                m_tooltip.SetLevelItem(*m_pCharacter->ActiveBuild(), ht.Level(), &levelData, expectedClass);
                m_tooltip.Show();
                m_showingTip = true;
                m_tooltipItem = ht;
            }
            else if (ht.Type() == HT_Spell)
            {
                // mouse is over a spell slot, display tooltip if it has a selected spell
                if (m_showingTip
                        && ht.Type() == m_tooltipItem.Type()
                        && ht.Level() == m_tooltipItem.Level()
                        && ht.Data() == m_tooltipItem.Data())
                {
                    // already showing the right tip, do nothing
                }
                else
                {
                    HideTip();
                    m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
                    std::vector<LevelSpellSlot> slots = SpellSlotsForLevel(ht.Level());
                    if (ht.Data() < slots.size())
                    {
                        const LevelSpellSlot& slot = slots[ht.Data()];
                        Spell spell;
                        if (slot.spellName != "")
                        {
                            spell = FindClassSpellByName(
                                    m_pCharacter->ActiveBuild(),
                                    slot.className,
                                    slot.spellName);
                        }
                        else
                        {
                            // no spell trained in this slot
                            spell = FindSpellByName("No spell trained"); // special spell in the Spells.xml file
                            std::stringstream ss;
                            ss << "Click to train a Level " << slot.spellLevel
                                    << " " << slot.className << " spell";
                            spell.SetDescription(ss.str());
                        }
                        CPoint tipTopLeft(ht.Rect().left, ht.Rect().bottom);
                        CPoint tipAlternate(ht.Rect().left, ht.Rect().top);
                        ClientToScreen(&tipTopLeft);
                        ClientToScreen(&tipAlternate);
                        m_tooltip.SetOrigin(tipTopLeft, tipAlternate, false);
                        m_tooltip.SetSpell(
                                *m_pCharacter->ActiveBuild(),
                                &spell,
                                false,
                                (slot.spellName != "") ? slot.classLevel : 0);
                        m_tooltip.Show();
                        m_showingTip = true;
                        m_tooltipItem = ht;
                    }
                }
            }
            else
            {
                HideTip();
                m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
            }
        }
        // track the mouse so we know when it leaves our window
        TRACKMOUSEEVENT tme;
        tme.cbSize = sizeof(tme);
        tme.hwndTrack = m_hWnd;
        tme.dwFlags = TME_LEAVE;
        tme.dwHoverTime = 1;
        _TrackMouseEvent(&tme);
    }
    __super::OnMouseMove(nFlags, point);
}

void CFeatsClassControl::OnLButtonUp(UINT nFlags, CPoint point)
{
    UNREFERENCED_PARAMETER(nFlags);
    // so whether the user has clicked on a specific item
    GetCursorPos(&point);
    ScreenToClient(&point);
    HitCheckItem ht = HitCheck(point);
    switch (ht.Type())
    {
    case HT_None:
        // not on anything that can be interacted with
        break;
    case HT_LevelNumber:
        // set/toggle the class level selection
        if (m_selectedLevelLine != ht.Level())
        {
            m_selectedLevelLine = ht.Level();
        }
        else
        {
            // untoggle
            m_selectedLevelLine = c_dudLevel;
        }
        Invalidate();
        break;
    case HT_Class1:
        // show the class select drop list menu
        DoClass1();
        break;
    case HT_Class2:
        // show the class select drop list menu
        DoClass2();
        break;
    case HT_Class3:
        // show the class select drop list menu
        DoClass3();
        break;
    case HT_LevelClass1:
        if (m_pCharacter->ActiveBuild()->Class(0) == Class_Unknown && ht.Level() < MAX_CLASS_LEVEL)
        {
            DoClass1();
        }
        else
        {
            // set the class for this level if its not already this class
            SetClassLevel(m_pCharacter->ActiveBuild()->Class(0), ht.Level());
        }
        break;
    case HT_LevelClass2:
        if (m_pCharacter->ActiveBuild()->Class(1) == Class_Unknown && ht.Level() < MAX_CLASS_LEVEL)
        {
            DoClass2();
            if (m_pCharacter->ActiveBuild()->Class(1) != Class_Unknown)
            {
                // set the class for this level if its not already this class
                SetClassLevel(m_pCharacter->ActiveBuild()->Class(1), ht.Level());
            }
        }
        else
        {
            // set the class for this level if its not already this class
            SetClassLevel(m_pCharacter->ActiveBuild()->Class(1), ht.Level());
        }
        break;
    case HT_LevelClass3:
        if (m_pCharacter->ActiveBuild()->Class(2) == Class_Unknown && ht.Level() < MAX_CLASS_LEVEL)
        {
            DoClass3();
            if (m_pCharacter->ActiveBuild()->Class(2) != Class_Unknown)
            {
                // set the class for this level if its not already this class
                SetClassLevel(m_pCharacter->ActiveBuild()->Class(2), ht.Level());
            }
        }
        else
        {
            // set the class for this level if its not already this class
            SetClassLevel(m_pCharacter->ActiveBuild()->Class(2), ht.Level());
        }
        break;
    case HT_Feat:
        {
            m_featSelectItem = ht;
            std::vector<FeatSlot> tfts = m_availableFeats[ht.Level()];
            TrainedFeat tf = m_pCharacter->ActiveBuild()->GetTrainedFeat(
                    ht.Level(),
                    tfts[ht.Data()].FeatType());
            // get a list of the available feats at current level that the user can train
            std::vector<Feat> availableFeats = m_pCharacter->ActiveBuild()->TrainableFeats(
                    tfts[ht.Data()].FeatType(),
                    ht.Level(),
                    tf.FeatName());
            // include a "No Selection" feat, if > 1 feat in list
            // (i.e. user cannot un-train single feat selections)
            if (availableFeats.size() > 1
                    && tf.FeatName() != "")         // must already have a selection also
            {
                Feat feat(" No Selection",     // space causes to appear at top of list
                        "Clears the current feat selection",
                        "NoSelection");
                availableFeats.push_back(feat);
            }
            std::sort(availableFeats.begin(), availableFeats.end());

            // lock the window to stop flickering while updates are done
            m_featSelector.LockWindowUpdate();
            m_featSelector.SetImageList(NULL);
            m_featSelector.ResetContent();
            m_featSelector.SetImageList(&Feat::FeatImageList());

            // now add the feat names to the combo control
            int sel = CB_ERR;
            std::vector<Feat>::iterator it = availableFeats.begin();
            while (it != availableFeats.end())
            {
                const Feat& foundFeat = FindFeat((*it).Name());
                int featImageIndex = foundFeat.FeatImageIndex();
                size_t pos = m_featSelector.AddString((*it).Name().c_str());
                m_featSelector.SetItemData(pos, featImageIndex);
                if (tf.FeatName() == (*it).Name())
                {
                    sel = pos;
                }
                ++it;
            }
            m_bAlternateFeat = false;
            m_featSelector.SetCurSel(sel);
            m_featSelector.UnlockWindowUpdate();
            m_featSelector.SetCanRemoveItems();
            // position the drop list combo over the feat selection position
            CRect comboRect(ht.Rect());
            comboRect.bottom = ht.Rect().bottom + (32 * c_NumComboItems) + ::GetSystemMetrics(SM_CYBORDER) * 4;   // 20 items visible in drop list (32 pixels each)
            HMONITOR hMonitor = MonitorFromPoint(comboRect.TopLeft(), MONITOR_DEFAULTTONEAREST);
            MONITORINFOEX monitorInfo;
            memset(&monitorInfo, 0, sizeof(MONITORINFOEX));
            monitorInfo.cbSize = sizeof(MONITORINFOEX);
            GetMonitorInfo(hMonitor, &monitorInfo);
            CRect monitorSize(monitorInfo.rcWork);
            if (monitorSize.bottom - comboRect.bottom < 0)
            {
                // combo drop list will be placed above the main control
                // make sure that the drop list size will fit above us
                int multipleAbove = (comboRect.top - ::GetSystemMetrics(SM_CYBORDER) * 2) / 32 - 2;
                int multipleBelow = (monitorSize.bottom - ht.Rect().bottom - ::GetSystemMetrics(SM_CYBORDER) * 4) / 32 - 2;
                int multipleMax = max(multipleAbove, multipleBelow);
                if (multipleMax < c_NumComboItems)
                {
                    comboRect.bottom = ht.Rect().bottom + (32 * multipleMax) + ::GetSystemMetrics(SM_CYBORDER) * 4;
                }
            }
            m_featSelector.MoveWindow(comboRect);
            m_featSelector.SetCurSel(sel);
            m_featSelector.SetDroppedWidth(350); // wider to show extra text
            // set control visible to the user
            m_featSelector.ShowWindow(SW_SHOW);
            m_featSelector.SetFocus();
            m_featSelector.ShowDropDown();
        }
        break;
    case HT_Spell:
        ShowSpellSelector(ht);
        break;
    }
}

void CFeatsClassControl::ShowSpellSelector(const HitCheckItem& ht)
{
    // show a drop list of the spells that can be selected for this spell slot
    Build* pBuild = m_pCharacter->ActiveBuild();
    std::vector<LevelSpellSlot> slots = SpellSlotsForLevel(ht.Level());
    if (pBuild != NULL && ht.Data() < slots.size())
    {
        m_spellSelectSlot = slots[ht.Data()];
        bool bShowUnavailable = m_pCharacter->ShowUnavailable();
        const ::Class& c = FindClass(m_spellSelectSlot.className);
        std::list<Spell> spells = c.Spells(pBuild, m_spellSelectSlot.spellLevel, false);

        // lock the window to stop flickering while updates are done
        m_spellSelector.LockWindowUpdate();
        m_spellSelector.SetImageList(NULL);
        m_spellSelector.ResetContent();
        m_spellSelector.SetImageList(&SpellImages());

        // now add the spell names to the combo control
        int sel = CB_ERR;   // assume no selection
        for (auto&& it : spells)
        {
            if (it.Name() == m_spellSelectSlot.spellName
                    || !pBuild->IsSpellTrained(m_spellSelectSlot.className, it.Name()))
            {
                if (!IsInIgnoreList(it.Name()) || g_bShowIgnoredItems || bShowUnavailable)
                {
                    size_t pos = m_spellSelector.AddString(it.Name().c_str());
                    m_spellSelector.SetItemData(pos, it.IconIndex());
                    if (it.Name() == m_spellSelectSlot.spellName)
                    {
                        // this is the default selection in the combo
                        sel = pos;
                    }
                }
            }
        }
        m_spellSelector.UnlockWindowUpdate();
        HideTip();
        // position the drop list combo under the spell slot being trained
        CRect comboRect(ht.Rect());
        comboRect += CPoint(0, ht.Rect().Height());
        comboRect.right = comboRect.left + 250;
        comboRect.bottom = comboRect.top + 960;   // 20 items visible in drop list
        m_spellSelector.MoveWindow(comboRect);
        m_spellSelector.SetCurSel(sel);
        m_spellSelector.SetDroppedWidth(350); // wider to show extra text
        // set control visible to the user
        m_spellSelector.ShowWindow(SW_SHOW);
        m_spellSelector.SetFocus();
        m_spellSelector.ShowDropDown();
    }
}

void CFeatsClassControl::OnMButtonUp(UINT nFlags, CPoint point)
{
    UNREFERENCED_PARAMETER(nFlags);
    // the middle button allows selection of an alternate feat only
    // for a previously trained feat
    GetCursorPos(&point);
    ScreenToClient(&point);
    HitCheckItem ht = HitCheck(point);
    if (ht.Type() == HT_Feat)
    {
        std::vector<FeatSlot> tfts = m_availableFeats[ht.Level()];
        TrainedFeat tf = m_pCharacter->ActiveBuild()->GetTrainedFeat(
            ht.Level(),
            tfts[ht.Data()].FeatType());
        if (tf.FeatName() != "")
        {
            m_featSelectItem = ht;
            // get a list of the available feats at current level that the user can train
            std::vector<Feat> availableFeats = m_pCharacter->ActiveBuild()->TrainableFeats(
                tfts[ht.Data()].FeatType(),
                ht.Level(),
                tf.FeatName());
            // include a "No Selection" feat, if > 1 feat in list
            // (i.e. user cannot un-train single feat selections)
            if (availableFeats.size() > 1
                && tf.FeatName() != "")         // must already have a selection also
            {
                Feat feat(" No Selection",     // space causes to appear at top of list
                    "Clears the current feat selection",
                    "NoSelection");
                availableFeats.push_back(feat);
            }
            std::sort(availableFeats.begin(), availableFeats.end());

            // lock the window to stop flickering while updates are done
            m_featSelector.LockWindowUpdate();
            m_featSelector.SetImageList(NULL);
            m_featSelector.ResetContent();
            m_featSelector.SetImageList(&Feat::FeatImageList());

            // now add the feat names to the combo control
            int sel = CB_ERR;
            std::vector<Feat>::iterator it = availableFeats.begin();
            while (it != availableFeats.end())
            {
                const Feat& foundFeat = FindFeat((*it).Name());
                int featImageIndex = foundFeat.FeatImageIndex();
                size_t pos = m_featSelector.AddString((*it).Name().c_str());
                m_featSelector.SetItemData(pos, featImageIndex);
                if (tf.FeatName() == (*it).Name())
                {
                    sel = pos;
                }
                ++it;
            }
            m_bAlternateFeat = true;
            m_featSelector.SetCurSel(sel);
            m_featSelector.UnlockWindowUpdate();
            // position the drop list combo over the feat selection position
            CRect comboRect(ht.Rect());
            comboRect.bottom = comboRect.top + 960;   // 20 items visible in drop list
            m_featSelector.MoveWindow(comboRect);
            m_featSelector.SetCurSel(sel);
            m_featSelector.SetDroppedWidth(350); // wider to show extra text
            // set control visible to the user
            m_featSelector.ShowWindow(SW_SHOW);
            m_featSelector.SetFocus();
            m_featSelector.ShowDropDown();
        }
    }
}

void CFeatsClassControl::OnRButtonUp(UINT nFlags, CPoint point)
{
    UNREFERENCED_PARAMETER(nFlags);
    GetCursorPos(&point);
    ScreenToClient(&point);
    HitCheckItem ht = HitCheck(point);
    if (ht.Level() >= 0
            && ht.Level() < MAX_CLASS_LEVEL
            && ht.Type() != HT_None
            && ht.Type() != HT_Feat
            && ht.Type() != HT_Spell)
    {
        // yes, we can display a pop up menu
        m_bMenuDisplayed = true;
        ClientToScreen(&point);
        CMenu menu;
        menu.LoadMenu(IDR_POPUP_MOVECLASS);
        CMenu* pMenu = menu.GetSubMenu(0);
        Build* pBuild = m_pCharacter->ActiveBuild();
        // enable / disable move up/down for multiple steps
        std::string c1 = pBuild->LevelData(ht.Level()).HasClass()
                ? pBuild->LevelData(ht.Level()).Class()
                : Class_Unknown;
        m_highlightedLevelLine = ht.Level();    // keep original line highlighted
        m_alternateHighlightedLevelLine = c_dudLevel;
        Invalidate();
        CWinAppEx* pApp = dynamic_cast<CWinAppEx*>(AfxGetApp());
        UINT sel = pApp->GetContextMenuManager()->TrackPopupMenu(
                pMenu->GetSafeHmenu(),
                point.x,
                point.y,
                AfxGetMainWnd());
        m_bMenuDisplayed = false;
        if (sel != 0)
        {
            if (sel >= ID_MOVECLASS_UP1 && sel <= ID_MOVECLASS_UP19)
            {
                int targetLevel = ht.Level() - (sel - ID_MOVECLASS_UP1 + 1);
                // ht.Level() < MAX_CLASS_LEVEL already checked above, levels
                // above MAX_CLASS_LEVEL are always fixed class types
                if (targetLevel >= 0
                        && pBuild->ClassAtLevel(targetLevel) != c1)
                {
                    pBuild->MoveClass(ht.Level(), targetLevel);
                }
            }
            else if (sel >= ID_MOVECLASS_DOWN1 && sel <= ID_MOVECLASS_DOWN19)
            {
                size_t targetLevel = ht.Level() + (sel - ID_MOVECLASS_DOWN1 + 1);
                // can never move beyond the last class level
                if (targetLevel < MAX_CLASS_LEVEL
                        && pBuild->ClassAtLevel(targetLevel) != c1)
                {
                    pBuild->MoveClass(ht.Level(), targetLevel);
                }
            }
            m_alternateHighlightedLevelLine = c_dudLevel;
            SetupControl();
        }
    }
    else if (ht.Type() == HT_Feat)
    {
        std::vector<FeatSlot> tfts = m_availableFeats[ht.Level()];
        TrainedFeat tf = m_pCharacter->ActiveBuild()->GetTrainedFeat(
                ht.Level(),
                tfts[ht.Data()].FeatType());
        if (tf.FeatName() != "")
        {
            // Revoke this Feat selection
            m_pCharacter->ActiveBuild()->TrainFeat(
                " No Selection",
                tfts[ht.Data()].FeatType(),
                ht.Level());
            HideTip();
        }
    }
    else if (ht.Type() == HT_Spell)
    {
        std::vector<LevelSpellSlot> slots = SpellSlotsForLevel(ht.Level());
        if (ht.Data() < slots.size()
                && slots[ht.Data()].spellName != "")
        {
            // revoke the spell selected in this slot
            HideTip();
            m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
            m_pCharacter->ActiveBuild()->RevokeSpell(
                    slots[ht.Data()].className,
                    slots[ht.Data()].spellLevel,
                    slots[ht.Data()].spellName,
                    false);
        }
        else
        {
            // cannot revoke an empty spell slot
            MessageBeep(MB_ICONEXCLAMATION);
        }
    }
}

HitCheckItem CFeatsClassControl::HitCheck(const CPoint& mouse) const
{
    static HitCheckItem noHit(HT_None, CRect(0, 0, 0, 0), 0, 0);
    for (size_t i = 0; i < m_hitChecks.size(); ++i)
    {
        if (m_hitChecks[i].PointInRect(mouse))
        {
            return m_hitChecks[i];
        }
    }
    return noHit;
}

void CFeatsClassControl::DoClass1()
{
    if (m_pCharacter != NULL)
    {
        // build the menu of classes that can be selected
        std::string type1 = m_pCharacter->ActiveBuild()->Class1();
        std::string type2 = m_pCharacter->ActiveBuild()->Class2();
        std::string type3 = m_pCharacter->ActiveBuild()->Class3();
        int sel = DoClassContextMenu(
                CPoint(m_classRects[0].left, m_classRects[0].bottom),
                type1,
                type2,
                type3);
        if (sel >= 0)
        {
            const std::list<Class>& classes = Classes();
            std::list<Class>::const_iterator cci = classes.begin();
            std::advance(cci, sel);
            std::string ct = (*cci).Name();
            if (ct != type1)
            {
                m_pCharacter->ActiveBuild()->SetClass1(ct);
                SetupControl();
            }
        }
    }
}

void CFeatsClassControl::DoClass2()
{
    if (m_pCharacter != NULL)
    {
        // build the menu of classes that can be selected
        std::string type1 = m_pCharacter->ActiveBuild()->Class1();
        std::string type2 = m_pCharacter->ActiveBuild()->Class2();
        std::string type3 = m_pCharacter->ActiveBuild()->Class3();
        int sel = DoClassContextMenu(
                CPoint(m_classRects[1].left, m_classRects[1].bottom),
                type2,
                type1,
                type3);
        if (sel >= 0)
        {
            const std::list<Class>& classes = Classes();
            std::list<Class>::const_iterator cci = classes.begin();
            std::advance(cci, sel);
            std::string ct = (*cci).Name();
            if (ct != type2)
            {
                m_pCharacter->ActiveBuild()->SetClass2(ct);
                SetupControl();
            }
        }
    }
}

void CFeatsClassControl::DoClass3()
{
    if (m_pCharacter != NULL)
    {
        // build the menu of classes that can be selected
        std::string type1 = m_pCharacter->ActiveBuild()->Class1();
        std::string type2 = m_pCharacter->ActiveBuild()->Class2();
        std::string type3 = m_pCharacter->ActiveBuild()->Class3();
        int sel = DoClassContextMenu(
                CPoint(m_classRects[2].left, m_classRects[2].bottom),
                type3,
                type1,
                type2);
        if (sel >= 0)
        {
            const std::list<Class>& classes = Classes();
            std::list<Class>::const_iterator cci = classes.begin();
            std::advance(cci, sel);
            std::string ct = (*cci).Name();
            if (ct != type3)
            {
                m_pCharacter->ActiveBuild()->SetClass3(ct);
                SetupControl();
            }
        }
    }
}

int CFeatsClassControl::DoClassContextMenu(
        CPoint menuPos,
        const std::string& original,
        const std::string& exclude1,
        const std::string& exclude2)
{
    CMenu menu;
    menu.CreatePopupMenu();
    const std::list<Class>& classes = Classes();
    std::string baseClass1 = FindClass(exclude1).GetBaseClass();
    std::string baseClass2 = FindClass(exclude2).GetBaseClass();
    std::list<Class>::const_iterator cci = classes.begin();
    size_t ci = 0;
    while (cci != classes.end())
    {
        if (false == (*cci).HasNotHeroic())
        {
            // show all classes in the drop list, with classes disabled
            // if not selectable due to alignment
            CString className;
            if ((*cci).HasBaseClass())
            {
                className = "  ";   // indent archetype classes slightly
            }
            className += (*cci).Name().c_str();
            std::string baseClassName = (*cci).GetBaseClass();
            bool bAlignmentRestricted = !(*cci).CanTrainClass(m_pCharacter->ActiveBuild()->Alignment());
            // ensure ui allows switch of base types in same selection
            bool bClassArchetypeRestricted = (baseClassName == baseClass1 || baseClassName == baseClass2);
            if ((*cci).Name() != exclude1
                && (*cci).Name() != exclude2
                || (*cci).Name() == Class_Unknown)
            {
                // this class is selectable
                if (className == original.c_str())
                {
                    menu.AppendMenu(
                        MF_STRING | MF_CHECKED,
                        ID_CLASS_PROMPT1 + ci,
                        className);
                }
                else
                {
                    if (bAlignmentRestricted)
                    {
                        // add text to class name to show why it cannot be selected
                        className += " (Wrong Alignment)";
                        menu.AppendMenu(
                            MF_STRING | MF_DISABLED,
                            ID_CLASS_PROMPT1 + ci,
                            className);
                    }
                    else if (bClassArchetypeRestricted && (*cci).Name() != Class_Unknown)
                    {
                        // add text to class name to show why it cannot be selected
                        className += " (Archetype Restricted)";
                        menu.AppendMenu(
                            MF_STRING | MF_DISABLED,
                            ID_CLASS_PROMPT1 + ci,
                            className);
                    }
                    else
                    {
                        menu.AppendMenu(
                            MF_STRING,
                            ID_CLASS_PROMPT1 + ci,
                            className);
                    }
                }
            }
        }
        ++cci;
        ++ci;
        if (ci == 1)
        {
            // separator after "Unknown" class
            menu.AppendMenu(
                    MF_SEPARATOR,
                    0,
                    (LPCTSTR)NULL);
        }
    }
    ClientToScreen(&menuPos);
    CWinAppEx* pApp = dynamic_cast<CWinAppEx*>(AfxGetApp());
    int sel = pApp->GetContextMenuManager()->TrackPopupMenu(
            menu.GetSafeHmenu(),
            menuPos.x,
            menuPos.y,
            this);
    if (sel != 0)
    {
        sel -= ID_CLASS_PROMPT1;
    }
    else
    {
        sel = -1;       // cancelled
    }
    return sel;
}

//void CFeatsClassControl::UpdateClassChoiceChanged(Character* charData)
//{
//    if (!m_bUpdatePending)
//    {
//        PostMessage(UWM_UPDATE, 0, 0L);
//        m_bUpdatePending = true;
//    }
//}

//void CFeatsClassControl::UpdateClassChanged(
//        Character* charData,
//        ClassType classFrom,
//        ClassType classTo,
//        size_t level)
//{
//    if (!m_bUpdatePending)
//    {
//        PostMessage(UWM_UPDATE, 0, 0L);
//        m_bUpdatePending = true;
//    }
//}

void CFeatsClassControl::UpdateFeatTrained(
        Build*,
        const std::string&)
{
    Invalidate();
}

void CFeatsClassControl::UpdateFeatRevoked(
        Build*,
        const std::string&)
{
    Invalidate();
}

void CFeatsClassControl::UpdateAbilityValueChanged(Build*, AbilityType ability)
{
    UNREFERENCED_PARAMETER(ability);
    Invalidate();       // ability values have changed
}

void CFeatsClassControl::UpdateBuildAutomaticFeatsChanged(Build*, size_t level)
{
    if (level == m_lastNotifiedLevelLine)
    {
        // let the automatic feats view know about the selection change
        CWnd* pWnd = AfxGetApp()->m_pMainWnd;
        CMainFrame* pMainWnd = dynamic_cast<CMainFrame*>(pWnd);
        CAutomaticFeatsPane* pPane = dynamic_cast<CAutomaticFeatsPane*>(
                pMainWnd->GetPaneView(RUNTIME_CLASS(CAutomaticFeatsPane)));
        pPane->PostMessage(UWM_UPDATE, m_lastNotifiedLevelLine, 0L); // wParam is level to display for
    }
}

LRESULT CFeatsClassControl::UpdateControl(WPARAM, LPARAM)
{
    SetupControl();
    Invalidate();
    m_bUpdatePending = false;
    return 0;
}

void CFeatsClassControl::SetClassLevel(const std::string& ct, size_t level)
{
    if (level < MAX_CLASS_LEVEL)
    {
        if (!m_pCharacter->ActiveBuild()->LevelData(level).HasClass()
                || m_pCharacter->ActiveBuild()->LevelData(level).Class() != ct)
        {
            m_pCharacter->ActiveBuild()->SetClass(level, ct);
            // ensure class tooltip updates
            HideTip();
            m_tooltipItem = HitCheckItem(HT_None, CRect(0, 0, 0, 0), 0, 0);
        }
    }
    else
    {
        ::MessageBeep(MB_OK);
    }
}

void CFeatsClassControl::OnFeatSelectOk()
{
    HideTip();
    // feat selection complete
    m_featSelector.ShowWindow(SW_HIDE); // hide control
    int sel = m_featSelector.GetCurSel();
    if (sel != CB_ERR)
    {
        // user has selected a feat, train it!
        std::vector<FeatSlot> tfts = m_availableFeats[m_featSelectItem.Level()];
        CString featName;
        m_featSelector.GetLBText(sel, featName);
        Feat feat = FindFeat((LPCTSTR)featName);
        if (m_bAlternateFeat)
        {
            // just train it
            m_pCharacter->ActiveBuild()->TrainAlternateFeat(
                (LPCTSTR)featName,
                tfts[m_featSelectItem.Data()].FeatType(),
                m_featSelectItem.Level());
            Invalidate();
        }
        else
        {
            if (m_pCharacter->ShowUnavailable() && featName != " No Selection")
            {
                // need to evaluate the feat properly
                m_pCharacter->ToggleShowUnavailable();
                if (m_pCharacter->ActiveBuild()->IsFeatTrainable(
                            m_featSelectItem.Level(),
                            tfts[m_featSelectItem.Data()].FeatType(),
                            feat,
                            true,
                            false,
                            true))
                {
                    m_pCharacter->ActiveBuild()->TrainFeat(
                        (LPCTSTR)featName,
                        tfts[m_featSelectItem.Data()].FeatType(),
                        m_featSelectItem.Level());
                }
                else
                {
                    // tried to select an untrainable feat
                    ::MessageBeep(MB_OK);
                }
                // restore
                m_pCharacter->ToggleShowUnavailable();
            }
            else
            {
                // just train it
                m_pCharacter->ActiveBuild()->TrainFeat(
                    (LPCTSTR)featName,
                    tfts[m_featSelectItem.Data()].FeatType(),
                    m_featSelectItem.Level());
            }
        }
    }
}

void CFeatsClassControl::OnFeatSelectCancel()
{
    // spell selection aborted, just hide the control
    m_featSelector.ShowWindow(SW_HIDE);
    HideTip();
}

void CFeatsClassControl::OnSpellSelectOk()
{
    // spell selection complete
    m_spellSelector.ShowWindow(SW_HIDE); // hide control
    int sel = m_spellSelector.GetCurSel();
    if (sel != CB_ERR)
    {
        CString sname;
        m_spellSelector.GetLBText(sel, sname);
        std::string spellName = (LPCTSTR)sname;
        if (spellName != m_spellSelectSlot.spellName)
        {
            Build* pBuild = m_pCharacter->ActiveBuild();
            // revoke any previous spell selection this selection is replacing
            if (m_spellSelectSlot.spellName != "")
            {
                pBuild->RevokeSpell(
                        m_spellSelectSlot.className,
                        m_spellSelectSlot.spellLevel,
                        m_spellSelectSlot.spellName,
                        false);
            }
            // now train this spell selection in this slots class level
            pBuild->TrainSpell(
                    m_spellSelectSlot.className,
                    m_spellSelectSlot.spellLevel,
                    spellName,
                    m_spellSelectSlot.classLevel);
        }
    }
    HideTip();
    Invalidate();
}

void CFeatsClassControl::OnSpellSelectCancel()
{
    // spell selection aborted, just hide the control
    m_spellSelector.ShowWindow(SW_HIDE);
    HideTip();
}

LRESULT CFeatsClassControl::OnHoverComboBox(WPARAM wParam, LPARAM lParam)
{
    // wParam = selected index
    // lParam = control ID
    if (m_showingTip)
    {
        m_tooltip.Hide();
        m_tooltip2.Hide();
    }
    if (lParam == IDC_COMBO_SPELLSELECT)
    {
        // hovering over an item in the spell selection drop list
        CString spellName;
        m_spellSelector.GetLBText(wParam, spellName);
        if (!spellName.IsEmpty())
        {
            CRect rctWindow;
            m_spellSelector.GetWindowRect(&rctWindow);
            rctWindow.right = rctWindow.left + m_spellSelector.GetDroppedWidth();
            // tip is shown to the left or the right of the combo box
            CPoint tipTopLeft(rctWindow.left, rctWindow.top);
            CPoint tipAlternate(rctWindow.right, rctWindow.top);
            Spell spell = FindClassSpellByName(
                    m_pCharacter->ActiveBuild(),
                    m_spellSelectSlot.className,
                    (LPCTSTR)spellName);
            m_tooltip.SetOrigin(tipTopLeft, tipAlternate, true);
            m_tooltip.SetSpell(*m_pCharacter->ActiveBuild(), &spell, false);
            m_tooltip.Show();
            m_showingTip = true;
        }
    }
    else if (wParam >= 0)
    {
        // we have a selection, get the feats name
        CString featName;
        m_featSelector.GetLBText(wParam, featName);
        if (!featName.IsEmpty())
        {
            CRect rctWindow;
            m_featSelector.GetWindowRect(&rctWindow);
            rctWindow.right = rctWindow.left + m_featSelector.GetDroppedWidth();
            std::vector<FeatSlot> tfts = m_availableFeats[m_featSelectItem.Level()];
            // tip is shown to the left or the right of the combo box
            const Feat& feat = FindFeat((LPCTSTR)featName);
            CPoint tipTopLeft(rctWindow.left, rctWindow.top);
            CPoint tipAlternate(rctWindow.right, rctWindow.top);
            bool warn = false;
            if (m_featSelectItem.Level() == 0
                    && tfts[m_featSelectItem.Data()].FeatType() != Feat_Automatic
                    && tfts[m_featSelectItem.Data()].FeatType() != Feat_Granted
                    && featName != " No Selection")
            {
                warn = !m_pCharacter->ActiveBuild()->IsFeatTrainable(
                        m_featSelectItem.Level(),
                        tfts[m_featSelectItem.Data()].FeatType(),
                        feat,
                        false,
                        false);
            }
            m_tooltip.SetOrigin(tipTopLeft, tipAlternate, true);
            m_tooltip.SetFeatItem(
                    *m_pCharacter->ActiveBuild(),
                    &feat,
                    warn,
                    m_featSelectItem.Level(),
                    false);
            m_tooltip.Show();
            m_showingTip = true;
        }
    }
    return 0;
}

void CFeatsClassControl::HideTip()
{
    // tip not shown if not over a tip item
    if (m_tipCreated && m_showingTip)
    {
        m_tooltip.Hide();
        m_tooltip2.Hide();
        m_showingTip = false;
    }
}

void CFeatsClassControl::UpdateActiveBuildChanged(Character* pCharacter)
{
    SetCharacter(pCharacter);
}

void CFeatsClassControl::UpdateAbilityTomeChanged(Life*, AbilityType)
{
    Invalidate();   // numbers in columns will have changed
}

void CFeatsClassControl::UpdateRaceChanged(Life*, const std::string&)
{
    SetupControl();
}

void CFeatsClassControl::UpdateBuildLevelChanged(Build*)
{
    SetupControl();
}

void CFeatsClassControl::UpdateClassChanged(
        Build*,
        const std::string&,
        const std::string&,
        size_t)
{
    SetupControl();
}

void CFeatsClassControl::UpdateSpellTrained(Build*, const TrainedSpell&)
{
    Invalidate();   // spell slot icons have changed
}

void CFeatsClassControl::UpdateSpellRevoked(Build*, const TrainedSpell&)
{
    Invalidate();   // spell slot icons have changed
}

LRESULT CFeatsClassControl::OnToggleFeatIgnore(WPARAM wParam, LPARAM lParam)
{
    // wParam = index of clicked item
    // lParam = (CString*)name of feat
    int selection = static_cast<int>(wParam);
    CString* pFeatName = static_cast<CString*>((void*)lParam);
    std::string featName = (LPCTSTR)(*pFeatName);
    if (!g_bShowIgnoredItems && !IsInIgnoreList(featName))
    {
        // the message can come from either the feat or spell drop list
        if (m_spellSelector.IsWindowVisible())
        {
            m_spellSelector.DeleteString(selection);
        }
        else
        {
            m_featSelector.DeleteString(selection);
        }
    }
    if (IsInIgnoreList(featName))
    {
        RemoveFromIgnoreList(featName);
    }
    else
    {
        AddToIgnoreList(featName);
    }
    return 0;
}

void CFeatsClassControl::ToggleSpell()
{
    m_bToggleSpell = !m_bToggleSpell;
    // displayed columns have changed, which changes the required width
    SetupControl();     // causes a resize and redraw
}

bool CFeatsClassControl::HasToggleSpell()
{
    return m_bToggleSpell;
}

void CFeatsClassControl::MenuSelect(UINT uID)
{
    if (uID >= ID_MOVECLASS_DOWN1 && uID <= ID_MOVECLASS_DOWN19)
    {
        UINT change = uID - ID_MOVECLASS_DOWN1 + 1;
        m_alternateHighlightedLevelLine = m_highlightedLevelLine + change;
        Invalidate(); // display highlight has changed
    }
    else if (uID >= ID_MOVECLASS_UP1 && uID <= ID_MOVECLASS_UP19)
    {
        UINT change = uID - ID_MOVECLASS_UP1 + 1;
        m_alternateHighlightedLevelLine = m_highlightedLevelLine - change;
        Invalidate(); // display highlight has changed
    }
    else
    {
        m_alternateHighlightedLevelLine = c_dudLevel;
    }
}

void CFeatsClassControl::OnMoveClassDown(CCmdUI* pCmdUI)
{
    Build* pBuild = m_pCharacter->ActiveBuild();
    size_t i = pCmdUI->m_nID;
    bool enable = false;
    size_t targetLevel = m_highlightedLevelLine + (i - ID_MOVECLASS_DOWN1 + 1);
    // can never move beyond the last class level
    if (m_highlightedLevelLine < MAX_CLASS_LEVEL
            && targetLevel < MAX_CLASS_LEVEL)
    {
        std::string c1 = pBuild->LevelData(m_highlightedLevelLine).HasClass()
                ? pBuild->LevelData(m_highlightedLevelLine).Class()
                : Class_Unknown;
        std::string c2 = pBuild->LevelData(targetLevel).HasClass()
                ? pBuild->LevelData(targetLevel).Class()
                : Class_Unknown;
        enable = (c1 != c2);
    }
    pCmdUI->Enable(enable);
}

void CFeatsClassControl::OnMoveClassUp(CCmdUI* pCmdUI)
{
    Build* pBuild = m_pCharacter->ActiveBuild();
    size_t i = pCmdUI->m_nID;
    bool enable = false;
    int targetLevel = m_highlightedLevelLine - (i - ID_MOVECLASS_UP1 + 1);
    // only the first MAX_CLASS_LEVEL levels can be moved, levels above
    // that are always fixed class types
    if (m_highlightedLevelLine < MAX_CLASS_LEVEL
            && targetLevel >= 0
            && m_highlightedLevelLine > (size_t)targetLevel)
    {
        // this is a possible move
        std::string c1 = pBuild->LevelData(m_highlightedLevelLine).HasClass()
                ? pBuild->LevelData(m_highlightedLevelLine).Class()
                : Class_Unknown;
        std::string c2 = pBuild->LevelData(targetLevel).HasClass()
                ? pBuild->LevelData(targetLevel).Class()
                : Class_Unknown;
        enable = (c1 != c2);
    }
    pCmdUI->Enable(enable);
}
