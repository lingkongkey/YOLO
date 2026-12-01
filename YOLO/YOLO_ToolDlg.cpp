// YOLO_ToolDlg.cpp: 主对话框，动态加载四个页面 DLL 并以 Tab 承载

#include "pch.h"
#include "YOLO_Tool.h"
#include "YOLO_ToolDlg.h"
#include "UiUtil.h"
#include "AppConfig.h"
#include "UpdateChecker.h"
#include "afxdialogex.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

#define WM_TRAYICON_CALLBACK (WM_USER + 200)
#define IDM_TRAY_SHOW        40100
#define IDM_TRAY_EXIT        40101
#define TRAY_ICON_ID         1

class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg(CYOLOToolDlg* pParent = nullptr)
		: CDialogEx(IDD_ABOUTBOX, pParent)
		, m_pParent(pParent)
		, m_bPromptedRestart(false)
	{
	}

	enum { IDD = IDD_ABOUTBOX };

protected:
	virtual void DoDataExchange(CDataExchange* pDX)
	{
		CDialogEx::DoDataExchange(pDX);
	}

	virtual BOOL OnInitDialog()
	{
		CDialogEx::OnInitDialog();

		CUpdateChecker& checker = CUpdateChecker::Instance();
		if (checker.GetState() == CUpdateChecker::Idle)
			checker.StartCheck();

		RefreshUi();
		SetTimer(1, 400, nullptr);
		return TRUE;
	}

	void RefreshUi()
	{
		CUpdateChecker& checker = CUpdateChecker::Instance();

		CString strLocal;
		strLocal.Format(L"主程序：%s\r\n", (LPCWSTR)CUpdateChecker::GetExeVersion());
		std::vector<CUpdateChecker::DllInfo> vecDlls = checker.GetDlls();
		for (size_t i = 0; i < vecDlls.size(); ++i)
		{
			CString strLine;
			strLine.Format(L"%s：%s\r\n", (LPCWSTR)vecDlls[i].name,
				vecDlls[i].localVersion.IsEmpty() ? L"未安装" : (LPCWSTR)vecDlls[i].localVersion);
			strLocal += strLine;
		}
		SetDlgItemText(IDC_STATIC_LOCAL_VER, strLocal);

		CString strStatus;
		CUpdateChecker::State state = checker.GetState();
		switch (state)
		{
		case CUpdateChecker::Idle:
			strStatus = L"尚未检查更新";
			break;
		case CUpdateChecker::Checking:
			strStatus = L"正在检查更新...";
			break;
		case CUpdateChecker::CheckFailed:
			strStatus.Format(L"检查更新失败：%s", (LPCWSTR)checker.GetError());
			break;
		case CUpdateChecker::CheckDone:
			if (checker.HasUpdate())
			{
				strStatus.Format(L"发现新版本 %s（%s），共 %d 个模块可更新",
					(LPCWSTR)checker.GetLatestVersion(),
					(LPCWSTR)checker.GetReleaseDate(),
					checker.GetCompatibleUpdateCount());
			}
			else
			{
				strStatus = L"已是最新版本";
			}
			break;
		case CUpdateChecker::Downloading:
			strStatus = L"正在下载更新...";
			break;
		case CUpdateChecker::DownloadDone:
			strStatus = L"更新已下载，重启程序后生效";
			break;
		case CUpdateChecker::DownloadFailed:
			strStatus.Format(L"下载失败：%s", (LPCWSTR)checker.GetError());
			break;
		}
		SetDlgItemText(IDC_STATIC_ABOUT_STATUS, strStatus);

		CString strNotes;
		std::vector<CString> vecNotes = checker.GetNotes();
		for (size_t i = 0; i < vecNotes.size(); ++i)
			strNotes += vecNotes[i] + L"\r\n";
		SetDlgItemText(IDC_EDIT_UPDATE_NOTES, strNotes);

		CWnd* pCheck = GetDlgItem(IDC_BTN_CHECK_UPDATE);
		if (pCheck != nullptr)
			pCheck->EnableWindow(state != CUpdateChecker::Checking
				&& state != CUpdateChecker::Downloading);

		CWnd* pUpdate = GetDlgItem(IDC_BTN_DO_UPDATE);
		if (pUpdate != nullptr)
			pUpdate->EnableWindow(state == CUpdateChecker::CheckDone && checker.HasUpdate());

		if (state == CUpdateChecker::DownloadDone && !m_bPromptedRestart)
		{
			m_bPromptedRestart = true;
			KillTimer(1);
			if (AfxMessageBox(L"更新已下载完成，是否立即重启程序以完成更新？",
				MB_YESNO | MB_ICONQUESTION) == IDYES)
			{
				if (m_pParent != nullptr)
					m_pParent->RestartApplication();
				EndDialog(IDOK);
			}
		}
		else if (state == CUpdateChecker::CheckDone
			|| state == CUpdateChecker::CheckFailed
			|| state == CUpdateChecker::DownloadFailed)
		{
			KillTimer(1);
		}
	}

	afx_msg void OnTimer(UINT_PTR nIDEvent)
	{
		if (nIDEvent == 1)
			RefreshUi();
		CDialogEx::OnTimer(nIDEvent);
	}

	afx_msg void OnBnClickedCheck()
	{
		CUpdateChecker::Instance().StartCheck();
		RefreshUi();
		SetTimer(1, 400, nullptr);
	}

	afx_msg void OnBnClickedUpdate()
	{
		CUpdateChecker::Instance().StartDownload();
		RefreshUi();
		SetTimer(1, 400, nullptr);
	}

	CYOLOToolDlg* m_pParent;
	bool           m_bPromptedRestart;

	DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)
	ON_WM_TIMER()
	ON_BN_CLICKED(IDC_BTN_CHECK_UPDATE, &CAboutDlg::OnBnClickedCheck)
	ON_BN_CLICKED(IDC_BTN_DO_UPDATE, &CAboutDlg::OnBnClickedUpdate)
END_MESSAGE_MAP()

class CCloseChoiceDlg : public CDialogEx
{
public:
	CCloseChoiceDlg(CWnd* pParent = nullptr)
		: CDialogEx(IDD_CLOSE_CHOICE, pParent)
		, m_nAction(0)
		, m_nNoAsk(0)
	{
	}

	enum { IDD = IDD_CLOSE_CHOICE };

	int m_nAction;
	int m_nNoAsk;

protected:
	virtual void DoDataExchange(CDataExchange* pDX)
	{
		CDialogEx::DoDataExchange(pDX);
		DDX_Check(pDX, IDC_CLOSE_NOASK, m_nNoAsk);
	}

	afx_msg void OnBnClickedTray()
	{
		if (!UpdateData(TRUE))
			return;
		m_nAction = 1;
		EndDialog(IDOK);
	}

	afx_msg void OnBnClickedExit()
	{
		if (!UpdateData(TRUE))
			return;
		m_nAction = 2;
		EndDialog(IDOK);
	}

	DECLARE_MESSAGE_MAP()
};

BEGIN_MESSAGE_MAP(CCloseChoiceDlg, CDialogEx)
	ON_BN_CLICKED(IDC_CLOSE_TRAY, &CCloseChoiceDlg::OnBnClickedTray)
	ON_BN_CLICKED(IDC_CLOSE_EXIT, &CCloseChoiceDlg::OnBnClickedExit)
END_MESSAGE_MAP()

// CYOLOToolDlg
CYOLOToolDlg::CYOLOToolDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_YOLO_TOOL_DIALOG, pParent)
	, m_nCurPage(-1)
	, m_hTrayIcon(nullptr)
	, m_bTrayAdded(false)
	, m_bExiting(false)
{
	ZeroMemory(&m_nid, sizeof(m_nid));
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CYOLOToolDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CYOLOToolDlg, CDialogEx)
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_WM_SIZE()
	ON_WM_GETMINMAXINFO()
	ON_WM_DESTROY()
	ON_MESSAGE(WM_TRAYICON_CALLBACK, &CYOLOToolDlg::OnTrayIcon)
	ON_WM_HELPINFO()
	ON_WM_CLOSE()
	ON_COMMAND(IDM_CAPTURE, &CYOLOToolDlg::OnMenuCapture)
	ON_COMMAND(IDM_ANNOTATE, &CYOLOToolDlg::OnMenuAnnotate)
	ON_COMMAND(IDM_TRAIN, &CYOLOToolDlg::OnMenuTrain)
	ON_COMMAND(IDM_TEST, &CYOLOToolDlg::OnMenuTest)
	ON_UPDATE_COMMAND_UI_RANGE(IDM_CAPTURE, IDM_TEST, &CYOLOToolDlg::OnUpdatePageMenu)
	ON_COMMAND(ID_APP_ABOUT, &CYOLOToolDlg::OnAppAbout)
	ON_COMMAND(ID_HELP_CHECK_UPDATE, &CYOLOToolDlg::OnCheckUpdate)
	ON_COMMAND(ID_APP_EXIT, &CYOLOToolDlg::OnMenuExit)
END_MESSAGE_MAP()

void CYOLOToolDlg::OnMenuCapture()
{
	ShowPage(0);
}

void CYOLOToolDlg::OnMenuAnnotate()
{
	ShowPage(1);
}

void CYOLOToolDlg::OnMenuTrain()
{
	ShowPage(2);
}

void CYOLOToolDlg::OnMenuTest()
{
	ShowPage(3);
}

void CYOLOToolDlg::OnUpdatePageMenu(CCmdUI* pCmdUI)
{
	pCmdUI->SetRadio((int)(pCmdUI->m_nID - IDM_CAPTURE) == m_nCurPage);
}

void CYOLOToolDlg::OnAppAbout()
{
	CAboutDlg dlg(this);
	dlg.DoModal();
}

void CYOLOToolDlg::OnCheckUpdate()
{
	CUpdateChecker::Instance().StartCheck();
	CAboutDlg dlg(this);
	dlg.DoModal();
}

void CYOLOToolDlg::RestartApplication()
{
	wchar_t szExePath[MAX_PATH] = { 0 };
	::GetModuleFileNameW(nullptr, szExePath, MAX_PATH);

	// 延迟两秒再启动，确保当前进程完全退出、页面 DLL 已释放
	CString strCmd;
	strCmd.Format(L"/c ping 127.0.0.1 -n 3 > nul & start \"\" \"%s\"", szExePath);
	::ShellExecuteW(nullptr, L"open", L"cmd.exe", strCmd, nullptr, SW_HIDE);

	m_bExiting = true;
	PostMessage(WM_CLOSE);
}

void CYOLOToolDlg::OnMenuExit()
{
	PostMessage(WM_CLOSE);
}

void CYOLOToolDlg::LoadPages()
{
	const wchar_t* szDllNames[4] =
	{
		L"capture.dll",
		L"page_annotate.dll",
		L"page_train.dll",
		L"page_test.dll"
	};

	wchar_t szExePath[MAX_PATH] = { 0 };
	::GetModuleFileName(nullptr, szExePath, MAX_PATH);
	CString strToolDir(szExePath);
	int nPos = strToolDir.ReverseFind(L'\\');
	if (nPos > 0)
		strToolDir = strToolDir.Left(nPos);
	strToolDir += L"\\tools";

	HWND hParent = GetSafeHwnd();

	for (int i = 0; i < 4; i++)
	{
		CString strDllPath;
		strDllPath.Format(L"%s\\%s", (LPCWSTR)strToolDir, szDllNames[i]);

		HMODULE hModule = ::LoadLibrary(strDllPath);
		if (hModule == nullptr)
		{
			CString strMsg;
			strMsg.Format(L"页面模块加载失败：\n%s", (LPCWSTR)strDllPath);
			AfxMessageBox(strMsg);
			continue;
		}

		m_pages[i].hModule = hModule;

		typedef HWND (WINAPI* CreatePageFn)(HWND, const HostApi*);
		typedef void (WINAPI* PageActionFn)();

		CreatePageFn pfnCreate = (CreatePageFn)::GetProcAddress(hModule, "CreatePage");
		if (pfnCreate != nullptr)
			m_pages[i].hWnd = pfnCreate(hParent, &g_hostApi);

		m_pages[i].RefreshCombos = (PageActionFn)::GetProcAddress(hModule, "RefreshPageCombos");
		m_pages[i].RefreshImages = (PageActionFn)::GetProcAddress(hModule, "RefreshPageImages");
		m_pages[i].SaveConfig = (PageActionFn)::GetProcAddress(hModule, "SavePageConfig");
	}
}

void CYOLOToolDlg::LayoutPages()
{
	CRect rcClient;
	GetClientRect(&rcClient);

	for (int i = 0; i < 4; i++)
	{
		if (m_pages[i].hWnd != nullptr && ::IsWindow(m_pages[i].hWnd))
		{
			::MoveWindow(m_pages[i].hWnd, rcClient.left, rcClient.top,
				rcClient.Width(), rcClient.Height(), TRUE);
		}
	}
}

// CYOLOToolDlg
BOOL CYOLOToolDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();

	SetIcon(m_hIcon, FALSE);

	::CUpdateChecker::ApplyPendingUpdates();

	LoadPages();
	LayoutPages();

	ShowPage(0);

	InitTrayIcon();

	CUpdateChecker::Instance().StartCheck();

	return TRUE;
}

BOOL CYOLOToolDlg::PreTranslateMessage(MSG* pMsg)
{
	if (UiSwallowDialogKey(pMsg))
		return TRUE;
	return CDialogEx::PreTranslateMessage(pMsg);
}

void CYOLOToolDlg::OnSize(UINT nType, int cx, int cy)
{
	CDialogEx::OnSize(nType, cx, cy);

	if (nType == SIZE_MINIMIZED && !m_bExiting)
	{
		HideToTray();
		return;
	}

	LayoutPages();
}

void CYOLOToolDlg::ShowPage(int nPage)
{
	for (int i = 0; i < 4; i++)
	{
		if (m_pages[i].hWnd != nullptr && ::IsWindow(m_pages[i].hWnd))
			::ShowWindow(m_pages[i].hWnd, (i == nPage) ? SW_SHOW : SW_HIDE);
	}

	m_nCurPage = nPage;

	if (nPage >= 0 && nPage < 4)
	{
		if (m_pages[nPage].RefreshImages != nullptr)
			m_pages[nPage].RefreshImages();
		if (m_pages[nPage].RefreshCombos != nullptr)
			m_pages[nPage].RefreshCombos();
	}
}

void CYOLOToolDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this);

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

HCURSOR CYOLOToolDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}

BOOL CYOLOToolDlg::OnHelpInfo(HELPINFO* /*pHelpInfo*/)
{
	return 1;
}

void CYOLOToolDlg::OnClose()
{
	if (!m_bExiting)
	{
		int nAction = 0;
		CString strSaved = CAppConfig::Instance().strCloseAction;
		if (strSaved == _T("tray"))
			nAction = 1;
		else if (strSaved == _T("exit"))
			nAction = 2;
		else
			nAction = AskCloseAction();

		if (nAction == 0)
			return;
		if (nAction == 1)
		{
			HideToTray();
			return;
		}
	}

	m_bExiting = true;

	for (int i = 0; i < 4; i++)
	{
		if (m_pages[i].SaveConfig != nullptr)
			m_pages[i].SaveConfig();
	}

	CAppConfig::Instance().SaveAll();
	RemoveTrayIcon();
	CDialogEx::OnClose();
}

void CYOLOToolDlg::OnDestroy()
{
	RemoveTrayIcon();
	CDialogEx::OnDestroy();
}

void CYOLOToolDlg::InitTrayIcon()
{
	if (m_bTrayAdded)
		return;

	m_hTrayIcon = (HICON)::LoadImage(AfxGetInstanceHandle(), MAKEINTRESOURCE(IDR_MAINFRAME),
		IMAGE_ICON, ::GetSystemMetrics(SM_CXSMICON), ::GetSystemMetrics(SM_CYSMICON), 0);
	if (m_hTrayIcon == nullptr)
		m_hTrayIcon = m_hIcon;

	ZeroMemory(&m_nid, sizeof(m_nid));
	m_nid.cbSize = sizeof(m_nid);
	m_nid.hWnd = GetSafeHwnd();
	m_nid.uID = TRAY_ICON_ID;
	m_nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
	m_nid.uCallbackMessage = WM_TRAYICON_CALLBACK;
	m_nid.hIcon = m_hTrayIcon;
	lstrcpyn(m_nid.szTip, _T("YOLO 综合工具"), _countof(m_nid.szTip));

	m_bTrayAdded = (::Shell_NotifyIcon(NIM_ADD, &m_nid) == TRUE);
}

void CYOLOToolDlg::RemoveTrayIcon()
{
	if (m_bTrayAdded)
	{
		::Shell_NotifyIcon(NIM_DELETE, &m_nid);
		m_bTrayAdded = false;
	}
	if (m_hTrayIcon != nullptr && m_hTrayIcon != m_hIcon)
	{
		::DestroyIcon(m_hTrayIcon);
		m_hTrayIcon = nullptr;
	}
}

void CYOLOToolDlg::HideToTray()
{
	InitTrayIcon();
	if (!m_bTrayAdded)
		return;

	ShowWindow(SW_HIDE);
}

void CYOLOToolDlg::RestoreFromTray()
{
	ShowWindow(SW_RESTORE);
	::SetForegroundWindow(GetSafeHwnd());
}

int CYOLOToolDlg::AskCloseAction()
{
	CCloseChoiceDlg dlg(this);
	if (dlg.DoModal() != IDOK || dlg.m_nAction == 0)
		return 0;

	if (dlg.m_nNoAsk == BST_CHECKED)
	{
		CAppConfig& cfg = CAppConfig::Instance();
		cfg.strCloseAction = (dlg.m_nAction == 1) ? _T("tray") : _T("exit");
		cfg.SaveAll();
	}

	return dlg.m_nAction;
}

LRESULT CYOLOToolDlg::OnTrayIcon(WPARAM wParam, LPARAM lParam)
{
	if (wParam != TRAY_ICON_ID)
		return 0;

	if (lParam == WM_LBUTTONDBLCLK)
	{
		RestoreFromTray();
		return 0;
	}

	if (lParam == WM_RBUTTONUP || lParam == WM_CONTEXTMENU)
	{
		CMenu menu;
		if (!menu.CreatePopupMenu())
			return 0;
		menu.AppendMenu(MF_STRING, IDM_TRAY_SHOW, _T("还原"));
		menu.AppendMenu(MF_SEPARATOR, 0, (LPCTSTR)nullptr);
		menu.AppendMenu(MF_STRING, IDM_TRAY_EXIT, _T("退出"));

		CPoint pt;
		::GetCursorPos(&pt);
		::SetForegroundWindow(GetSafeHwnd());

		UINT nCmd = (UINT)menu.TrackPopupMenu(
			TPM_LEFTALIGN | TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY,
			pt.x, pt.y, this);
		PostMessage(WM_NULL);
		menu.DestroyMenu();

		if (nCmd == IDM_TRAY_SHOW)
		{
			RestoreFromTray();
		}
		else if (nCmd == IDM_TRAY_EXIT)
		{
			m_bExiting = true;
			PostMessage(WM_CLOSE);
		}
	}

	return 0;
}
