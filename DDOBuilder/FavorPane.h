// CFavorPane form view
#pragma once
#include "Resource.h"
#include "Character.h"
#include "SortHeaderCtrl.h"
#include "FavorProgressBar.h"
#include "FavorListCtrl.h"
#include "FavorTypes.h"

class CDDOBuilderDoc;

class CFavorPane :
    public CFormView,
    CharacterObserver
{
public:
    CFavorPane();           // protected constructor used by dynamic creation
    virtual ~CFavorPane();
    enum { IDD = IDD_FAVOR_PANE };

    virtual void UpdateActiveBuildChanged(Character*) override;
protected:
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
    afx_msg LRESULT OnNewDocument(WPARAM wParam, LPARAM lParam);
    afx_msg LRESULT OnLoadComplete(WPARAM, LPARAM);
    afx_msg void OnColumnclickListQuests(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnRightClickListQuests(NMHDR* pNMHDR, LRESULT* pResult);
    afx_msg void OnUpdateFavorNone(CCmdUI* pCmdUi);
    afx_msg void CFavorPane::OnUpdateFavorSolo(CCmdUI* pCmdUi);
    afx_msg void OnUpdateNotSelectable(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorCasual(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorNormal(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorHard(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorElite(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper1(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper2(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper3(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper4(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper5(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper6(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper7(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper8(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper9(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavorReaper10(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor1Star(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor2Star(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor3Star(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor4Star(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor5Star(CCmdUI* pCmdUi);
    afx_msg void OnUpdateFavor6Star(CCmdUI* pCmdUi);
    afx_msg void OnSelendokMinLevel();
    afx_msg void OnSelendokMaxLevel();
    afx_msg void OnSelendokPatron();
    afx_msg void OnChangeSearchText();

    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual void OnInitialUpdate() override;

    DECLARE_DYNCREATE(CFavorPane)
    DECLARE_MESSAGE_MAP()

private:
    void PopulateQuestList();
    unsigned int GetCheckedState(FavorType ft);
    bool GetEnabledState(FavorType ft);
    std::list<CompletedQuest> GetSelectedQuests();
    void RemoveQuestDuplicates(std::list<CompletedQuest>& favorQs);

    CDDOBuilderDoc* m_pDoc;
    Character* m_pCharacter;
    bool m_bLoadComplete;
    CFavorListCtrl m_listQuests;
    CSortHeaderCtrl m_sortHeader;
    CFavorProgressBar m_favorItems[MAX_FAVOR_ITEMS];
    CStatic m_staticFilterByLevel;
    CComboBox m_comboMinLevel;
    CStatic m_staticTo;
    CComboBox m_comboMaxLevel;
    CStatic m_staticPatron;
    CComboBox m_comboPatron;
    CStatic m_staticContains;
    CEdit m_editSearchText;
    size_t m_patronCount;
    bool m_bHadIntialise;
    CMenu m_favorMenu;
    std::list<CompletedQuest> m_runQuests;
};


