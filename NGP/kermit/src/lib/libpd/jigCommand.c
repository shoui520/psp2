/*
 * NGP/kermit/src/lib/libpd/jigCommand.c
 *
 * Jig command table object (pdLibJigCommandNew / Delete / exec) and
 * single-step packet dispatch helper.
 */

#include "libpd.h"

#define JIG_CMD_ERR_PARAM      ((int)0x80EE6C01)
#define JIG_CMD_ERR_NOT_FOUND  ((int)0x80EE6C06)
#define JIG_CMD_BUF_SIZE       0x4000u

static SceUInt8 s_reqBuf[JIG_CMD_BUF_SIZE];
static SceUInt8 s_resBuf[JIG_CMD_BUF_SIZE];

static int jig_command_exec(PdJigCommandObj *self, SceUInt16 cmdId, SceUInt8 *prmBuf,
                            SceUInt32 *prmLen, SceUInt32 flags)
{
	SceUInt32 i;

	if (self == SCE_NULL) {
		PD_LOG_ERR("jigCommand.c", 162, "cmd NULL\n");
		PD_LOG_ERR("jigCommand.c", 141, "command not found\n");
		return JIG_CMD_ERR_PARAM;
	}
	if (self->table == SCE_NULL) {
		PD_LOG_ERR("jigCommand.c", 167, "table NULL\n");
		PD_LOG_ERR("jigCommand.c", 141, "command not found\n");
		return JIG_CMD_ERR_PARAM;
	}
	if (self->count == 0u) {
		PD_LOG_ERR("jigCommand.c", 179, "cmdNo not found\n");
		PD_LOG_ERR("jigCommand.c", 141, "command not found\n");
		return JIG_CMD_ERR_NOT_FOUND;
	}

	for (i = 0; i < self->count; ++i) {
		if (self->table[i].cmdId == (SceUInt32)cmdId &&
		    (flags & self->table[i].flags) != 0u &&
		    self->table[i].handler != SCE_NULL) {
			return self->table[i].handler(prmBuf, prmLen);
		}
	}

	PD_LOG_ERR("jigCommand.c", 179, "cmdNo not found\n");
	PD_LOG_ERR("jigCommand.c", 141, "command not found\n");
	return JIG_CMD_ERR_NOT_FOUND;
}

PdJigCommandObj *pdLibJigCommandNew(const PdJigCmdTableEntry *table, SceUInt32 count)
{
	PdJigCommandObj *cmd;

	if (table == SCE_NULL) {
		PD_LOG_ERR("jigCommand.c", 58, "invalid argument\n");
		return SCE_NULL;
	}
	cmd = (PdJigCommandObj *)malloc(sizeof(PdJigCommandObj));
	if (cmd == SCE_NULL) {
		PD_LOG_ERR("jigCommand.c", 64, "malloc failed\n");
		return SCE_NULL;
	}
	cmd->table = table;
	cmd->count = count;
	cmd->exec  = jig_command_exec;
	return cmd;
}

void pdLibJigCommandDelete(PdJigCommandObj *cmd)
{
	if (cmd != SCE_NULL)
		free(cmd);
	else
		PD_LOG_DBG("jigCommand.c", 88, "cmd not found\n");
}

int pdLibJigCommandProcessOnce(SceUInt32 timeoutMs, SceUInt16 *outCmdId, int *outResult)
{
	SceUInt16 cmdId = 0;
	SceUInt32 reqLen = 0;
	SceUInt32 resLen = 0;
	int ret;

	ret = pdLibJigPacketRecv(&cmdId, s_reqBuf, &reqLen, timeoutMs);
	if (ret < 0)
		return ret;

	if (outCmdId != SCE_NULL)
		*outCmdId = cmdId;

	ret = pdLibJigCmdDispatch(cmdId, s_reqBuf, reqLen, s_resBuf, &resLen);
	if (outResult != SCE_NULL)
		*outResult = ret;

	return pdLibJigPacketSend(cmdId, (SceUInt16)(ret < 0 ? 1 : 0), s_resBuf, resLen);
}
