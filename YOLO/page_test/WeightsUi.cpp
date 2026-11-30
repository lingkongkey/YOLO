// page_test: 本模块内的模型下拉框刷新

#include "pch.h"
#include "GreenEnv.h"

extern CComboBox* g_pComboTEST;

void RefreshWeightCombos()
{
	std::vector<YOLOPT>& weights = ProjectWeights();
	CComboBox* pCombo = g_pComboTEST;
	if (pCombo == nullptr)
		return;

	int nOldSel = pCombo->GetCurSel();
	CString strOldSel;
	if (nOldSel >= 0)
		pCombo->GetLBText(nOldSel, strOldSel);

	pCombo->ResetContent();
	for (size_t i = 0; i < weights.size(); i++)
	{
		weights[i].ptdex = (long)i;
		pCombo->InsertString((int)i, weights[i].pt);
	}

	int nNewSel = pCombo->FindStringExact(-1, strOldSel);
	if (nNewSel < 0 && pCombo->GetCount() > 0)
		nNewSel = min(max(nOldSel, 0), pCombo->GetCount() - 1);
	pCombo->SetCurSel(nNewSel);
}

void IsTestPt()
{
	std::vector<YOLOPT>& weights = ProjectWeights();
	for (size_t i = weights.size(); i > 0; i--)
	{
		if (!filexist(weights[i - 1].ptName))
			weights.erase(weights.begin() + (i - 1));
	}
	RefreshWeightCombos();
}
