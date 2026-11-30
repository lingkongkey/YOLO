// HostApi.cpp: 宿主共享状态的 C 接口实现
// 共享状态（图片列表、项目根目录、配置、绿色环境）只存在于 exe，
// 页面 DLL 通过 g_hostApi 访问；所有字符串都用宽字符缓冲区传递。

#include "pch.h"
#include "HostApi.h"
#include "GreenEnv.h"
#include "AppConfig.h"

namespace
{
	int CopyToBuffer(const CString& strValue, wchar_t* buffer, int cchBuffer)
	{
		if (buffer == nullptr || cchBuffer <= 0)
			return 0;

		buffer[0] = L'\0';
		int nLength = strValue.GetLength();
		if (nLength >= cchBuffer)
			nLength = cchBuffer - 1;

		if (nLength > 0)
			wmemcpy_s(buffer, cchBuffer, (LPCWSTR)strValue, nLength);
		buffer[nLength] = L'\0';
		return nLength;
	}

	BOOL CopyStringResult(const CString& strValue, wchar_t* buffer, int cchBuffer)
	{
		CopyToBuffer(strValue, buffer, cchBuffer);
		return strValue.IsEmpty() ? FALSE : TRUE;
	}

	// ===== 图片列表 =====
	int WINAPI HostGetProjectImageCount(void*)
	{
		return GetProjectImageCount();
	}

	int WINAPI HostGetProjectImagePath(void*, int index, wchar_t* buffer, int cchBuffer)
	{
		CStringArray& arrImages = ProjectImages();
		if (index < 0 || index >= arrImages.GetSize())
		{
			if (buffer != nullptr && cchBuffer > 0)
				buffer[0] = L'\0';
			return 0;
		}
		return CopyToBuffer(arrImages[index], buffer, cchBuffer);
	}

	void WINAPI HostReloadProjectImages(void*, const wchar_t* dir)
	{
		ReloadProjectImages(dir);
	}

	void WINAPI HostEnsureProjectImages(void*, const wchar_t* dir)
	{
		EnsureProjectImages(dir);
	}

	void WINAPI HostInsertProjectImageFront(void*, const wchar_t* path)
	{
		InsertProjectImageFront(path);
	}

	void WINAPI HostRemoveProjectImageAt(void*, int index)
	{
		RemoveProjectImageAt(index);
	}

	// ===== 项目根目录 =====
	BOOL WINAPI HostGetProjectRoot(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectRoot(), buffer, cchBuffer);
	}

	BOOL WINAPI HostSetProjectRoot(void*, const wchar_t* path)
	{
		if (path == nullptr)
			return FALSE;
		return SetProjectRoot(path) ? TRUE : FALSE;
	}

	// ===== 绿色环境 =====
	BOOL WINAPI HostGetGreenRoot(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetGreenRoot(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetGreenPython(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetGreenPython(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetGpuEnvRoot(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetGpuEnvRoot(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetGreenGpuPython(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetGreenGpuPython(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetEnvPython(void*, const wchar_t* root, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetEnvPython(CString(root ? root : L"")), buffer, cchBuffer);
	}

	BOOL WINAPI HostHasAnyGpuEnv(void*)
	{
		return HasAnyGpuEnv() ? TRUE : FALSE;
	}

	BOOL WINAPI HostIsGpuUsable(void*, wchar_t* reason, int reasonCch, wchar_t* device, int deviceCch)
	{
		CString strReason;
		CString strDevice;
		bool bOk = IsGpuUsable(&strReason, &strDevice);
		if (reason != nullptr && reasonCch > 0)
			CopyToBuffer(strReason, reason, reasonCch);
		if (device != nullptr && deviceCch > 0)
			CopyToBuffer(strDevice, device, deviceCch);
		return bOk ? TRUE : FALSE;
	}

	// ===== 项目派生路径 =====
	BOOL WINAPI HostGetProjectDatasetDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectDatasetDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetProjectImagesDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectImagesDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetProjectDataYaml(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectDataYaml(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetProjectRunsDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectRunsDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetProjectModelsDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectModelsDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetProjectOutputDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetProjectOutputDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetBestWeightPath(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetBestWeightPath(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetDatasetDir(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetDatasetDir(), buffer, cchBuffer);
	}

	BOOL WINAPI HostGetLastTestModel(void*, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetLastTestModel(), buffer, cchBuffer);
	}

	BOOL WINAPI HostSetLastTestModel(void*, const wchar_t* path)
	{
		SetLastTestModel(path);
		return TRUE;
	}

	BOOL WINAPI HostGetRunWeightDisplayName(void*, const wchar_t* runName, wchar_t* buffer, int cchBuffer)
	{
		return CopyStringResult(GetRunWeightDisplayName(runName ? runName : L""), buffer, cchBuffer);
	}

	BOOL WINAPI HostRepairDataYamlPaths(void*)
	{
		return RepairDataYamlPaths() ? TRUE : FALSE;
	}

	// ===== 配置 =====
	BOOL WINAPI HostGetConfig(void*, const wchar_t* name, wchar_t* buffer, int cchBuffer)
	{
		if (name == nullptr)
			return FALSE;

		CAppConfig& cfg = CAppConfig::Instance();
		const CString* pValue = nullptr;
		if (wcscmp(name, L"AiKey") == 0)            pValue = &cfg.strAiKey;
		else if (wcscmp(name, L"AiProvider") == 0)  pValue = &cfg.strAiProvider;
		else if (wcscmp(name, L"AiModel") == 0)     pValue = &cfg.strAiModel;
		else if (wcscmp(name, L"CaptureInterval") == 0) pValue = &cfg.strCaptureInterval;
		else if (wcscmp(name, L"CaptureLimit") == 0)    pValue = &cfg.strCaptureLimit;
		else if (wcscmp(name, L"TestModel") == 0)   pValue = &cfg.strTestModel;
		else if (wcscmp(name, L"CloseAction") == 0) pValue = &cfg.strCloseAction;
		else if (wcscmp(name, L"ProjectRoot") == 0) pValue = &cfg.strProjectRoot;

		if (pValue == nullptr)
			return FALSE;
		return CopyStringResult(*pValue, buffer, cchBuffer);
	}

	BOOL WINAPI HostSetConfig(void*, const wchar_t* name, const wchar_t* value)
	{
		if (name == nullptr)
			return FALSE;

		CAppConfig& cfg = CAppConfig::Instance();
		CString strValue = value ? value : L"";
		if (wcscmp(name, L"AiKey") == 0)            cfg.strAiKey = strValue;
		else if (wcscmp(name, L"AiProvider") == 0)  cfg.strAiProvider = strValue;
		else if (wcscmp(name, L"AiModel") == 0)     cfg.strAiModel = strValue;
		else if (wcscmp(name, L"CaptureInterval") == 0) cfg.strCaptureInterval = strValue;
		else if (wcscmp(name, L"CaptureLimit") == 0)    cfg.strCaptureLimit = strValue;
		else if (wcscmp(name, L"TestModel") == 0)   cfg.strTestModel = strValue;
		else if (wcscmp(name, L"CloseAction") == 0) cfg.strCloseAction = strValue;
		else if (wcscmp(name, L"ProjectRoot") == 0) cfg.strProjectRoot = strValue;
		else
			return FALSE;

		cfg.SaveAll();
		return TRUE;
	}
}

const HostApi g_hostApi =
{
	sizeof(HostApi),
	HOST_API_VERSION,
	nullptr,
	HostGetProjectImageCount,
	HostGetProjectImagePath,
	HostReloadProjectImages,
	HostEnsureProjectImages,
	HostInsertProjectImageFront,
	HostRemoveProjectImageAt,
	HostGetProjectRoot,
	HostSetProjectRoot,
	HostGetGreenRoot,
	HostGetGreenPython,
	HostGetGpuEnvRoot,
	HostGetGreenGpuPython,
	HostGetEnvPython,
	HostHasAnyGpuEnv,
	HostIsGpuUsable,
	HostGetProjectDatasetDir,
	HostGetProjectImagesDir,
	HostGetProjectDataYaml,
	HostGetProjectRunsDir,
	HostGetProjectModelsDir,
	HostGetProjectOutputDir,
	HostGetBestWeightPath,
	HostGetDatasetDir,
	HostGetLastTestModel,
	HostSetLastTestModel,
	HostGetRunWeightDisplayName,
	HostRepairDataYamlPaths,
	HostGetConfig,
	HostSetConfig
};
