/*
 * CalendarReviewModelManager: singleton owning CalendarReviewModel and
 * AvatarModel (0x81004fe8..0x81005bec).
 */
#include <stddef.h>
#include "cal_ical_const.h"
#include "calendar_review_dialog_plugin.h"

static CalendarReviewModelManager *s_modelManagerInstance = NULL;

CalendarReviewModelManager::CalendarReviewModelManager()
	: m_reviewModel(NULL), m_avatarModel(NULL)
{
}

CalendarReviewModelManager::~CalendarReviewModelManager()
{
}

CalendarReviewModelManager *CalendarReviewModelManager::Instance()
{
	if (s_modelManagerInstance == NULL)
		s_modelManagerInstance = new CalendarReviewModelManager();
	return s_modelManagerInstance;
}

void CalendarReviewModelManager::Destroy()
{
	if (s_modelManagerInstance != NULL) {
		if (s_modelManagerInstance->m_reviewModel != NULL) {
			delete s_modelManagerInstance->m_reviewModel;
			s_modelManagerInstance->m_reviewModel = NULL;
		}
		if (s_modelManagerInstance->m_avatarModel != NULL) {
			delete s_modelManagerInstance->m_avatarModel;
			s_modelManagerInstance->m_avatarModel = NULL;
		}
		delete s_modelManagerInstance;
		s_modelManagerInstance = NULL;
	}
}

CalendarReviewModel *CalendarReviewModelManager::GetReviewModel()
{
	if (m_reviewModel == NULL)
		m_reviewModel = new CalendarReviewModel();
	return m_reviewModel;
}

AvatarModel *CalendarReviewModelManager::GetAvatarModel()
{
	if (m_avatarModel == NULL)
		m_avatarModel = new AvatarModel();
	return m_avatarModel;
}
