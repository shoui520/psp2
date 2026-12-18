#pragma once

class EmailSmtpInfo;
class StringBase;

extern "C" {
const char *SceEmailEngine_350598E0(void *strObj);
int SceEmailEngine_5FFB10EA(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_3C5B6EDE(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_9A5052AB(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_64D0F044(const EmailSmtpInfo *info);
int SceEmailEngine_C322E3E1(const EmailSmtpInfo *info);
int SceEmailEngine_A377D285(const EmailSmtpInfo *info);
int SceEmailEngine_A502374C(const EmailSmtpInfo *info);
}
