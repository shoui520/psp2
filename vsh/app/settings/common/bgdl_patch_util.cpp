/*
 * SceSettings BGDL patch task query & delete helpers (0x8118f7c8..0x8118fc00 CEX).
 * Uses the shared SceDownload IPMI client in bgdl_client.cpp.
 */
#include "bgdl_client.h"
#include <stddef.h>
#include <std/string.h>
#include <std/string>
#include <std/vector>

struct BgdlPatchTaskStatus {
	SceUInt32 taskState;
	SceUInt32 taskType;
	SceInt32 errorCode;
	SceUInt16 versionMajor;
	SceUInt16 versionMinor;
	paf::string titleId;
	paf::string contentName;
};

struct BgdlRawTaskInfo {
	SceUInt32 taskState;
	SceUInt32 taskType;
	SceInt32 errorCode;
	SceUInt16 versionMajor;
	SceUInt16 versionMinor;
	char titleId[14];
	char contentName[256];
	char padding[2];
};

static const int kBgdlBudgetMode = 1;
static const SceUInt32 kBgdlCategoryPatch = 3;
static const SceUInt32 kBgdlMaxListTasks = 32;
static const int kBgdlErrInvalidArg = (int)0x80103A09;

/* 0x8118f7c8 */
void shellBgdlPatchTaskStatusInit(BgdlPatchTaskStatus *status)
{
	status->taskState = 0;
	status->taskType = 0;
	status->errorCode = 0;
	status->versionMajor = 0;
	status->versionMinor = 0;
	status->titleId.clear();
	status->contentName.clear();
}

/* 0x8118f7f4 */
static int listPatchTaskIds(paf::vector<SceUInt32> *outIds)
{
	outIds->clear();

	BgdlConnectParam connParam;
	sce_paf_memset(&connParam, 0, sizeof(connParam));
	connParam.budgetMode = kBgdlBudgetMode;
	int ret = bgdlClientInit(&connParam);
	if (ret != 0)
		return ret;

	SceUInt32 count = 0;
	BgdlTaskListItem items[kBgdlMaxListTasks];
	ret = bgdlClientListTasksByCategory(kBgdlCategoryPatch, kBgdlMaxListTasks, &count, items);
	bgdlClientTerm();

	if (ret == 0) {
		for (SceUInt32 index = 0; index < count; ++index) {
			if (((SceUInt32)items[index].state & 0xF0U) == 0x80U)
				outIds->push_back((SceUInt32)items[index].taskId);
		}
	}
	return ret;
}

/* 0x8118f8cc */
static int getPatchTaskStatus(SceUInt32 taskId, BgdlPatchTaskStatus *outStatus)
{
	shellBgdlPatchTaskStatusInit(outStatus);

	BgdlConnectParam connParam;
	sce_paf_memset(&connParam, 0, sizeof(connParam));
	connParam.budgetMode = kBgdlBudgetMode;
	int ret = bgdlClientInit(&connParam);
	if (ret != 0)
		return ret;

	BgdlRawTaskInfo rawInfo;
	sce_paf_memset(&rawInfo, 0, sizeof(rawInfo));
	ret = bgdlClientGetSpaceInfo(taskId, &rawInfo);
	bgdlClientTerm();

	if (ret == 0) {
		outStatus->taskState = rawInfo.taskState;
		outStatus->taskType = rawInfo.taskType;
		outStatus->errorCode = rawInfo.errorCode;
		outStatus->versionMajor = rawInfo.versionMajor;
		outStatus->versionMinor = rawInfo.versionMinor;
		if (rawInfo.contentName[0] != '\0')
			outStatus->contentName = rawInfo.contentName;
		if (rawInfo.titleId[0] != '\0')
			outStatus->titleId = rawInfo.titleId;
	}
	return ret;
}

/* 0x8118f9b8 */
static int findPatchTaskIdsByTitleId(const char *titleId, paf::vector<SceUInt32> *outIds)
{
	if (titleId == NULL)
		return kBgdlErrInvalidArg;

	outIds->clear();
	paf::vector<SceUInt32> allIds;
	int ret = listPatchTaskIds(&allIds);
	if (ret == 0 && !allIds.empty()) {
		BgdlPatchTaskStatus status;
		shellBgdlPatchTaskStatusInit(&status);
		for (size_t index = 0; index < allIds.size(); ++index) {
			if (getPatchTaskStatus(allIds[index], &status) == 0 &&
			    !status.titleId.empty() &&
			    sce_paf_strcmp(status.titleId.c_str(), titleId) == 0) {
				outIds->push_back(allIds[index]);
			}
		}
	}
	return ret;
}

/* 0x8118fb20 */
int shellBgdlFindPatchTaskByTitleId(const char *titleId, BgdlPatchTaskStatus *outStatus)
{
	paf::vector<SceUInt32> ids;
	int ret = findPatchTaskIdsByTitleId(titleId, &ids);
	if (ret == 0 && !ids.empty())
		ret = getPatchTaskStatus(ids[0], outStatus);
	return ret;
}

/* 0x8118fb70 */
int shellBgdlDeletePatchTasksByTitleId(const char *titleId)
{
	paf::vector<SceUInt32> ids;
	int ret = findPatchTaskIdsByTitleId(titleId, &ids);
	if (ret == 0 && !ids.empty()) {
		BgdlConnectParam connParam;
		sce_paf_memset(&connParam, 0, sizeof(connParam));
		connParam.budgetMode = kBgdlBudgetMode;
		ret = bgdlClientInit(&connParam);
		if (ret == 0) {
			for (size_t index = 0; index < ids.size(); ++index) {
				int delRet = bgdlClientDeleteTask((SceInt32)ids[index]);
				if (ret == 0 && delRet != 0)
					ret = delRet;
			}
			bgdlClientTerm();
		}
	}
	return ret;
}
