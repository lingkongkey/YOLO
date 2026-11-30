// capture: 截图页面 DLL 入口

#include "pch.h"
#include "resource.h"
#include "PageCapture.h"
#include "PageDll/PageHostBridge.h"

class CPageApp : public CWinApp
{
public:
	BOOL InitInstance() override
	{
		CWinApp::InitInstance();
		return TRUE;
	}
};

CPageApp theApp;
CPageCapture g_page;

extern "C" __declspec(dllexport) HWND WINAPI CreatePage(HWND hParent, const HostApi* pApi)
{
	AFX_MANAGE_STATE(AfxGetStaticModuleState());

	if (hParent == nullptr || !::IsWindow(hParent))
		return nullptr;

	SetHostApi(pApi);

	if (g_page.GetSafeHwnd() != nullptr)
	{
		::ShowWindow(g_page.GetSafeHwnd(), SW_SHOW);
		return g_page.GetSafeHwnd();
	}

	if (!g_page.Create(IDD_PAGE_CAPTURE, CWnd::FromHandle(hParent)))
		return nullptr;

	::ShowWindow(g_page.GetSafeHwnd(), SW_SHOW);
	return g_page.GetSafeHwnd();
}

extern "C" __declspec(dllexport) void WINAPI RefreshPageCombos()
{
	AFX_MANAGE_STATE(AfxGetStaticModuleState());
}

extern "C" __declspec(dllexport) void WINAPI RefreshPageImages()
{
	AFX_MANAGE_STATE(AfxGetStaticModuleState());
	if (g_page.GetSafeHwnd() != nullptr)
		g_page.RefreshFromHost();
}

extern "C" __declspec(dllexport) void WINAPI SavePageConfig()
{
	AFX_MANAGE_STATE(AfxGetStaticModuleState());
}
