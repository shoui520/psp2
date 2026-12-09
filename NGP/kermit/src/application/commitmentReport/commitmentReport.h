/*
 * NGP/kermit/src/application/commitmentReport/commitmentReport.h
 *
 * Self-contained header for Sony's PlayStation Vita manufacturing
 * commitmentReport application (NPXS10960, SDK 3.300.010).
 */

#ifndef NGP_KERMIT_COMMITMENT_REPORT_H
#define NGP_KERMIT_COMMITMENT_REPORT_H

#include "libpd.h"
#include "sce_dbgfont.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Application version passed to pdLibJigCmdInit (0x81008518) */
#define COMMIT_APP_TYPE              0u
#define COMMIT_SOFT_VER              0x02095701u
#define COMMIT_IDSTORAGE_SLOT        0x10

/* Pre-check & config error codes */
#define COMMIT_ERR_INVALID_IF        ((int)0x80EE8470u)
#define COMMIT_ERR_SAFE_MODE_NG      ((int)0x80EE84FAu)
#define COMMIT_ERR_UPDATE_MODE_NG    ((int)0x80EE84FBu)
#define COMMIT_ERR_MANU_STATUS_NG    ((int)0x80EE84FCu)
#define COMMIT_ERR_USB_DET_NG        ((int)0x80EE84FDu)
#define COMMIT_ERR_JIG_INVALID_ARG   ((int)0x80EE7001u)
#define COMMIT_ERR_POST_EXEC         ((int)0x80EE70FFu)

/* Interface types */
#define COMMIT_IF_USB_SERIAL         0u
#define COMMIT_IF_UART               1u
#define COMMIT_IF_USB_ETHER          2u
#define COMMIT_IF_WLAN               3u
#define COMMIT_IF_USB_ETHER_DOLCE    4u

/* Jig command flag masks */
#define COMMIT_CMD_MASK_PORTABLE     0x04u
#define COMMIT_CMD_MASK_DOLCE        0x20u

/* Display state pushed from Jig server to pdSetFrameBufThread (0x81098064) */
typedef struct CommitmentDisplayInfo {
	const char           *title;       /* +0x00 */
	const char           *statusMsg;   /* +0x04 (NULL = show Command/Result) */
	SceUInt16             cmdId;       /* +0x08 */
	SceUInt16             pad0A;       /* +0x0A */
	SceInt32              result;      /* +0x0C */
	SceUInt32             ifType;      /* +0x10 */
	const PdJigNetConfig *netCfg;      /* +0x14 */
	SceInt32              isRunning;   /* +0x18 */
} CommitmentDisplayInfo;

/* display.c */
int commitDisplayClear(void);
int commitDisplayInit(void);
int commitDisplayTerm(void);
int commitDisplayUpdateInfo(const CommitmentDisplayInfo *info);

/* config.c */
int commitReadConfigFile(SceUInt32 *outIfType, PdJigNetConfig *outNetCfg);

/* preCheck.c */
int commitPreCheck(void);

/* commitmentReport.c */
int pdCommitCmdGetStatus(SceUInt8 *prmBuf, SceUInt32 *prmLen);

/* Shared ../factTest/pupUpdate.c API + commitmentReport callbacks */
int  pdTestPupUpdateStart(int enableDisp, int useSd0);
int  pdTestPupUpdateIsReady(void);
int  pdTestPupCheckPreCond(const char *confPath);
void pdTestPupConfigReset(void);
int  pdTestPupConfigEvalAuto(SceUInt8 *outCfg);
int  pdTestPupConfigCheckCurrentProcessId(SceUInt8 procId);
int  pdTestPupConfigWriteProcessIds(void);
int  pdTestPupConfigCheckTouchPins(void);
int  pdTestPupConfigShowError(const char *title, int errCode, int waitFlag);
int  pdTestPupUpdateDisplaySwitch(int toUpdater, int restartMode);
int  pdTestPupUpdateDisplaySetTitle(int isAuto);

/* jigCmdTable.c (134-entry commitmentReport Jig command table) */
extern const PdJigCmdTableEntry g_factJigCmdTable[];
extern const SceUInt32          g_factJigCmdTableCount;

#ifdef __cplusplus
}
#endif

#endif /* NGP_KERMIT_COMMITMENT_REPORT_H */
