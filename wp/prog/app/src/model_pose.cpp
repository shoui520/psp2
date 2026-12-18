#include "model_resources.h"

WpModelPose *wpCreateModelPose(WpModelDefineRecord *record)
{
	WpModelPose *pose;
	WpModelPose::create(record->m_model, &pose, 0, 0);
	pose->m_definition = record;
	return pose;
}
