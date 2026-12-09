/*
 * NGP/kermit/src/application/factTest/pupUpdateConfig.c
 *
 * Auto-PUP config group parser (Update/Format/Finish/Restart/ForceUpdate/
 * IDCheck/IDCheckValue/IDWrite/IDWriteValue), IDStorage process-ID condition
 * evaluation, interactive Circle/Triangle prompt, and touch pin checks for
 * Sony's SDK 4.00 PlayStation Vita factory test application.
 */

#include "factTest.h"

#define PUPCFG_MAX_GROUPS       5
#define PUPCFG_MAX_ID_ENTRIES   32

#define PUPCFG_ERR_INVALID_ARG  ((int)0x80EE8401)
#define PUPCFG_ERR_BAD_CONFIG   ((int)0x80EE8503)
#define PUPCFG_ERR_ID_READ      ((int)0x80EE8504)
#define PUPCFG_ERR_ID_WRITE     ((int)0x80EE8505)

typedef struct PupIdPair {
	SceUInt8 id;
	SceUInt8 val;
} PupIdPair;

typedef struct PupUpdateGroup {
	SceUInt8  fileNo;
	SceUInt8  format;
	SceUInt8  finish;
	SceUInt8  restart;
	SceInt32  forceUpdate;
	SceInt32  forceCount;
	SceInt32  idCheckGroupCount;
	SceInt32  idCheckValGroupCount;
	SceInt32  idCheckPrmCount[PUPCFG_MAX_ID_ENTRIES];
	SceInt32  idCheckValPrmCount[PUPCFG_MAX_ID_ENTRIES];
	SceInt32  idWriteKeyCount;
	SceInt32  idWriteValKeyCount;
	SceInt32  idWritePrmCount;
	SceInt32  idWriteValPrmCount;
	PupIdPair idCheckList[PUPCFG_MAX_ID_ENTRIES][PUPCFG_MAX_ID_ENTRIES];
	PupIdPair idWriteList[PUPCFG_MAX_ID_ENTRIES];
	SceInt32  finishKeyCount;
	SceInt32  formatKeyCount;
	SceInt32  restartKeyCount;
} PupUpdateGroup;

static PupUpdateGroup s_groups[PUPCFG_MAX_GROUPS];
static int s_groupCount = 0;
static int s_forceUpdateDeclared = 0;
static int s_activeGroupIdx = 0;

static int _parseByteParam(const char *key, char *valStr, SceUInt8 *outVal, SceInt32 *countPtr)
{
	int parsed = 0;

	if (s_groupCount == 0 || *countPtr > 0) {
		pdDbgPrint("%s:%d: error: %s invalid param: grpCount = %d, count = %d\n",
		           "pupUpdateConfig.c", 210, key, s_groupCount, (int)*countPtr);
		return PUPCFG_ERR_INVALID_ARG;
	}
	(*countPtr)++;
	sscanf(valStr, "%i", &parsed);
	*outVal = (SceUInt8)parsed;
	pdDbgPrint("%s:%d: debug: PUP %s = 0x%02X[Group:%d]\n",
	           "pupUpdateConfig.c", 218, key, (unsigned int)*outVal, s_groupCount);
	return 0;
}

static int _parseIdCheckList(PupUpdateGroup *grp, char *valStr, SceInt32 *rowCountPtr, int isValue)
{
	char *savePtr = SCE_NULL;
	char *tok;
	int idx;

	if (grp == SCE_NULL || valStr == SCE_NULL || rowCountPtr == SCE_NULL)
		return PUPCFG_ERR_INVALID_ARG;
	if (*rowCountPtr >= PUPCFG_MAX_ID_ENTRIES) {
		pdDbgPrint("%s:%d: error: invalid param: count = %d\n", "pupUpdateConfig.c", 268, (int)*rowCountPtr);
		return PUPCFG_ERR_INVALID_ARG;
	}
	if (s_groupCount == 0) {
		pdDbgPrint("%s:%d: error: invalid param: grpCount = %d\n", "pupUpdateConfig.c", 272, 0);
		return PUPCFG_ERR_INVALID_ARG;
	}

	tok = strtok_r(valStr, ",", &savePtr);
	if (tok != SCE_NULL) {
		idx = 0;
		while (tok != SCE_NULL && idx < PUPCFG_MAX_ID_ENTRIES) {
			int parsed = 0;
			int row = (int)*rowCountPtr;
			sscanf(tok, "%i", &parsed);
			if (isValue != 0) {
				grp->idCheckList[row][idx].val = (SceUInt8)parsed;
				pdDbgPrint("%s:%d: debug: IDCheckValue[Group:%d][%d][%d] : 0x%02x\n",
				           "pupUpdateConfig.c", 282, s_groupCount, row, idx,
				           (unsigned int)grp->idCheckList[row][idx].val);
				grp->idCheckValPrmCount[row] = idx + 1;
			} else {
				grp->idCheckList[row][idx].id = (SceUInt8)parsed;
				pdDbgPrint("%s:%d: debug: IDCheck[Group:%d][%d][%d] : 0x%02x\n",
				           "pupUpdateConfig.c", 288, s_groupCount, row, idx,
				           (unsigned int)grp->idCheckList[row][idx].id);
				grp->idCheckPrmCount[row] = idx + 1;
			}
			tok = strtok_r(SCE_NULL, ",", &savePtr);
			idx++;
		}
		if (idx == PUPCFG_MAX_ID_ENTRIES && tok != SCE_NULL) {
			pdDbgPrint("%s:%d: error: parameter number over\n", "pupUpdateConfig.c", 295);
			return PUPCFG_ERR_INVALID_ARG;
		}
	}

	(*rowCountPtr)++;
	return 0;
}

static int _parseIdWriteList(PupUpdateGroup *grp, char *valStr, SceInt32 *keyCountPtr, int isValue)
{
	char *savePtr = SCE_NULL;
	char *tok;
	int idx;

	if (grp == SCE_NULL || valStr == SCE_NULL)
		return PUPCFG_ERR_INVALID_ARG;
	if (s_groupCount == 0 || *keyCountPtr > 0) {
		pdDbgPrint("%s:%d: error: invalid param: grpCount = %d, count = %d\n",
		           "pupUpdateConfig.c", 321, s_groupCount, (int)*keyCountPtr);
		return PUPCFG_ERR_INVALID_ARG;
	}

	(*keyCountPtr)++;
	tok = strtok_r(valStr, ",", &savePtr);
	if (tok == SCE_NULL)
		return 0;

	idx = 0;
	while (tok != SCE_NULL && idx < PUPCFG_MAX_ID_ENTRIES) {
		int parsed = 0;
		sscanf(tok, "%i", &parsed);
		if (isValue != 0) {
			grp->idWriteList[idx].val = (SceUInt8)parsed;
			pdDbgPrint("%s:%d: debug: IDWriteValue[Group:%d][%d] : 0x%02x\n",
			           "pupUpdateConfig.c", 332, s_groupCount, idx, (unsigned int)grp->idWriteList[idx].val);
			grp->idWriteValPrmCount = idx + 1;
		} else {
			grp->idWriteList[idx].id = (SceUInt8)parsed;
			pdDbgPrint("%s:%d: debug: IDWrite[Group:%d][%d] : 0x%02x\n",
			           "pupUpdateConfig.c", 338, s_groupCount, idx, (unsigned int)grp->idWriteList[idx].id);
			grp->idWritePrmCount = idx + 1;
		}
		tok = strtok_r(SCE_NULL, ",", &savePtr);
		idx++;
	}
	if (idx == PUPCFG_MAX_ID_ENTRIES && tok != SCE_NULL) {
		pdDbgPrint("%s:%d: error: parameter number over\n", "pupUpdateConfig.c", 345);
		return PUPCFG_ERR_INVALID_ARG;
	}
	return 0;
}

void pdTestPupConfigReset(void)
{
	memset(s_groups, 0, sizeof(s_groups));
	s_groupCount          = 0;
	s_forceUpdateDeclared = 0;
	s_activeGroupIdx      = 0;
}

int pdTestPupConfigParseKeyValue(const char *key, char *valStr)
{
	int ret = 0;

	if (key == SCE_NULL) {
		pdDbgPrint("%s:%d: error: id == NULL\n", "pupUpdateConfig.c", 124);
		return 1;
	}
	if (valStr == SCE_NULL) {
		pdDbgPrint("%s:%d: error: param == NULL\n", "pupUpdateConfig.c", 128);
		return 1;
	}

	if (strcmp(key, "Update") == 0) {
		int parsed = 0;
		int idx = s_groupCount++;
		if (s_groupCount > PUPCFG_MAX_GROUPS) {
			ret = PUPCFG_ERR_INVALID_ARG;
			puts("Grp Num over");
			pdDbgPrint("%s:%d: error: %s: %08x\n", "pupUpdateConfig.c", 164, key, ret);
			return ret;
		}
		s_activeGroupIdx = idx;
		sscanf(valStr, "%i", &parsed);
		memset(&s_groups[idx], 0, sizeof(s_groups[idx]));
		s_groups[idx].fileNo  = (SceUInt8)parsed;
		s_groups[idx].format  = 1;
		s_groups[idx].finish  = 0;
		s_groups[idx].restart = 0;
		pdDbgPrint("%s:%d: debug: PUP Update = 0x%02X[Group:%d/%d]\n",
		           "pupUpdateConfig.c", 197, (unsigned int)s_groups[idx].fileNo,
		           s_groupCount, s_activeGroupIdx);
		return 0;
	}

	{
		PupUpdateGroup *grp = &s_groups[s_activeGroupIdx];
		if (strcmp(key, "Format") == 0) {
			ret = _parseByteParam(key, valStr, &grp->format, &grp->formatKeyCount);
		} else if (strcmp(key, "Finish") == 0) {
			ret = _parseByteParam(key, valStr, &grp->finish, &grp->finishKeyCount);
		} else if (strcmp(key, "Restart") == 0) {
			ret = _parseByteParam(key, valStr, &grp->restart, &grp->restartKeyCount);
		} else if (strcmp(key, "ForceUpdate") == 0) {
			SceUInt8 forceByte = 0;
			if (s_forceUpdateDeclared != 0) {
				ret = PUPCFG_ERR_INVALID_ARG;
				pdDbgPrint("%s:%d: error: redeclaration of 'ForceUpdate=0x01'\n", "pupUpdateConfig.c", 233);
				pdDbgPrint("%s:%d: error: %s: %08x\n", "pupUpdateConfig.c", 164, key, ret);
				return ret;
			}
			ret = _parseByteParam(key, valStr, &forceByte, &grp->forceCount);
			if (ret < 0) {
				pdDbgPrint("%s:%d: error: %s: %08x\n", "pupUpdateConfig.c", 164, key, ret);
				return ret;
			}
			if (forceByte > 1u) {
				ret = PUPCFG_ERR_INVALID_ARG;
				pdDbgPrint("%s:%d: error: ForceUpdate: invalid param '0x%02x'\n",
				           "pupUpdateConfig.c", 241, (unsigned int)forceByte);
				pdDbgPrint("%s:%d: error: %s: %08x\n", "pupUpdateConfig.c", 164, key, ret);
				return ret;
			}
			grp->forceUpdate      = forceByte;
			s_forceUpdateDeclared = forceByte;
		} else if (strcmp(key, "IDCheck") == 0) {
			ret = _parseIdCheckList(grp, valStr, &grp->idCheckGroupCount, 0);
		} else if (strcmp(key, "IDCheckValue") == 0) {
			ret = _parseIdCheckList(grp, valStr, &grp->idCheckValGroupCount, 1);
		} else if (strcmp(key, "IDWrite") == 0) {
			ret = _parseIdWriteList(grp, valStr, &grp->idWriteKeyCount, 0);
		} else if (strcmp(key, "IDWriteValue") == 0) {
			ret = _parseIdWriteList(grp, valStr, &grp->idWriteValKeyCount, 1);
		} else {
			return 1;
		}
	}

	if (ret < 0)
		pdDbgPrint("%s:%d: error: %s: %08x\n", "pupUpdateConfig.c", 164, key, ret);
	return ret;
}

int pdTestPupConfigEvalAuto(SceUInt8 *outCfg)
{
	int g, row, col;
	int ret = 0;

	if (s_groupCount <= 0)
		return 0;

	/* Debug dump all parsed groups */
	for (g = 0; g < s_groupCount; ++g) {
		const PupUpdateGroup *grp = &s_groups[g];
		pdDbgPrint("%s:%d: debug: [Group %d]\n", "pupUpdateConfig.c", 464, g + 1);
		pdDbgPrint("%s:%d: debug:   fileNo. = %02x\n", "pupUpdateConfig.c", 465, grp->fileNo);
		pdDbgPrint("%s:%d: debug:   format  = %02x\n", "pupUpdateConfig.c", 466, grp->format);
		pdDbgPrint("%s:%d: debug:   finish  = %02x\n", "pupUpdateConfig.c", 467, grp->finish);
		pdDbgPrint("%s:%d: debug:   restart = %02x\n", "pupUpdateConfig.c", 468, grp->restart);
		pdDbgPrint("%s:%d: debug:   force   = %02x\n", "pupUpdateConfig.c", 469, grp->forceUpdate);

		for (row = 0; row < grp->idCheckGroupCount; ++row) {
			for (col = 0; col < grp->idCheckPrmCount[row]; ++col) {
				pdDbgPrint("%s:%d: debug:   idCheckList[%d][%d]: id = %02x, state = %02x\n",
				           "pupUpdateConfig.c", 473, row, col,
				           grp->idCheckList[row][col].id, grp->idCheckList[row][col].val);
			}
		}
		for (col = 0; col < grp->idWritePrmCount; ++col) {
			pdDbgPrint("%s:%d: debug:   idWriteList[%d]: id = %02x, state = %02x\n",
			           "pupUpdateConfig.c", 478, col,
			           grp->idWriteList[col].id, grp->idWriteList[col].val);
		}
	}

	/* Evaluate groups in order */
	for (g = 0; g < s_groupCount; ++g) {
		const PupUpdateGroup *grp = &s_groups[g];

		if (grp->forceUpdate == 1) {
			ret = 1;
		} else if (grp->idCheckGroupCount != grp->idCheckValGroupCount) {
			pdDbgPrint("%s:%d: error: Group[%d]: idCheck count different\n", "pupUpdateConfig.c", 380, g + 1);
			ret = PUPCFG_ERR_BAD_CONFIG;
		} else if (grp->idWritePrmCount != grp->idWriteValPrmCount) {
			pdDbgPrint("%s:%d: error: Group[%d]: idWrite count different\n", "pupUpdateConfig.c", 384, g + 1);
			ret = PUPCFG_ERR_BAD_CONFIG;
		} else if (grp->idCheckGroupCount <= 0) {
			ret = 1;
		} else {
			ret = 1;
			for (row = 0; row < grp->idCheckGroupCount; ++row) {
				int matched = 0;
				if (grp->idCheckPrmCount[row] != grp->idCheckValPrmCount[row]) {
					pdDbgPrint("%s:%d: error: Group[%d]: idCheckPrmCount[%d] = %d, "
					           "idCheckValuePrmCount[%d] = %d\n",
					           "pupUpdateConfig.c", 422, g + 1,
					           row, (int)grp->idCheckPrmCount[row],
					           row, (int)grp->idCheckValPrmCount[row]);
					ret = PUPCFG_ERR_BAD_CONFIG;
					break;
				}
				for (col = 0; col < grp->idCheckPrmCount[row]; ++col) {
					SceUInt8 pair[2];
					int readRet;
					pair[0] = grp->idCheckList[row][col].id;
					pair[1] = 0;
					readRet = pdLibIdStorageReadProcessId(pair);
					if (readRet < 0) {
						pdDbgPrint("%s:%d: error: pdLibIdStorageReadProcessId() failed. ret = 0x%08x\n",
						           "pupUpdateConfig.c", 431, readRet);
						ret = PUPCFG_ERR_ID_READ;
						break;
					}
					if (grp->idCheckList[row][col].val == pair[1]) {
						pdDbgPrint("%s:%d: debug: Group[%d]: idCheck[%d][%d] id=0x%02x, val=0x%02x OK\n",
						           "pupUpdateConfig.c", 438, g + 1, row, col,
						           (unsigned int)pair[0], (unsigned int)pair[1]);
						matched = 1;
						break;
					}
				}
				if (ret < 0)
					break;
				if (!matched) {
					pdDbgPrint("%s:%d: debug: Group[%d]: idCheck[%d] unmach\n",
					           "pupUpdateConfig.c", 445, g + 1, row);
					ret = 0;
					break;
				}
			}
			pdDbgPrint("%s:%d: debug: _checkIdCheckCond() = %d\n", "pupUpdateConfig.c", 389, ret);
		}

		if (ret == 1) {
			pdDbgPrint("%s:%d: debug: Auto Update Execute (Group:%d)\n", "pupUpdateConfig.c", 393, g + 1);
			outCfg[0] = grp->fileNo;
			outCfg[1] = grp->format;
			outCfg[2] = grp->finish;
			outCfg[3] = grp->restart;
			s_activeGroupIdx = g;
			pdDbgPrint("%s:%d: debug: fileNo. = %02x\n", "pupUpdateConfig.c", 489, outCfg[0]);
			pdDbgPrint("%s:%d: debug: format  = %02x\n", "pupUpdateConfig.c", 490, outCfg[1]);
			pdDbgPrint("%s:%d: debug: finish  = %02x\n", "pupUpdateConfig.c", 491, outCfg[2]);
			pdDbgPrint("%s:%d: debug: restart = %02x\n", "pupUpdateConfig.c", 492, outCfg[3]);
			return 1;
		}
		if (ret != 0)
			return ret;
	}

	return ret;
}

int pdTestPupConfigCheckCurrentProcessId(SceUInt8 procId)
{
	int force = s_groups[s_activeGroupIdx].forceUpdate;
	int ret = force;

	if (force == 0) {
		SceUInt8 pair[2];
		pair[0] = procId;
		pair[1] = 0;
		if (pdLibIdStorageReadProcessId(pair) < 0) {
			ret = PUPCFG_ERR_ID_READ;
			pdDbgPrint("%s:%d: error: Process ID Check(Current):0x%02x, 0x%02x ret=0x%08x\n",
			           "pupUpdateConfig.c", 529, (unsigned int)pair[0], (unsigned int)pair[1], ret);
		} else {
			pdDbgPrint("%s:%d: debug: Process ID Read(Current):0x%02x, 0x%02x\n",
			           "pupUpdateConfig.c", 532, (unsigned int)pair[0], (unsigned int)pair[1]);
			if (pair[1] == 1u) {
				pdDbgPrint("%s:%d: debug: Already update\n", "pupUpdateConfig.c", 543);
				ret = 0;
			} else if (pair[1] == 0u || pair[1] == 9u || pair[1] == 0xFFu) {
				pdDbgPrint("%s:%d: debug: Fresh input\n", "pupUpdateConfig.c", 539);
				ret = 1;
			} else {
				PdDrawSurface fb;
				PdFontStyle style;
				PdPoint pt1, pt2;
				SceUInt32 key = 0;

				fb.fb     = g_factFbParam[0].base;
				fb.height = 544;
				fb.width  = 960;
				fb.pitch  = 960;
				style.sizeOrAlign = 0;
				style.fgColor     = 0xFFFFFFu;
				style.bgColor     = 0;

				pdLibSetPoint(&pt1, 480, 180);
				pdLibSetPoint(&pt2, 480, 220);
				pdLibFontDrawCenter(&fb, &pt1, "Push CIRCLE button  : factTest.", &style);
				pdLibFontDrawCenter(&fb, &pt2, "Push TRIANGLE button: PUP Update.", &style);

				for (;;) {
					ret = pdLibCtrlDevWaitInputKey(&key);
					if (ret < 0) {
						pdDbgPrint("%s:%d: error: pdLibCtrlDevWaitInputKey = 0x%08x\n",
						           "pupUpdateConfig.c", 598, ret);
						break;
					}
					if (key == SCE_CTRL_CIRCLE) {
						pdDbgPrint("%s:%d: debug: Pushed CIRCLE button\n", "pupUpdateConfig.c", 602);
						ret = 0;
						break;
					}
					if (key == SCE_CTRL_TRIANGLE) {
						pdDbgPrint("%s:%d: debug: Pushed TRIANGLE button\n", "pupUpdateConfig.c", 607);
						ret = 1;
						break;
					}
					sceKernelDelayThread(10000);
				}
			}
		}
	} else if (force != 1) {
		ret = PUPCFG_ERR_INVALID_ARG;
	}

	pdDbgPrint("%s:%d: debug: _checkCurrentProcessId() = %08x\n", "pupUpdateConfig.c", 514, ret);
	return ret;
}

int pdTestPupConfigCheckTouchPins(void)
{
	int ret;

	ret = pdLibTouchCheckIntPin();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: TP_INT Pin Check failure ret=0x%08x\n", "pupUpdateConfig.c", 630, ret);
		return ret;
	}
	ret = pdLibTouchCheckSwPin();
	if (ret < 0) {
		pdDbgPrint("%s:%d: error: TP_SW Pin Check failure ret=0x%08x\n", "pupUpdateConfig.c", 636, ret);
		return ret;
	}
	return ret;
}

int pdTestPupConfigWriteProcessIds(void)
{
	const PupUpdateGroup *grp = &s_groups[s_activeGroupIdx];
	int i, ret = 0;

	pdDbgPrint("%s:%d: debug: Process ID Write(Config) Count:%d\n",
	           "pupUpdateConfig.c", 651, (int)grp->idWritePrmCount);

	for (i = 0; i < grp->idWritePrmCount; ++i) {
		SceUInt8 id  = grp->idWriteList[i].id;
		SceUInt8 val = grp->idWriteList[i].val;
		ret = pdLibIdStorageWriteProcessId(id, val);
		if (ret < 0) {
			pdDbgPrint("%s:%d: error: Process ID Write(Config):0x%02x, 0x%02x\n",
			           "pupUpdateConfig.c", 659, (unsigned int)id, (unsigned int)val);
			ret = PUPCFG_ERR_ID_WRITE;
			break;
		}
		pdDbgPrint("%s:%d: debug: Process ID Write(Config):0x%02x, 0x%02x\n",
		           "pupUpdateConfig.c", 667, (unsigned int)id, (unsigned int)val);
	}

	pdDbgPrint("%s:%d: debug: Process ID Write done\n", "pupUpdateConfig.c", 670);
	return ret;
}

int pdTestPupConfigShowError(const char *title, int errCode, int waitFlag)
{
	(void)waitFlag;
	return pdTestDisplayResultWait(title, errCode);
}
