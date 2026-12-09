/*
 * NGP/kermit/src/application/factTest/pupUpdatePreCond.c
 *
 * Loads and validates PUP auto-update precondition configuration file
 * (PSP2UPDAT.CFG) and checks IDStorage match conditions before launching update.
 */

#include "factTest.h"

#define PUP_CFG_MAX_SIZE (64 * 1024)

int pdTestPupCheckPreCond(const char *confPath, FactPupUpdateConfig *cfg)
{
	SceIoStat st;
	SceUID fd;
	char *buf;
	int nread, ret;

	if (confPath == SCE_NULL || cfg == SCE_NULL)
		return -1;

	if (sceIoGetstat(confPath, &st) < 0)
		return 0; /* No update config present */

	if (st.st_size <= 0 || st.st_size > PUP_CFG_MAX_SIZE) {
		PD_LOG_ERR("pupUpdatePreCond.c", 52, "file size is too large = 0x%x\n",
		           (unsigned)st.st_size);
		return -2;
	}

	buf = (char *)memalign(64, (SceSize)st.st_size + 1);
	if (buf == SCE_NULL)
		return -3;

	fd = sceIoOpen(confPath, SCE_O_RDONLY, 0);
	if (fd < 0) {
		PD_LOG_ERR("pupUpdatePreCond.c", 64, "read %s failure = 0x%x\n", confPath, fd);
		free(buf);
		return fd;
	}

	nread = sceIoRead(fd, buf, (SceSize)st.st_size);
	sceIoClose(fd);
	if (nread != (int)st.st_size) {
		PD_LOG_ERR("pupUpdatePreCond.c", 72, "read conf failure = 0x%x\n", nread);
		free(buf);
		return -4;
	}
	buf[nread] = '\0';

	ret = pdTestPupParseConfig(buf, (SceSize)nread, cfg);
	free(buf);
	if (ret < 0)
		return ret;

	return cfg->updateEnabled ? 1 : 0;
}
