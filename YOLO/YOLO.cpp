// YOLO application entry: dialog based shell hosting the four pages.

#include "pch.h"
#include "YOLO_Tool.h"
#include "YOLO_ToolDlg.h"

#ifdef _DEBUG
#define new DEBUG_NEW
#endif

BEGIN_MESSAGE_MAP(CYOLOToolApp, CWinApp)
	ON_COMMAND(ID_HELP, &CWinApp::OnHelp)
END_MESSAGE_MAP()

CYOLOToolApp::CYOLOToolApp()
	: m_gdiplusToken(0)
{
}

HANDLE g_Maxmux = 0;
CYOLOToolApp theApp;

BOOL CYOLOToolApp::InitInstance()
{
	g_Maxmux = CreateMutexA(NULL, TRUE, "{9B7E3C51-2D84-4F6A-B1C7-8E5A0D2F4C93}");
	DWORD dwErr = GetLastError();
	if (g_Maxmux == NULL || dwErr == ERROR_ALREADY_EXISTS)
	{
		if (g_Maxmux != NULL)
		{
			CloseHandle(g_Maxmux);
			g_Maxmux = NULL;
		}
		return FALSE;
	}

	Gdiplus::GdiplusStartup(&m_gdiplusToken, &m_gdiplusStartupInput, NULL);

	INITCOMMONCONTROLSEX InitCtrls;
	InitCtrls.dwSize = sizeof(InitCtrls);
	InitCtrls.dwICC = ICC_WIN95_CLASSES;
	InitCommonControlsEx(&InitCtrls);

	CWinApp::InitInstance();

	CYOLOToolDlg dlg;
	m_pMainWnd = &dlg;
	dlg.DoModal();

	CloseHandle(g_Maxmux);
	g_Maxmux = NULL;
	return FALSE;
}

int CYOLOToolApp::ExitInstance()
{
	Gdiplus::GdiplusShutdown(m_gdiplusToken);
	return CWinApp::ExitInstance();
}
