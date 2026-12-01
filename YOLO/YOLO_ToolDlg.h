#pragma once

#include "afxdialogex.h"
#include "HostApi.h"

class CYOLOToolDlg : public CDialogEx
{
public:
	CYOLOToolDlg(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_YOLO_TOOL_DIALOG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);

protected:
	HICON m_hIcon;

	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* pMsg);

	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnDestroy();

	afx_msg LRESULT OnTrayIcon(WPARAM wParam, LPARAM lParam);
	DECLARE_MESSAGE_MAP()

private:
	struct PageSlot
	{
		HMODULE hModule;
		HWND    hWnd;
		void (WINAPI* RefreshCombos)();
		void (WINAPI* RefreshImages)();
		void (WINAPI* SaveConfig)();

		PageSlot()
			: hModule(nullptr)
			, hWnd(nullptr)
			, RefreshCombos(nullptr)
			, RefreshImages(nullptr)
			, SaveConfig(nullptr)
		{
		}
	};

	void LoadPages();
	void LayoutPages();
	void ShowPage(int nPage);

	void InitTrayIcon();
	void RemoveTrayIcon();
	void HideToTray();
	void RestoreFromTray();

	int  AskCloseAction();

	PageSlot       m_pages[4];
	int            m_nCurPage;

	NOTIFYICONDATA m_nid;
	HICON          m_hTrayIcon;
	bool           m_bTrayAdded;
	bool           m_bExiting;

public:
	// 下载完成后由关于对话框调用：启动新实例并退出当前进程
	void RestartApplication();

	afx_msg BOOL OnHelpInfo(HELPINFO* pHelpInfo);
	afx_msg void OnClose();
	afx_msg void OnMenuCapture();
	afx_msg void OnMenuAnnotate();
	afx_msg void OnMenuTrain();
	afx_msg void OnMenuTest();
	afx_msg void OnUpdatePageMenu(CCmdUI* pCmdUI);
	afx_msg void OnAppAbout();
	afx_msg void OnCheckUpdate();
	afx_msg void OnMenuExit();
};
