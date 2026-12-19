#pragma once

class EmailAttachment;
class EmailDraftMessage;
class EmailSmtpInfo;
class StringBase;

extern "C" {
int SceEmailEngine_D4476660(void *account);
int SceEmailEngine_E1DC4A2F(void *account);
int SceEmailEngine_3C529DB1(void *account);
void *SceEmailEngine_972944A5(void *account);
void *SceEmailEngine_B38BC5FB(void *account);
void *SceEmailEngine_BD00A9F1(void *account);
void *SceEmailEngine_04BD344B(void *account);
int SceEmailEngine_8D7D8D85(void *account);
void *SceEmailEngine_246C1BD5(void *account);
void *SceEmailEngine_4B69C62C(void *account);
int SceEmailEngine_4F4F2193(void *account);
int SceEmailEngine_2E77130B(void *account);
const char *SceEmailEngine_350598E0(void *strObj);
int SceEmailEngine_5FFB10EA(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_3C5B6EDE(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_9A5052AB(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_64D0F044(const EmailSmtpInfo *info);
int SceEmailEngine_C322E3E1(const EmailSmtpInfo *info);
int SceEmailEngine_A377D285(const EmailSmtpInfo *info);
int SceEmailEngine_A502374C(const EmailSmtpInfo *info);
StringBase *SceEmailEngine_CB4B2DDC(const EmailAttachment *attachment);
StringBase *SceEmailEngine_B2F60098(const EmailAttachment *attachment);
StringBase *SceEmailEngine_56C70B77(const EmailAttachment *attachment);
int SceEmailEngine_C3F0A31F(const EmailAttachment *attachment);
StringBase *SceEmailEngine_4429D098(const EmailDraftMessage *draft);
StringBase *SceEmailEngine_3B89D1F3(const EmailDraftMessage *draft);
StringBase *SceEmailEngine_43E6D761(const EmailDraftMessage *draft);
StringBase *SceEmailEngine_482CB854(const EmailDraftMessage *draft);
StringBase *SceEmailEngine_FB742FE1(const EmailDraftMessage *draft);
int SceEmailEngine_B629A66C(const EmailDraftMessage *draft);
int SceEmailEngine_C75ACB68(const EmailDraftMessage *draft);
int SceEmailEngine_B2EBD24A(const EmailDraftMessage *draft);
int SceEmailEngine_812E7ADA(const StringBase *strObj);
}
