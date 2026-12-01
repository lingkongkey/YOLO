#pragma once

#include "HostApi.h"

#include <afxwin.h>
#include <vector>

// 页面 DLL 在线更新：拉取 update.txt 清单、比对版本、下载校验，
// 并在程序启动、加载页面 DLL 之前把已下载的新文件覆盖进 tools 目录。
class CUpdateChecker
{
public:
	enum State
	{
		Idle,
		Checking,
		CheckDone,
		CheckFailed,
		Downloading,
		DownloadDone,
		DownloadFailed
	};

	struct DllInfo
	{
		CString name;
		CString localVersion;
		CString remoteVersion;
		int     hostApi;
		CString url;
		CString sha256;
		bool    outdated;
		bool    compatible;

		DllInfo()
			: hostApi(0)
			, outdated(false)
			, compatible(true)
		{
		}
	};

	static CUpdateChecker& Instance();

	// 启动后台检查；正在检查或下载时忽略
	void StartCheck();
	// 下载所有可更新的 DLL 到 tools\update 并校验
	void StartDownload();

	// 程序启动、加载页面 DLL 之前调用，返回成功覆盖的文件数
	static int ApplyPendingUpdates();

	State   GetState();
	CString GetError();
	CString GetLatestVersion();
	CString GetReleaseDate();
	bool    HasUpdate();
	int     GetCompatibleUpdateCount();
	std::vector<CString> GetNotes();
	std::vector<DllInfo> GetDlls();

	static CString GetExeVersion();
	static CString GetFileVersion(const CString& strPath);
	static CString GetToolsDir();
	static CString GetStagingDir();

private:
	CUpdateChecker();
	~CUpdateChecker();
	CUpdateChecker(const CUpdateChecker&);
	CUpdateChecker& operator=(const CUpdateChecker&);

	static UINT AFX_CDECL ThreadProc(LPVOID pParam);
	void CheckInternal();
	void DownloadInternal();
	void SetState(State state, const CString& strError);

	CRITICAL_SECTION     m_cs;
	State                m_state;
	CString              m_error;
	CString              m_latestVersion;
	CString              m_releaseDate;
	std::vector<CString> m_notes;
	std::vector<DllInfo> m_dlls;
};
