// PageHostBridge.cpp: 页面 DLL 的宿主桥接实现
// 共享状态（根目录、配置、绿色环境、图片列表）全部由 exe 维护，
// 本文件只在 DLL 内构造 CString/YOLOPT 等对象，避免跨模块传递 C++ 对象。

#include "pch.h"
#include "PageHostBridge.h"
#include "GreenEnv.h"

namespace
{
	const HostApi* s_pApi = nullptr;

	bool IsApiReady()
	{
		return s_pApi != nullptr
			&& s_pApi->cbSize >= sizeof(HostApi)
			&& s_pApi->version == HOST_API_VERSION;
	}

	typedef BOOL(WINAPI* HostGetStringFn)(void*, wchar_t*, int);

	CString HostGetString(HostGetStringFn pfn)
	{
		wchar_t szBuffer[4096] = { 0 };
		if (IsApiReady() && pfn != nullptr)
			pfn(s_pApi->user, szBuffer, _countof(szBuffer));
		return CString(szBuffer);
	}
}

void SetHostApi(const HostApi* api)
{
	s_pApi = api;
	RefreshHostImages();
}

void RefreshHostImages()
{
	CStringArray& arrImages = ProjectImages();
	arrImages.RemoveAll();
	if (!IsApiReady())
		return;

	int nCount = s_pApi->GetProjectImageCount(s_pApi->user);
	if (nCount <= 0)
		return;

	wchar_t szPath[4096] = { 0 };
	for (int i = 0; i < nCount; i++)
	{
		if (s_pApi->GetProjectImagePath(s_pApi->user, i, szPath, _countof(szPath)) > 0)
			arrImages.Add(szPath);
	}
}

CString HostConfigGet(LPCTSTR lpszName)
{
	wchar_t szValue[4096] = { 0 };
	if (IsApiReady() && lpszName != nullptr)
		s_pApi->GetConfig(s_pApi->user, lpszName, szValue, _countof(szValue));
	return CString(szValue);
}

void HostConfigSet(LPCTSTR lpszName, LPCTSTR lpszValue)
{
	if (!IsApiReady() || lpszName == nullptr)
		return;
	s_pApi->SetConfig(s_pApi->user, lpszName, lpszValue ? lpszValue : L"");
}

int filexist(CString str)
{
	DWORD dwAttr = ::GetFileAttributes(str);
	return (dwAttr != INVALID_FILE_ATTRIBUTES && (dwAttr & FILE_ATTRIBUTE_DIRECTORY) == 0) ? 1 : 0;
}

// ===== 绿色环境 =====
CString GetGreenRoot()
{
	return HostGetString(IsApiReady() ? s_pApi->GetGreenRoot : nullptr);
}

CString GetGreenPython()
{
	return HostGetString(IsApiReady() ? s_pApi->GetGreenPython : nullptr);
}

CString GetGreenGpuRoot()
{
	return HostGetString(IsApiReady() ? s_pApi->GetGpuEnvRoot : nullptr);
}

CString GetGreenGpuPython()
{
	return HostGetString(IsApiReady() ? s_pApi->GetGreenGpuPython : nullptr);
}

CString GetEnvPython(const CString& strRoot)
{
	wchar_t szPath[4096] = { 0 };
	if (IsApiReady())
		s_pApi->GetEnvPython(s_pApi->user, strRoot, szPath, _countof(szPath));
	return CString(szPath);
}

bool HasAnyGpuEnv()
{
	return IsApiReady() && s_pApi->HasAnyGpuEnv(s_pApi->user) != FALSE;
}

CString GetGpuEnvRoot()
{
	return GetGreenGpuRoot();
}

bool IsGpuUsable(CString* pReason, CString* pDeviceName)
{
	wchar_t szReason[1024] = { 0 };
	wchar_t szDevice[1024] = { 0 };
	bool bOk = false;
	if (IsApiReady())
	{
		bOk = s_pApi->IsGpuUsable(s_pApi->user, szReason, _countof(szReason),
			szDevice, _countof(szDevice)) != FALSE;
	}
	if (pReason != nullptr)
		*pReason = szReason;
	if (pDeviceName != nullptr)
		*pDeviceName = szDevice;
	return bOk;
}

void InvalidateGpuProbe()
{
}

// ===== 项目路径 =====
CString GetProjectRoot()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectRoot : nullptr);
}

bool SetProjectRoot(LPCTSTR lpszPath)
{
	if (!IsApiReady() || lpszPath == nullptr)
		return false;
	return s_pApi->SetProjectRoot(s_pApi->user, lpszPath) != FALSE;
}

bool RepairDataYamlPaths()
{
	return IsApiReady() && s_pApi->RepairDataYamlPaths(s_pApi->user) != FALSE;
}

CString GetProjectDatasetDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectDatasetDir : nullptr);
}

CString GetProjectImagesDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectImagesDir : nullptr);
}

CString GetProjectDataYaml()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectDataYaml : nullptr);
}

CString GetProjectRunsDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectRunsDir : nullptr);
}

CString GetProjectModelsDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectModelsDir : nullptr);
}

CString GetProjectOutputDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetProjectOutputDir : nullptr);
}

CString GetBestWeightPath()
{
	return HostGetString(IsApiReady() ? s_pApi->GetBestWeightPath : nullptr);
}

CString GetDatasetDir()
{
	return HostGetString(IsApiReady() ? s_pApi->GetDatasetDir : nullptr);
}

CString GetLastTestModel()
{
	return HostGetString(IsApiReady() ? s_pApi->GetLastTestModel : nullptr);
}

void SetLastTestModel(LPCTSTR lpszPath)
{
	if (IsApiReady())
		s_pApi->SetLastTestModel(s_pApi->user, lpszPath ? lpszPath : L"");
}

CString GetRunWeightDisplayName(LPCTSTR lpszRunName)
{
	wchar_t szName[1024] = { 0 };
	if (IsApiReady())
		s_pApi->GetRunWeightDisplayName(s_pApi->user, lpszRunName ? lpszRunName : L"",
			szName, _countof(szName));
	return CString(szName);
}

// ===== 图片列表（DLL 本地镜像） =====
CStringArray& ProjectImages()
{
	static CStringArray arrImages;
	return arrImages;
}

std::vector<YOLOPT>& ProjectWeights()
{
	static std::vector<YOLOPT> arrWeights;
	return arrWeights;
}

int GetProjectImageCount()
{
	return (int)ProjectImages().GetSize();
}

void ReloadProjectImages(LPCTSTR lpszDir)
{
	if (IsApiReady())
		s_pApi->ReloadProjectImages(s_pApi->user, lpszDir);
	RefreshHostImages();
}

void EnsureProjectImages(LPCTSTR lpszDir)
{
	if (IsApiReady())
		s_pApi->EnsureProjectImages(s_pApi->user, lpszDir);
	RefreshHostImages();
}

void InsertProjectImageFront(LPCTSTR lpszPath)
{
	if (!IsApiReady() || lpszPath == nullptr)
		return;
	s_pApi->InsertProjectImageFront(s_pApi->user, lpszPath);
	RefreshHostImages();
}

void RemoveProjectImageAt(int nIndex)
{
	if (!IsApiReady())
		return;
	s_pApi->RemoveProjectImageAt(s_pApi->user, nIndex);
	RefreshHostImages();
}
