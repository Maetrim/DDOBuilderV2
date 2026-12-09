// ControlToolTip.h
//
// Tooltips for the child controls of a window that have no auto hide
// timeout. A tooltip is shown after the standard hover delay while the mouse
// is over a control that has tip text, and stays up until the mouse moves
// off that control (or a mouse button/key is pressed).
//
// This replaces the MFC EnableToolTips/TTN_NEEDTEXT mechanism, whose shared
// tooltip auto hides after a short time (Windows limits that time to ~32s).
//
// Usage in the owner window:
//   - call Create(this, text function) once the window exists
//   - forward the owner's PreTranslateMessage to RelayEvent
//   - optionally call Enable(false) to stop tips being shown
#pragma once
#include <functional>

class CControlToolTip
{
    public:
        // returns true and the text if the control with the given id has a tip
        typedef std::function<bool(UINT controlId, CString* pText)> TipTextFn;

        CControlToolTip();
        ~CControlToolTip();

        void Create(CWnd* pOwner, TipTextFn fnTipText);
        void Enable(bool bEnable);
        void RelayEvent(const MSG* pMsg);

    private:
        static void CALLBACK OnPollTimer(HWND hWnd, UINT msg, UINT_PTR idEvent, DWORD time);
        HWND ControlUnderCursor() const;
        void Update();
        void Show();
        void Hide();
        void StartPolling();
        void StopPolling();
        void InitToolInfo(TOOLINFO* pTi) const;

        CWnd* m_pOwner;
        TipTextFn m_fnTipText;
        CToolTipCtrl m_tooltip;
        CString m_tipText;
        bool m_bEnabled;
        HWND m_hControl;            // control the mouse is currently over
        DWORD m_hoverStart;         // tick count when the mouse arrived over it
        bool m_bShown;
        bool m_bDismissed;          // hidden by a click/key until the mouse leaves the control
        bool m_bPolling;
};
