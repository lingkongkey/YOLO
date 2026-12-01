// PageTrain.h:
//
#pragma once

#include "afxdialogex.h"
#include "LogCapture.h"

#define WM_USER_GPU_PROBE (WM_USER + 102)
#define WM_USER_GPU_HW    (WM_USER + 103)

class CPageTrain : public CDialogEx
{
public:
	CPageTrain(CWnd* pParent = nullptr);

#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_PAGE_TRAIN };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);
	virtual BOOL OnInitDialog();
	virtual BOOL PreTranslateMessage(MSG* pMsg);
	virtual void OnOK();
	virtual void OnCancel();
	afx_msg void OnSize(UINT nType, int cx, int cy);
	afx_msg void OnDestroy();
	afx_msg void OnShowWindow(BOOL bShow, UINT nStatus);
	afx_msg void OnBnClickedBtnTrainStart();
	afx_msg void OnBnClickedBtnTrainStop();
	afx_msg void OnBnClickedBtnExport();
	afx_msg void OnBnClickedBtnPullCpu();
	afx_msg void OnBnClickedBtnPullGpu();
	afx_msg void OnBnClickedChkGpu();
	DECLARE_MESSAGE_MAP()

public:
	void FillWeightsCombo();
	
	void FillExportFormats();

	CString GetBestWeightPath();
	
	void StartExport();

	bool StartKeyoloPack();
	
	void AppendLog(const CString& strText);
	
	void SetStatus(LPCTSTR lpszText);
	
	void SetRunning(bool bRunning);
	
	void Layout();
	
	int  CountTrainImages();

	void RefreshEpochsDefault();

	// 绿色包是否完整（python、scripts、模型权重），不完整时禁止开始训练
	bool IsEnvReady(CString* pReason = nullptr);

	// 按当前 GPU 勾选状态刷新开始训练按钮的可用性
	void CheckEnvReady();

	// 调用 Update-YOLO_CPU.bat 或 Update-YOLO_GPU.bat 拉取绿色包
	void StartPullEnv(bool bGpu);

	void GetPtPath();
	std::vector<YOLOPT>&  m_ptArr;

	int m_nLastEpochsDefault = 0;



	CRichEditCtrl m_richLog;
	CProcessLogCapture m_capture;
	bool            m_bExporting;   
	bool            m_bPulling = false;     // 正在运行绿色包拉取 BAT
	bool            m_bPullGpu = false;     // 本次拉取的是 GPU 增强包
	bool            m_bPackKeyolo = false;  
	CString         m_strBestPath;  
public:
	afx_msg BOOL OnHelpInfo(HELPINFO* pHelpInfo);
protected:
	afx_msg LRESULT OnRecvLog(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnProcExit(WPARAM wParam, LPARAM lParam);
	long m_Maxline=0; 
	long m_line=0;	
	afx_msg LRESULT OnGpuProbeDone(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnGpuHwProbeDone(WPARAM wParam, LPARAM lParam);
	bool m_bGpuProbeDone = false;   // 后台探测是否已结束
	bool m_bGpuUsable = false;      // 探测结果：GPU 是否真的能跑
	bool m_bGpuHwChecked = false;   // 是否已完成显卡硬件检测
	bool m_bHasGpuHw = false;       // 本机是否存在 NVIDIA 显卡
public:
	afx_msg HBRUSH OnCtlColor(CDC* pDC, CWnd* pWnd, UINT nCtlColor);
	afx_msg void OnCbnSelchangeComboExportFmt2();
};
