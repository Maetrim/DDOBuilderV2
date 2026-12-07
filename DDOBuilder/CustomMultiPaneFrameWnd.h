// CustomMultiPaneFrameWnd.h
//
#pragma once

//---------------------------------------------------------------------------
// The mini frame window used when a pane is floating. It draws the floating
// pane's icon at the left of its caption, the same as a docked pane does.
class CCustomMultiPaneFrameWnd :
        public CMultiPaneFrameWnd
{
    public:
        CCustomMultiPaneFrameWnd();
        virtual ~CCustomMultiPaneFrameWnd();

        //MFC
        afx_msg void OnNcPaint();
        DECLARE_MESSAGE_MAP()
        DECLARE_SERIAL(CCustomMultiPaneFrameWnd)

        // floating frames restored from a saved layout are created as plain
        // CMultiPaneFrameWnd objects. This makes those draw the pane icon too.
        static void UpgradeLoadedFloatingFrames();

    private:
        HICON CaptionIcon() const;
        void PaintNonClient();
        static LRESULT CALLBACK LoadedFrameSubclassProc(HWND hWnd, UINT uMsg,
                WPARAM wParam, LPARAM lParam, UINT_PTR uIdSubclass, DWORD_PTR dwRefData);
        static BOOL CALLBACK UpgradeFrameProc(HWND hWnd, LPARAM lParam);
};
