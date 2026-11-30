// HostApi.h: 宿主(exe)暴露给页面 DLL 的 C 接口表
// 约定：只允许 C 类型与宽字符缓冲区，禁止跨模块传递 CString/std::vector 等 C++ 对象。

#pragma once

#include <windows.h>

#define HOST_API_VERSION 2u

typedef struct HostApi
{
	unsigned int cbSize;      // = sizeof(HostApi)，用于版本兼容判断
	unsigned int version;     // = HOST_API_VERSION
	void*        user;        // 宿主私有数据，页面不解析

	// ===== 项目图片列表 =====
	int  (WINAPI* GetProjectImageCount)(void* user);
	int  (WINAPI* GetProjectImagePath)(void* user, int index, wchar_t* buffer, int cchBuffer);
	void (WINAPI* ReloadProjectImages)(void* user, const wchar_t* dir);
	void (WINAPI* EnsureProjectImages)(void* user, const wchar_t* dir);
	void (WINAPI* InsertProjectImageFront)(void* user, const wchar_t* path);
	void (WINAPI* RemoveProjectImageAt)(void* user, int index);

	// ===== 项目根目录 =====
	BOOL (WINAPI* GetProjectRoot)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* SetProjectRoot)(void* user, const wchar_t* path);

	// ===== 绿色环境 =====
	BOOL (WINAPI* GetGreenRoot)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetGreenPython)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetGpuEnvRoot)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetGreenGpuPython)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetEnvPython)(void* user, const wchar_t* root, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* HasAnyGpuEnv)(void* user);
	BOOL (WINAPI* IsGpuUsable)(void* user, wchar_t* reason, int reasonCch, wchar_t* device, int deviceCch);

	// ===== 项目派生路径 =====
	BOOL (WINAPI* GetProjectDatasetDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetProjectImagesDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetProjectDataYaml)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetProjectRunsDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetProjectModelsDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetProjectOutputDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetBestWeightPath)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetDatasetDir)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* GetLastTestModel)(void* user, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* SetLastTestModel)(void* user, const wchar_t* path);
	BOOL (WINAPI* GetRunWeightDisplayName)(void* user, const wchar_t* runName, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* RepairDataYamlPaths)(void* user);

	// ===== 配置读写 =====
	// name: AiKey / AiProvider / AiModel / CaptureInterval / CaptureLimit / TestModel / CloseAction
	BOOL (WINAPI* GetConfig)(void* user, const wchar_t* name, wchar_t* buffer, int cchBuffer);
	BOOL (WINAPI* SetConfig)(void* user, const wchar_t* name, const wchar_t* value);
} HostApi;

#ifdef __cplusplus
extern "C" {
#endif

// 宿主内部的唯一实例；由 exe 创建页面时传入 DLL
extern const HostApi g_hostApi;

#ifdef __cplusplus
}
#endif
