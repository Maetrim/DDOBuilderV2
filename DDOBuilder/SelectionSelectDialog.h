// SelectionSelectDialog.h
//
#pragma once
#include "Resource.h"
#include <string>
#include "InfoTip.h"
#include "EnhancementSelectionButton.h"

class Build;
class EnhancementTreeItem;

class CSelectionSelectDialog :
        public CDialog
{
    DECLARE_DYNAMIC(CSelectionSelectDialog)

    public:
        CSelectionSelectDialog(
                CWnd* pParent,
                Build& build,
                const EnhancementTreeItem& item,
                const std::string& treeName,
                TreeType type,
                const std::string& previousSelection = "");
        virtual ~CSelectionSelectDialog();

        const std::string& Selection() const;
        size_t Cost() const;

        // Dialog Data
        enum { IDD = IDD_SELECTION_SELECT_DIALOG };

    protected:
        virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
        virtual BOOL OnInitDialog();
        afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
        afx_msg void OnMouseMove(UINT nFlags, CPoint point);
        afx_msg LRESULT OnMouseLeave(WPARAM wParam, LPARAM lParam);

        DECLARE_MESSAGE_MAP()
    private:
        void ShowTip(size_t index, const CRect& itemRect);
        void HideTip();
        void SetTooltipText(const EnhancementSelection& item, const CPoint& tipTopLeft, const CPoint& tipAlternate);
        enum {c_maxSelections = 16};
        Build& m_build;
        const EnhancementTreeItem& m_item;
        const std::string& m_treeName;
        TreeType m_type;
        CEnhancementSelectionButton m_buttonOption[c_maxSelections];
        size_t m_costs[c_maxSelections];
        std::string m_selections[c_maxSelections];
        std::string m_selection;
        size_t m_cost;
        CInfoTip m_tooltip;
        bool m_showingTip;
        bool m_tipCreated;
        const CWnd* m_pTooltipItem;
        std::string m_previousSelection;
};
