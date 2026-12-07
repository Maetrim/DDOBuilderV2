// InfoTipItem.h
//
#pragma once
#include <vector>
#include "Spell.h"

class Build;
class EnhancementSelection;
class EnhancementTreeItem;
class Requirements;
class SetBonus;

class InfoTipItem
{
public:
    InfoTipItem(HWND hwnd);
    virtual ~InfoTipItem();

    virtual CSize Measure(CDC* pDC) = 0;
    virtual void Draw(CDC* pDC, const CRect& rect) = 0;
    CSize Size() const;
protected:
    HWND m_hwnd;
    CSize m_requiredSize;
    static bool s_bFontsCreated;
    static CFont s_standardFont;
    static CFont s_boldFont;
    static CFont s_smallFont;
};

class InfoTipItem_Header :
    public InfoTipItem
{
public:
    InfoTipItem_Header(HWND hwnd) : InfoTipItem(hwnd) {};
    virtual ~InfoTipItem_Header() {};

    bool LoadIcon(const std::string& path, const std::string& filename, bool bReportError);
    void IconFromImageList(CImageList& il, int index);
    void SetTitle(const CString& strTitle);
    void SetTitle2(const CString& strTitle2);
    void SetCost(const CString& strCost);
    void SetRank(const CString& strRank);

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC *pDC, const CRect& rect) override;
private:
    CImage m_image;
    CString m_title;
    CString m_title2;
    CString m_cost;
    CString m_ranks;
};

class InfoTipItem_SLAHeader :
    public InfoTipItem
{
public:
    InfoTipItem_SLAHeader(int nCasterLevel, int nCharges, int nRecharge) :
            InfoTipItem(NULL),
            m_nCasterLevel(nCasterLevel),
            m_nCharges(nCharges),
            m_nRecharge(nRecharge) {};
    virtual ~InfoTipItem_SLAHeader() {};

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC* pDC, const CRect& rect) override;
private:
    int m_nCasterLevel;
    int m_nCharges;
    int m_nRecharge;
};

class InfoTipItem_Requirements :
    public InfoTipItem
{
public:
    InfoTipItem_Requirements() :
            InfoTipItem(NULL),
            m_activeColour(RGB(0, 128, 0) ),
            m_inactiveColour(RGB(255, 0, 0)){};
    virtual ~InfoTipItem_Requirements() {};

    void AddRequirement(const CString& text, bool bMet);
    void CreateRequirementsStrings(
            const Build& build,
            const EnhancementTreeItem* pItem,
            size_t spentInTree);

    void CreateRequirementsStrings(
            const Build& build,
            const EnhancementTreeItem* pItem,
            const EnhancementSelection* pSelection,
            size_t spentInTree);

    void SetColour(COLORREF inactive, COLORREF active);

    void CreateRequirementsStrings(const Build& build, const Requirements& req);

    void CreateSetBonusStrings(const SetBonus& setBonus, size_t numStacks);

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC *pDC, const CRect& rect) override;
private:
    std::vector<CString> m_requirements;
    std::vector<bool> m_bRequirementMet;
    COLORREF m_activeColour;
    COLORREF m_inactiveColour;
};

class InfoTipItem_MultilineText :
    public InfoTipItem
{
public:
    InfoTipItem_MultilineText() : InfoTipItem(NULL), m_bHighlightRank(false), m_rankIndex(0), m_bColourTags(false) {};
    virtual ~InfoTipItem_MultilineText() {};

    void SetText(const CString& text);
    // for enhancement descriptions: within any "[a/b/c]" entry in the text
    // the entry for the given number of trained ranks is drawn in bold red
    // (0 ranks highlights the first entry)
    void SetRankHighlight(size_t ranksTrained);
    // for enhancement descriptions: text between {colour=#RGB} or
    // {colour=#RRGGBB} and {/colour} is drawn in that colour (tags not shown)
    void EnableColourTags();

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC *pDC, const CRect& rect) override;
private:
    struct TextSegment
    {
        CString text;
        bool bBold;
        bool bHasColour;
        COLORREF colour;
    };
    bool UseSegments() const;
    void SplitIntoLines(std::vector<CString>* lines) const;
    void SplitLineIntoSegments(
            const CString& line,
            bool* pInColour,
            COLORREF* pColour,
            std::vector<TextSegment>* segments) const;
    void AddRun(
            const CString& text,
            bool bHasColour,
            COLORREF colour,
            std::vector<TextSegment>* segments) const;
    void AddRankSegments(
            const CString& text,
            bool bHasColour,
            COLORREF colour,
            std::vector<TextSegment>* segments) const;
    CString m_text;
    bool m_bHighlightRank;
    size_t m_rankIndex;
    bool m_bColourTags;
};

class InfoTipItem_BuffDescription :
    public InfoTipItem
{
public:
    InfoTipItem_BuffDescription(const CString& text) : InfoTipItem(NULL), m_text(text) {};
    virtual ~InfoTipItem_BuffDescription() {};

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC* pDC, const CRect& rect) override;
private:
    CString m_text;
};

class InfoTipItem_DC :
    public InfoTipItem
{
public:
    InfoTipItem_DC() : InfoTipItem(NULL) {};
    virtual ~InfoTipItem_DC() {};

    void SetText(const CString& text);

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC *pDC, const CRect& rect) override;
private:
    CString m_text;
};

class InfoTipItem_Metamagics :
    public InfoTipItem
{
public:
    InfoTipItem_Metamagics(HWND hwnd) : InfoTipItem(hwnd) {};
    virtual ~InfoTipItem_Metamagics() {};

    void SetSpell(const Spell& spell);

    virtual CSize Measure(CDC* pDC) override;
    virtual void Draw(CDC *pDC, const CRect& rect) override;
private:
    void DrawIcon(CDC* pDC, const CRect& rect, const std::string& iconName);
    Spell m_spell;
};