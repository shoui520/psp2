#include "../unit/osk_common.h"
#include "ime_candidate_widget.h"

SceImePredictionJobItem::SceImePredictionJobItem(ImeUnitUi *ownerUi,
						 ImeUnitKeyHandler *keyHandler)
	: paf::job::JobItem("SceImePredictionJobItem", NULL),
	  m_ownerUi(ownerUi), m_keyHandler(keyHandler)
{
	ImeCandidateList *list = m_ownerUi->m_framework->SetActiveCandidateList(1);
	list->Reset();
	ImeGetCandidateView()->SetSourceList(list);
	ImeGetCandidateView()->SetMode(0);
}

SceImePredictionJobItem::~SceImePredictionJobItem()
{
}

void SceImePredictionJobItem::Cancel()
{
	paf::job::JobItem::Cancel();
	ImeCandidateList *list = m_ownerUi->m_framework->SetActiveCandidateList(1);
	list->Finish();
}

int SceImePredictionJobItem::Run()
{
	ImeCandidateList *list = m_ownerUi->m_framework->SetActiveCandidateList(1);
	list->Begin();
	if (m_keyHandler->StartPrediction() != 0)
		return 0;

	ImeCandidateEntry entry;
	entry.text.Reserve(90);
	entry.extra = 0;

	for (int i = 0; i < 100; ++i) {
		if (IsCanceled())
			return 0;
		int err = m_keyHandler->GetNextCandidate(&entry);
		if (IsCanceled())
			return 0;
		ImeGetCandidateView()->SetMode(1);
		if (err != 0 || list->AddItem(entry) == static_cast<int>(0x801007A4u))
			break;
		if (list->m_count == 9)
			ImeGetCandidateView()->SetPredictionPriority(1);
	}

	list->End();
	return 1;
}

void SceImePredictionJobItem::Finish(int result)
{
	int hasItems = 0;
	if (!IsCanceled() && result != 0) {
		ImeCandidateList *list = m_ownerUi->m_framework->SetActiveCandidateList(1);
		hasItems = list->m_count;
		if (list->m_count == 0)
			ImeGetCandidateView()->ClearEntries();
	}

	ImeCandidateView *cand = ImeGetCandidateView();
	if (cand != NULL) {
		paf::job::JobQueue *jq = cand->GetPredictionJobQueue();
		if (jq->NumItems() == 0) {
			int nextMode = (hasItems == 0) ? 3 : 2;
			cand->SetMode(nextMode);
		}
	}
}
