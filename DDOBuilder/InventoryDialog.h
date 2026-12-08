// InventoryDialog.h
//

#pragma once

#include "Resource.h"
#include "inventorySlotTypes.h"
#include "InfoTip.h"
#include "Character.h"
#include "ComboBoxTooltip.h"

class InventoryHitBox
{
    public:
        InventoryHitBox(InventorySlotType slot, const CRect & rect, double dpiScaling) :
                m_slot(slot), m_rect(rect), m_unscaledRect(rect)
        {
            m_rect.left = static_cast<LONG>(m_rect.left * dpiScaling);
            m_rect.right = static_cast<LONG>(m_rect.right * dpiScaling);
            m_rect.top = static_cast<LONG>(m_rect.top * dpiScaling);
            m_rect.bottom = static_cast<LONG>(m_rect.bottom * dpiScaling);
        };
        ~InventoryHitBox() {};

        bool IsInRect(const CPoint& point) const
        {
            return (m_rect.PtInRect(point) != 0);
        };
        InventorySlotType Slot() const
        {
            return m_slot;
        };
        CRect Rect() const
        {
            return m_rect;
        };
        CRect UnscaledRect() const
        {
            return m_unscaledRect;
        };
    private:
        InventorySlotType m_slot;
        CRect m_rect;
        CRect m_unscaledRect;
};
class FiligreeHitBox
{
    public:
        FiligreeHitBox(int slot, const CRect & rect, double dpiScaling) :
                m_slot(slot), m_rect(rect), m_unscaledRect(rect)
        {
            m_rect.left = static_cast<LONG>(m_rect.left * dpiScaling);
            m_rect.right = static_cast<LONG>(m_rect.right * dpiScaling);
            m_rect.top = static_cast<LONG>(m_rect.top * dpiScaling);
            m_rect.bottom = static_cast<LONG>(m_rect.bottom * dpiScaling);
        };
        ~FiligreeHitBox() {};

        bool IsInRect(const CPoint& point) const
        {
            return (m_rect.PtInRect(point) != 0);
        };
        int Slot() const
        {
            return m_slot;
        };
        CRect Rect() const
        {
            return m_rect;
        };
        CRect UnscaledRect() const
        {
            return m_unscaledRect;
        };
    private:
        int m_slot;      // -1 for jewel
        CRect m_rect;
        CRect m_unscaledRect;
};
class CInventoryDialog;

// this dialog handles selection of gear
class InventoryObserver :
    public Observer<CInventoryDialog>
{
    public:
        virtual void UpdateSlotLeftClicked(CInventoryDialog*, InventorySlotType) {};
        virtual void UpdateSlotRightClicked(CInventoryDialog*, InventorySlotType) {};
};

class CInventoryDialog :
    public CDialog,
    public Subject<InventoryObserver>
{
    public:
        CInventoryDialog(CWnd* pParent);

        void SetGearSet(Build* pBuild, const EquippedGear & gear);
        void HighlightSetBonusItems(const std::string& setBonusName);
        void OnUpdateFiligree(CCmdUI * pCmdUi);
        void OnFiligreeSelect(UINT id);

    ///////////////////////////////////////////////////////////////////
    // MFC

    public:
        //{{AFX_DATA(CInventoryDialog)
        enum { IDD = IDD_INVENTORY_SELECTION };
        //}}AFX_DATA

    protected:
        //{{AFX_VIRTUAL(CInventoryDialog)
        virtual void DoDataExchange(CDataExchange* pDX);
        virtual BOOL OnInitDialog();
        virtual void OnCancel();
        //}}AFX_VIRTUAL

        //{{AFX_MSG(CInventoryDialog)
        afx_msg BOOL OnEraseBkgnd(CDC* pDC);
        afx_msg void OnPaint();
        afx_msg void OnMouseMove(UINT nFlags, CPoint point);
        afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
        afx_msg void OnRButtonDown(UINT nFlags, CPoint point);
        afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);
        //}}AFX_MSG
        DECLARE_MESSAGE_MAP()

    private:
        void InitialiseHitBoxes();
        InventorySlotType FindItemByPoint(CRect * pRect = NULL) const;
        bool FindFiligreeByPoint(
                int * filigree,
                bool * isRareSection,
                bool * bArtifactFiligree,
                CRect * pRect = NULL) const;
        void ShowTip(const Item & item, CRect itemRect);
        void ShowTip(const Filigree& filigree, CRect itemRect);
        void ShowTip(const Filigree& filigree, const CPoint& itemPoint);
        void ShowTip(const Gem& gem, CRect itemRect);
        void HideTip();
        void SetTooltipText(const Item& item, const CPoint& tipTopLeft, const CPoint& tipAlternate);
        void SetTooltipText(const Filigree& filigree, const CPoint& tipTopLeft, const CPoint& tipAlternate, bool rightAlign);
        void SetTooltipText(const std::string& setBonus, const CPoint& tipTopLeft, const CPoint& tipAlternate, bool rightAlign);
        void SetTooltipText(const Gem& gem, const CPoint& tipTopLeft, const CPoint& tipAlternate, bool rightAlign);
        CRect GetItemRect(InventorySlotType slot) const;
        void NotifySlotLeftClicked(InventorySlotType slot);
        void NotifySlotRightClicked(InventorySlotType slot);
        void EditSentientGem(int filigreeIndex, CRect itemRect);
        void ToggleRareState(int filigree, bool isArtifactFiligree);
        void CreatePersonalityMenu();
        void CreateFiligreeMenu(int filigree, bool bArtifact, bool bEmptyFiligreeSlot);

        Build* m_pBuild;
        CSize m_bitmapSize;
        CBitmap m_cachedDisplay;
        CImage m_imageBackground;
        CImage m_imageBackgroundDisabled;
        CImage m_imagesCannotEquip;
        CImage m_imagesJewel;
        CImage m_imagesFiligree;
        CImage m_imagesFiligreeRare;
        CImage m_imagesItemHighlight;
        CImage m_imagesFiligreeHighlight;
        std::vector<InventoryHitBox> m_hitBoxesInventory;
        std::vector<FiligreeHitBox> m_hitBoxesFiligrees;
        std::vector<FiligreeHitBox> m_hitBoxesArtifactFiligrees;
        CInfoTip m_tooltip;
        bool m_showingItemTip;
        bool m_showingFiligreeTip;
        bool m_bShowingMenuTooltip;
        bool m_showingAugmentTip;
        bool m_tipCreated;
        InventorySlotType m_tooltipItem;
        EquippedGear m_gearSet;
        int m_filigreeIndex;        // index of filigree being edited
        bool m_bArtifactFiligree;
        bool m_bEmptyFiligreeSlot;
        CMenu m_filigreeMenu;
        CMenu m_personalityMenu;
        int m_tooltipFiligree;
        std::string m_setBonusName;
        CPoint m_menuPoint;
        std::string m_lastSetbonus;
        double m_lastDpiScaling;
};

//{{AFX_INSERT_LOCATION}}
