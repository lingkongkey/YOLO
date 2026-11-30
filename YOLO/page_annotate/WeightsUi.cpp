// page_annotate: 本模块内的权重复选框刷新

#include "pch.h"
#include "GreenEnv.h"

extern CComboBox* g_pComboBIAOZHU;

static void RefreshAnnoWeightCombo()
{
	std::vector<YOLOPT>& weights = ProjectWeights();
	CComboBox* pCombo = g_pComboBIAOZHU;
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

void RefreshWeightCombos()
{
	RefreshAnnoWeightCombo();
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
