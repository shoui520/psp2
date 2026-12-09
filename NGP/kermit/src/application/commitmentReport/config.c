/*
 * NGP/kermit/src/application/commitmentReport/config.c
 *
 * Parser for ux0:config.txt (interface selection and network/WLAN parameters)
 * matching commitmentReport (0x81001608..0x81001A94).
 */

#include "commitmentReport.h"

#define CFG_ERR_INVAL   ((int)0x80010016u)
#define CFG_LINE_MAX    256

static char s_tokenLineBuf[CFG_LINE_MAX]; /* 0x81099FFC */
static char s_essidBuf[32];               /* 0x8109A0FC */
static char s_passphraseBuf[32];          /* 0x8109A11C */

/* 0x81001608 */
int commitReadConfigFile(SceUInt32 *outIfType, PdJigNetConfig *outNetCfg)
{
	char pathBuf[16];
	char lineBuf[CFG_LINE_MAX];
	SceUID fd;

	memcpy(pathBuf, "ux0:config.txt", 15u);
	if (outIfType == SCE_NULL || outNetCfg == SCE_NULL)
		return CFG_ERR_INVAL;

	fd = sceIoOpen(pathBuf, 1, 0x104);
	if (fd < 0)
		return fd;

	for (;;) {
		int len = 0;
		char ch = 0;
		char *key;
		char *val;
		int parsedVal = 0;

		while (len < CFG_LINE_MAX) {
			SceSSize n = sceIoRead(fd, &ch, 1u);
			if (n <= 0) {
				sceIoClose(fd);
				return 0;
			}
			if (ch == '\n' || ch == '\r') {
				lineBuf[len] = '\0';
				(void)sceIoRead(fd, &ch, 1u);
				if (ch != '\r' && ch != '\n')
					sceIoLseek(fd, -1, 1);
				++len;
				break;
			}
			lineBuf[len++] = ch;
		}

		if (len == CFG_LINE_MAX) {
			sceIoClose(fd);
			return 0;
		}
		if (lineBuf[0] == '#' || lineBuf[0] == '\0')
			continue;

		strncpy(s_tokenLineBuf, lineBuf, CFG_LINE_MAX);
		key = strtok(s_tokenLineBuf, "=");
		if (key == SCE_NULL)
			continue;

		if (strcmp(key, "if") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				SceUInt8 ifVal;
				sscanf(val, "%i", &parsedVal);
				ifVal = (SceUInt8)parsedVal;
				if (ifVal == 4u)
					*outIfType = COMMIT_IF_WLAN;
				else if (ifVal == 5u)
					*outIfType = COMMIT_IF_USB_ETHER_DOLCE;
				else if (ifVal == 2u)
					*outIfType = COMMIT_IF_USB_ETHER;
				else
					return COMMIT_ERR_INVALID_IF;
			}
		} else if (strcmp(key, "client_ip") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->clientIp = (SceUInt32)parsedVal;
			}
		} else if (strcmp(key, "netmask") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->netmaskBit = (SceUInt8)parsedVal;
			}
		} else if (strcmp(key, "server_port") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->serverPort = (SceUInt16)parsedVal;
			}
		} else if (strcmp(key, "server_ip") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->serverIp = (SceUInt32)parsedVal;
			}
		} else if (strcmp(key, "gateway") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->defaultGw = (SceUInt32)parsedVal;
			}
		} else if (strcmp(key, "essid") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				memset(s_essidBuf, 0, sizeof(s_essidBuf));
				strncpy(s_essidBuf, val, sizeof(s_essidBuf));
				outNetCfg->essid = s_essidBuf;
			}
		} else if (strcmp(key, "enc_format") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				sscanf(val, "%i", &parsedVal);
				outNetCfg->encFormat = (SceUInt8)parsedVal;
			}
		} else if (strcmp(key, "passphrase") == 0) {
			val = strtok(SCE_NULL, "=");
			if (val != SCE_NULL) {
				memset(s_passphraseBuf, 0, sizeof(s_passphraseBuf));
				strncpy(s_passphraseBuf, val, sizeof(s_passphraseBuf));
				outNetCfg->passPhrase = s_passphraseBuf;
			}
		}
	}
}
