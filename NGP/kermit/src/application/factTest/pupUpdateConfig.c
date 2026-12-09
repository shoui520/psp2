/*
 * NGP/kermit/src/application/factTest/pupUpdateConfig.c
 *
 * Parses PUP auto-update directives (Update, Format, Finish, Restart,
 * ForceUpdate, IDCheck, IDCheckValue, IDWrite, IDWriteValue).
 */

#include "factTest.h"

int pdTestPupParseConfig(const char *buf, SceSize len, FactPupUpdateConfig *cfg)
{
	char *copy;
	char *line, *saveptr = SCE_NULL;

	if (buf == SCE_NULL || cfg == SCE_NULL || len == 0)
		return -1;

	memset(cfg, 0, sizeof(*cfg));
	copy = (char *)malloc(len + 1);
	if (copy == SCE_NULL)
		return -2;
	memcpy(copy, buf, len);
	copy[len] = '\0';

	line = strtok_r(copy, "\r\n", &saveptr);
	while (line != SCE_NULL) {
		char key[32];
		unsigned val = 0;

		memset(key, 0, sizeof(key));
		if (sscanf(line, "%31[^= \t] = %x", key, &val) == 2 ||
		    sscanf(line, "%31[^= \t]=%x", key, &val) == 2) {
			if (strcmp(key, "Update") == 0) {
				cfg->updateEnabled = val;
				PD_LOG_DBG("pupUpdateConfig.c", 64, "PUP %s = 0x%02X[Group:%d]\n", "Update", val, 0);
			} else if (strcmp(key, "Format") == 0) {
				cfg->formatEnabled = val;
				PD_LOG_DBG("pupUpdateConfig.c", 68, "PUP %s = 0x%02X[Group:%d]\n", "Format", val, 0);
			} else if (strcmp(key, "Finish") == 0) {
				cfg->finishAction = val;
			} else if (strcmp(key, "Restart") == 0) {
				cfg->restartEnabled = val;
			} else if (strcmp(key, "ForceUpdate") == 0) {
				cfg->forceUpdate = val;
			} else if (strcmp(key, "IDCheck") == 0) {
				cfg->idCheckOffset[0][0] = (SceUInt8)val;
			} else if (strcmp(key, "IDCheckValue") == 0) {
				cfg->idCheckValue[0][0] = (SceUInt8)val;
			} else if (strcmp(key, "IDWrite") == 0) {
				cfg->idWriteOffset[0][0] = (SceUInt8)val;
			} else if (strcmp(key, "IDWriteValue") == 0) {
				cfg->idWriteValue[0][0] = (SceUInt8)val;
			}
		}
		line = strtok_r(SCE_NULL, "\r\n", &saveptr);
	}

	free(copy);
	return 0;
}
