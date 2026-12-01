#include "pch.h"
#include "UpdateChecker.h"

#include <winhttp.h>
#include <bcrypt.h>
#include <string>
#include <vector>

#pragma comment(lib, "winhttp.lib")
#pragma comment(lib, "version.lib")
#pragma comment(lib, "bcrypt.lib")

namespace
{
	const wchar_t* const kManifestUrl =
		L"https://raw.githubusercontent.com/lingkongkey/YOLO/main/update.txt";

	const wchar_t* const kMirrorPrefixes[] =
	{
		L"https://gh-proxy.com/",
		L"https://ghfast.top/",
		L"https://ghproxy.net/",
		L""
	};

	const wchar_t* const kDllNames[] =
	{
		L"capture.dll",
		L"page_annotate.dll",
		L"page_train.dll",
		L"page_test.dll"
	};

	struct RawEntry
	{
		CString name;
		CString version;
		CString url;
		CString sha256;
		int     hostApi;

		RawEntry()
			: hostApi(0)
		{
		}
	};

	CStringW Utf8ToWide(const std::string& str)
	{
		CStringW strResult;
		if (str.empty())
			return strResult;

		int nLen = ::MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), nullptr, 0);
		if (nLen <= 0)
			return strResult;

		LPWSTR pBuf = strResult.GetBuffer(nLen);
		::MultiByteToWideChar(CP_UTF8, 0, str.data(), (int)str.size(), pBuf, nLen);
		strResult.ReleaseBuffer(nLen);
		return strResult;
	}

	bool FileExistsCheck(const CString& strPath)
	{
		if (strPath.IsEmpty())
			return false;

		DWORD dwAttr = ::GetFileAttributesW(strPath);
		return dwAttr != INVALID_FILE_ATTRIBUTES && (dwAttr & FILE_ATTRIBUTE_DIRECTORY) == 0;
	}

	bool HttpGet(const std::wstring& url, std::string& body, DWORD& code, DWORD timeoutMs)
	{
		body.clear();
		code = 0;

		URL_COMPONENTS uc = {};
		uc.dwStructSize = sizeof(uc);

		wchar_t szHost[1024] = { 0 };
		wchar_t szPath[8192] = { 0 };
		uc.lpszHostName = szHost;
		uc.dwHostNameLength = _countof(szHost) - 1;
		uc.lpszUrlPath = szPath;
		uc.dwUrlPathLength = _countof(szPath) - 1;

		if (!::WinHttpCrackUrl(url.c_str(), (DWORD)url.size(), 0, &uc))
			return false;

		bool bHttps = (uc.nScheme == INTERNET_SCHEME_HTTPS);

		HINTERNET hSession = ::WinHttpOpen(L"YOLOUpdate/1.0",
			WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME,
			WINHTTP_NO_PROXY_BYPASS, 0);
		if (hSession == nullptr)
			return false;

		DWORD dwTimeout = timeoutMs;
		::WinHttpSetOption(hSession, WINHTTP_OPTION_CONNECT_TIMEOUT, &dwTimeout, sizeof(dwTimeout));
		::WinHttpSetOption(hSession, WINHTTP_OPTION_SEND_TIMEOUT, &dwTimeout, sizeof(dwTimeout));
		::WinHttpSetOption(hSession, WINHTTP_OPTION_RECEIVE_TIMEOUT, &dwTimeout, sizeof(dwTimeout));

		HINTERNET hConnect = ::WinHttpConnect(hSession, szHost, uc.nPort, 0);
		if (hConnect == nullptr)
		{
			::WinHttpCloseHandle(hSession);
			return false;
		}

		HINTERNET hRequest = ::WinHttpOpenRequest(hConnect, L"GET", szPath, nullptr,
			WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES,
			bHttps ? WINHTTP_FLAG_SECURE : 0);
		if (hRequest == nullptr)
		{
			::WinHttpCloseHandle(hConnect);
			::WinHttpCloseHandle(hSession);
			return false;
		}

		DWORD dwPolicy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
		::WinHttpSetOption(hRequest, WINHTTP_OPTION_REDIRECT_POLICY, &dwPolicy, sizeof(dwPolicy));

		bool bOk = false;
		if (::WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0,
			WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
			&& ::WinHttpReceiveResponse(hRequest, nullptr))
		{
			DWORD dwCode = 0;
			DWORD cbCode = sizeof(dwCode);
			if (::WinHttpQueryHeaders(hRequest,
				WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
				WINHTTP_HEADER_NAME_BY_INDEX, &dwCode, &cbCode, WINHTTP_NO_HEADER_INDEX))
			{
				code = dwCode;
			}

			char szBuf[8192];
			DWORD dwRead = 0;
			while (::WinHttpReadData(hRequest, szBuf, sizeof(szBuf), &dwRead) && dwRead > 0)
				body.append(szBuf, dwRead);

			bOk = (code == 200);
		}

		::WinHttpCloseHandle(hRequest);
		::WinHttpCloseHandle(hConnect);
		::WinHttpCloseHandle(hSession);
		return bOk;
	}

	void SplitString(const CString& str, wchar_t chDelim, std::vector<CString>& vecOut)
	{
		int nStart = 0;
		while (nStart != -1)
		{
			CString strTok = str.Tokenize(CString(chDelim), nStart);
			strTok.Trim();
			vecOut.push_back(strTok);
		}
	}

	bool ParseManifest(const std::string& body, CString& strLatest, CString& strDate,
		std::vector<CString>& vecNotes, std::vector<RawEntry>& vecEntries)
	{
		CStringW strText = Utf8ToWide(body);
		strText.Replace(L"\r", L"");

		int nPos = 0;
		while (nPos < strText.GetLength())
		{
			CString strLine = strText.Tokenize(L"\n", nPos);
			strLine.Trim();
			if (strLine.IsEmpty() || strLine[0] == L'#')
				continue;

			int nEq = strLine.Find(L'=');
			if (nEq <= 0)
				continue;

			CString strKey = strLine.Left(nEq);
			CString strVal = strLine.Mid(nEq + 1);
			strKey.Trim();
			strVal.Trim();

			if (strKey.CompareNoCase(L"latest") == 0)
			{
				strLatest = strVal;
			}
			else if (strKey.CompareNoCase(L"date") == 0)
			{
				strDate = strVal;
			}
			else if (strKey.CompareNoCase(L"notes") == 0)
			{
				std::vector<CString> vecParts;
				SplitString(strVal, L'|', vecParts);
				for (size_t i = 0; i < vecParts.size(); ++i)
				{
					if (!vecParts[i].IsEmpty())
						vecNotes.push_back(vecParts[i]);
				}
			}
			else if (strKey.CompareNoCase(L"dll") == 0)
			{
				std::vector<CString> vecParts;
				SplitString(strVal, L'|', vecParts);
				if (vecParts.size() >= 5)
				{
					RawEntry entry;
					entry.name = vecParts[0];
					entry.version = vecParts[1];
					entry.hostApi = _wtoi(vecParts[2]);
					entry.url = vecParts[3];
					entry.sha256 = vecParts[4];
					if (entry.sha256 == L"-")
						entry.sha256.Empty();
					if (!entry.name.IsEmpty() && !entry.version.IsEmpty())
						vecEntries.push_back(entry);
				}
			}
		}

		return !strLatest.IsEmpty();
	}

	void ParseVersion(const CString& str, int nVer[4])
	{
		nVer[0] = nVer[1] = nVer[2] = nVer[3] = 0;

		int nIndex = 0;
		int nCur = 0;
		bool bHasDigit = false;

		for (int i = 0; i <= str.GetLength(); ++i)
		{
			wchar_t ch = (i < str.GetLength()) ? str[i] : L'.';
			if (ch >= L'0' && ch <= L'9')
			{
				nCur = nCur * 10 + (ch - L'0');
				bHasDigit = true;
			}
			else if (ch == L'.')
			{
				if (nIndex < 4)
					nVer[nIndex] = bHasDigit ? nCur : 0;
				++nIndex;
				nCur = 0;
				bHasDigit = false;
				if (nIndex >= 4)
					break;
			}
		}
	}

	int CompareVersion(const CString& strA, const CString& strB)
	{
		int nVerA[4] = { 0 };
		int nVerB[4] = { 0 };
		ParseVersion(strA, nVerA);
		ParseVersion(strB, nVerB);

		for (int i = 0; i < 4; ++i)
		{
			if (nVerA[i] != nVerB[i])
				return nVerA[i] < nVerB[i] ? -1 : 1;
		}
		return 0;
	}

	bool Sha256Hex(const BYTE* pData, DWORD dwLen, CString& strHex)
	{
		BCRYPT_ALG_HANDLE hAlg = nullptr;
		BCRYPT_HASH_HANDLE hHash = nullptr;
		bool bOk = false;

		if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) != 0)
			return false;

		DWORD cbObject = 0;
		DWORD cbHash = 0;
		DWORD cbResult = 0;
		BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, (PUCHAR)&cbObject, sizeof(cbObject), &cbResult, 0);
		BCryptGetProperty(hAlg, BCRYPT_HASH_LENGTH, (PUCHAR)&cbHash, sizeof(cbHash), &cbResult, 0);

		std::vector<BYTE> vecObject(cbObject);
		std::vector<BYTE> vecHash(cbHash);

		if (BCryptCreateHash(hAlg, &hHash, vecObject.empty() ? nullptr : vecObject.data(),
			cbObject, nullptr, 0, 0) == 0)
		{
			if (BCryptHashData(hHash, (PUCHAR)pData, dwLen, 0) == 0
				&& BCryptFinishHash(hHash, vecHash.data(), cbHash, 0) == 0)
			{
				strHex.Empty();
				wchar_t szByte[3] = { 0 };
				for (DWORD i = 0; i < cbHash; ++i)
				{
					swprintf_s(szByte, L"%02x", vecHash[i]);
					strHex += szByte;
				}
				bOk = true;
			}
		}

		if (hHash != nullptr)
			BCryptDestroyHash(hHash);
		BCryptCloseAlgorithmProvider(hAlg, 0);
		return bOk;
	}

	bool WriteFileBytes(const CString& strPath, const std::string& data)
	{
		HANDLE hFile = ::CreateFileW(strPath, GENERIC_WRITE, 0, nullptr,
			CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (hFile == INVALID_HANDLE_VALUE)
			return false;

		DWORD dwWritten = 0;
		bool bOk = ::WriteFile(hFile, data.data(), (DWORD)data.size(), &dwWritten, nullptr) != FALSE
			&& dwWritten == (DWORD)data.size();
		::CloseHandle(hFile);

		if (!bOk)
			::DeleteFileW(strPath);
		return bOk;
	}
}

CUpdateChecker& CUpdateChecker::Instance()
{
	static CUpdateChecker s_instance;
	return s_instance;
}

CUpdateChecker::CUpdateChecker()
	: m_state(Idle)
{
	InitializeCriticalSection(&m_cs);
}

CUpdateChecker::~CUpdateChecker()
{
	DeleteCriticalSection(&m_cs);
}

CString CUpdateChecker::GetToolsDir()
{
	wchar_t szPath[MAX_PATH] = { 0 };
	::GetModuleFileNameW(nullptr, szPath, MAX_PATH);

	CString strDir(szPath);
	int nPos = strDir.ReverseFind(L'\\');
	if (nPos > 0)
		strDir = strDir.Left(nPos);
	strDir += L"\\tools";
	return strDir;
}

CString CUpdateChecker::GetStagingDir()
{
	return GetToolsDir() + L"\\update";
}

CString CUpdateChecker::GetFileVersion(const CString& strPath)
{
	if (!FileExistsCheck(strPath))
		return CString();

	DWORD dwHandle = 0;
	DWORD dwSize = ::GetFileVersionInfoSizeW(strPath, &dwHandle);
	if (dwSize == 0)
		return CString();

	std::vector<BYTE> vecBuf(dwSize);
	if (!::GetFileVersionInfoW(strPath, 0, dwSize, vecBuf.data()))
		return CString();

	VS_FIXEDFILEINFO* pInfo = nullptr;
	UINT cbInfo = 0;
	if (!::VerQueryValueW(vecBuf.data(), L"\\", (LPVOID*)&pInfo, &cbInfo) || pInfo == nullptr)
		return CString();

	CString strVersion;
	strVersion.Format(L"%u.%u.%u.%u",
		HIWORD(pInfo->dwFileVersionMS), LOWORD(pInfo->dwFileVersionMS),
		HIWORD(pInfo->dwFileVersionLS), LOWORD(pInfo->dwFileVersionLS));
	return strVersion;
}

CString CUpdateChecker::GetExeVersion()
{
	wchar_t szPath[MAX_PATH] = { 0 };
	::GetModuleFileNameW(nullptr, szPath, MAX_PATH);
	return GetFileVersion(CString(szPath));
}

void CUpdateChecker::StartCheck()
{
	EnterCriticalSection(&m_cs);
	if (m_state == Checking || m_state == Downloading)
	{
		LeaveCriticalSection(&m_cs);
		return;
	}
	m_state = Checking;
	m_error.Empty();
	LeaveCriticalSection(&m_cs);

	AfxBeginThread(&CUpdateChecker::ThreadProc, this);
}

void CUpdateChecker::StartDownload()
{
	EnterCriticalSection(&m_cs);

	if (m_state == Checking || m_state == Downloading)
	{
		LeaveCriticalSection(&m_cs);
		return;
	}

	bool bHasUpdate = false;
	for (size_t i = 0; i < m_dlls.size(); ++i)
	{
		if (m_dlls[i].outdated && m_dlls[i].compatible)
		{
			bHasUpdate = true;
			break;
		}
	}

	if (!bHasUpdate)
	{
		LeaveCriticalSection(&m_cs);
		return;
	}

	m_state = Downloading;
	m_error.Empty();
	LeaveCriticalSection(&m_cs);

	AfxBeginThread(&CUpdateChecker::ThreadProc, this);
}

UINT AFX_CDECL CUpdateChecker::ThreadProc(LPVOID pParam)
{
	CUpdateChecker* pThis = static_cast<CUpdateChecker*>(pParam);
	State state = pThis->GetState();

	if (state == Checking)
		pThis->CheckInternal();
	else if (state == Downloading)
		pThis->DownloadInternal();

	return 0;
}

void CUpdateChecker::CheckInternal()
{
	CString strLatest;
	CString strDate;
	std::vector<CString> vecNotes;
	std::vector<RawEntry> vecEntries;
	bool bGot = false;

	for (size_t i = 0; i < _countof(kMirrorPrefixes) && !bGot; ++i)
	{
		std::wstring url = std::wstring(kMirrorPrefixes[i]) + kManifestUrl;
		std::string body;
		DWORD dwCode = 0;

		if (HttpGet(url, body, dwCode, 8000)
			&& ParseManifest(body, strLatest, strDate, vecNotes, vecEntries))
		{
			bGot = true;
		}
	}

	if (!bGot)
	{
		SetState(CheckFailed, L"无法获取更新清单");
		return;
	}

	std::vector<DllInfo> vecDlls;
	CString strTools = GetToolsDir();
	for (size_t i = 0; i < vecEntries.size(); ++i)
	{
		const RawEntry& entry = vecEntries[i];

		DllInfo info;
		info.name = entry.name;
		info.remoteVersion = entry.version;
		info.hostApi = entry.hostApi;
		info.url = entry.url;
		info.sha256 = entry.sha256;
		info.localVersion = GetFileVersion(strTools + L"\\" + entry.name);
		info.outdated = info.localVersion.IsEmpty()
			|| CompareVersion(info.localVersion, info.remoteVersion) < 0;
		info.compatible = (entry.hostApi <= (int)HOST_API_VERSION);
		vecDlls.push_back(info);
	}

	EnterCriticalSection(&m_cs);
	m_latestVersion = strLatest;
	m_releaseDate = strDate;
	m_notes = vecNotes;
	m_dlls = vecDlls;
	m_error.Empty();
	m_state = CheckDone;
	LeaveCriticalSection(&m_cs);
}

void CUpdateChecker::DownloadInternal()
{
	std::vector<DllInfo> vecDlls;
	EnterCriticalSection(&m_cs);
	vecDlls = m_dlls;
	LeaveCriticalSection(&m_cs);

	CString strStaging = GetStagingDir();
	::CreateDirectoryW(strStaging, nullptr);

	int nOk = 0;
	CString strDetail;

	for (size_t i = 0; i < vecDlls.size(); ++i)
	{
		const DllInfo& info = vecDlls[i];
		if (!info.outdated || !info.compatible)
			continue;

		bool bGot = false;
		std::string body;
		for (size_t k = 0; k < _countof(kMirrorPrefixes) && !bGot; ++k)
		{
			std::wstring url = std::wstring(kMirrorPrefixes[k]) + std::wstring(info.url);
			DWORD dwCode = 0;
			if (HttpGet(url, body, dwCode, 120000) && !body.empty())
				bGot = true;
		}

		if (!bGot)
		{
			strDetail += info.name + L"：下载失败\r\n";
			continue;
		}

		if (!info.sha256.IsEmpty())
		{
			CString strActual;
			if (!Sha256Hex((const BYTE*)body.data(), (DWORD)body.size(), strActual)
				|| strActual.CompareNoCase(info.sha256) != 0)
			{
				strDetail += info.name + L"：校验失败\r\n";
				continue;
			}
		}

		CString strTmp = strStaging + L"\\" + info.name + L".tmp";
		CString strDst = strStaging + L"\\" + info.name;

		if (!WriteFileBytes(strTmp, body))
		{
			strDetail += info.name + L"：写入失败\r\n";
			continue;
		}

		::DeleteFileW(strDst);
		if (!::MoveFileW(strTmp, strDst))
		{
			::DeleteFileW(strTmp);
			strDetail += info.name + L"：保存失败\r\n";
			continue;
		}

		++nOk;
	}

	EnterCriticalSection(&m_cs);
	if (nOk > 0)
	{
		m_state = DownloadDone;
	}
	else
	{
		m_state = DownloadFailed;
		m_error = strDetail.IsEmpty() ? CString(L"没有可下载的更新") : CString(L"更新下载失败");
	}
	LeaveCriticalSection(&m_cs);
}

void CUpdateChecker::SetState(State state, const CString& strError)
{
	EnterCriticalSection(&m_cs);
	m_state = state;
	m_error = strError;
	LeaveCriticalSection(&m_cs);
}

int CUpdateChecker::ApplyPendingUpdates()
{
	CString strTools = GetToolsDir();
	CString strStaging = GetStagingDir();
	int nApplied = 0;

	for (size_t i = 0; i < _countof(kDllNames); ++i)
	{
		CString strName = kDllNames[i];
		CString strSrc = strStaging + L"\\" + strName;
		CString strDst = strTools + L"\\" + strName;

		if (!FileExistsCheck(strSrc))
			continue;

		CString strNewVer = GetFileVersion(strSrc);
		CString strOldVer = GetFileVersion(strDst);
		if (!strNewVer.IsEmpty() && !strOldVer.IsEmpty()
			&& CompareVersion(strNewVer, strOldVer) <= 0)
		{
			::DeleteFileW(strSrc);
			continue;
		}

		CString strBak = strDst + L".bak";
		::DeleteFileW(strBak);
		::SetFileAttributesW(strDst, FILE_ATTRIBUTE_NORMAL);

		bool bTargetReady = false;
		for (int nTry = 0; nTry < 5 && !bTargetReady; ++nTry)
		{
			if (!FileExistsCheck(strDst))
			{
				bTargetReady = true;
				break;
			}
			if (::MoveFileW(strDst, strBak))
			{
				bTargetReady = true;
				break;
			}
			::Sleep(300);
		}

		if (!bTargetReady)
			continue;

		if (::CopyFileW(strSrc, strDst, FALSE))
		{
			::DeleteFileW(strBak);
			::DeleteFileW(strSrc);
			++nApplied;
		}
		else
		{
			::DeleteFileW(strDst);
			if (FileExistsCheck(strBak))
				::MoveFileW(strBak, strDst);
		}
	}

	::RemoveDirectoryW(strStaging);
	return nApplied;
}

CUpdateChecker::State CUpdateChecker::GetState()
{
	EnterCriticalSection(&m_cs);
	State state = m_state;
	LeaveCriticalSection(&m_cs);
	return state;
}

CString CUpdateChecker::GetError()
{
	EnterCriticalSection(&m_cs);
	CString str = m_error;
	LeaveCriticalSection(&m_cs);
	return str;
}

CString CUpdateChecker::GetLatestVersion()
{
	EnterCriticalSection(&m_cs);
	CString str = m_latestVersion;
	LeaveCriticalSection(&m_cs);
	return str;
}

CString CUpdateChecker::GetReleaseDate()
{
	EnterCriticalSection(&m_cs);
	CString str = m_releaseDate;
	LeaveCriticalSection(&m_cs);
	return str;
}

bool CUpdateChecker::HasUpdate()
{
	EnterCriticalSection(&m_cs);
	bool bHas = false;
	for (size_t i = 0; i < m_dlls.size(); ++i)
	{
		if (m_dlls[i].outdated && m_dlls[i].compatible)
		{
			bHas = true;
			break;
		}
	}
	LeaveCriticalSection(&m_cs);
	return bHas;
}

int CUpdateChecker::GetCompatibleUpdateCount()
{
	EnterCriticalSection(&m_cs);
	int nCount = 0;
	for (size_t i = 0; i < m_dlls.size(); ++i)
	{
		if (m_dlls[i].outdated && m_dlls[i].compatible)
			++nCount;
	}
	LeaveCriticalSection(&m_cs);
	return nCount;
}

std::vector<CString> CUpdateChecker::GetNotes()
{
	EnterCriticalSection(&m_cs);
	std::vector<CString> vec = m_notes;
	LeaveCriticalSection(&m_cs);
	return vec;
}

std::vector<CUpdateChecker::DllInfo> CUpdateChecker::GetDlls()
{
	EnterCriticalSection(&m_cs);
	std::vector<DllInfo> vec = m_dlls;
	LeaveCriticalSection(&m_cs);
	return vec;
}
