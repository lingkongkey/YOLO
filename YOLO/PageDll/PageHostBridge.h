// PageHostBridge.h: page DLL 内访问 exe 共享状态的桥接层

#pragma once

#include "HostApi.h"

// 由导出函数 CreatePage 在创建页面前调用
void SetHostApi(const HostApi* api);

// 从宿主重新拉取图片列表到 DLL 本地镜像
void RefreshHostImages();

// 页面专用的配置读写，内部转调宿主 CAppConfig
CString HostConfigGet(LPCTSTR lpszName);
void    HostConfigSet(LPCTSTR lpszName, LPCTSTR lpszValue);
