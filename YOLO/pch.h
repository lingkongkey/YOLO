// pch.h: shared precompiled-style header for exe and page DLLs.

#ifndef PCH_H
#define PCH_H

#include "framework.h"

#include <string>
#include <vector>

int filexist(CString str);

typedef struct _YOLOPT
{
public:
	CString pt;
	CString ptName;
	CString ncnnParam;
	CString ncnnBin;
	long ptdex;
	bool bCanConvertNcnn = true;
} YOLOPT, * PYOLOPT;

inline BOOL IsPt(std::vector<YOLOPT>& pt, CString str)
{
	for (size_t i = 0; i < pt.size(); i++)
	{
		if (str == pt[i].ptName)
			return TRUE;
	}
	return FALSE;
}

// 各页面 DLL 内自行实现
void IsTestPt();
void RefreshWeightCombos();

#endif // PCH_H
