#pragma once

#include <scetypes.h>
#include <stdint.h>
#include <driver/bt_hid.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SceBt error codes (0x802fxxxx; official names from psp2kern/bt.h where available) */
#define SCE_BT_ERROR_REG_NOT_READY			(-2144403199)	/* 0x802f0101 */
#define SCE_BT_ERROR_REG_DELETE_NO_ENTRY		(-2144403198)	/* 0x802f0102 */
#define SCE_BT_ERROR_REG_UPDATE_CANNOT_SAVE		(-2144403197)	/* 0x802f0103 */
#define SCE_BT_ERROR_REG_SET_HID_DESC_BAD_ARG		(-2144403195)	/* 0x802f0105 */
#define SCE_BT_ERROR_REG_SET_HID_DESC_NO_REG		(-2144403194)	/* 0x802f0106 */
#define SCE_BT_ERROR_REG_GET_HID_DESC_NO_REG		(-2144403193)	/* 0x802f0107 */
#define SCE_BT_ERROR_REG_GET_HID_DESC_TOO_SHORT		(-2144403192)	/* 0x802f0108 */
#ifndef SCE_BT_ERROR_REG_DELETE_CONNECTING
#define SCE_BT_ERROR_REG_DELETE_CONNECTING		(-2144403191)	/* 0x802f0109 */
#endif
#define SCE_BT_ERROR_INQUIRY_START_BUSY			(-2144402943)	/* 0x802f0201 */
#define SCE_BT_ERROR_CONNECT_START_NO_REG		(-2144402942)	/* 0x802f0202 */
#define SCE_BT_ERROR_CONNECT_START_NOT_CONNECTABLE	(-2144402941)	/* 0x802f0203 */
#define SCE_BT_ERROR_CONNECT_START_BUSY			(-2144402940)	/* 0x802f0204 */
#define SCE_BT_ERROR_DISCONNECT_START_NOT_CONNECTED	(-2144402939)	/* 0x802f0205 */
#define SCE_BT_ERROR_PIN_INVALID_LENGTH			(-2144402938)	/* 0x802f0206 */
#define SCE_BT_ERROR_USER_CONFIRM_NOT_CONNECTED		(-2144402937)	/* 0x802f0207 */
#define SCE_BT_ERROR_SDP_OPEN_NO_L2C			(-2144402936)	/* 0x802f0208 */
#define SCE_BT_ERROR_CONNECT_START_REG_FULL		(-2144402935)	/* 0x802f0209 */
#define SCE_BT_ERROR_CONNECT_START_CONNECTED		(-2144402934)	/* 0x802f020a */
#define SCE_BT_ERROR_CONNECT_START_DELETING		(-2144402930)	/* 0x802f020e */
#define SCE_BT_ERROR_AVDTP_OPEN_NO_L2C			(-2144402175)	/* 0x802f0501 */
#define SCE_BT_ERROR_AVDTP_START_BAD_SERV		(-2144402172)	/* 0x802f0504 */
#define SCE_BT_ERROR_AVDTP_START_BAD_STATE		(-2144402171)	/* 0x802f0505 */
#define SCE_BT_ERROR_AVDTP_STOP_BAD_SERV		(-2144402170)	/* 0x802f0506 */
#define SCE_BT_ERROR_AVDTP_SEND_BAD_STATE		(-2144402168)	/* 0x802f0508 */
#define SCE_BT_ERROR_AVCTP_OPEN_NO_L2C			(-2144401919)	/* 0x802f0601 */
#define SCE_BT_ERROR_AVCTP_SEND_NO_L2C			(-2144401917)	/* 0x802f0603 */
#define SCE_BT_ERROR_AVCTP_NOT_CONNECTED		(-2144401916)	/* 0x802f0604 */
#define SCE_BT_ERROR_AVCTP_SEND_BUSY			(-2144401915)	/* 0x802f0605 */
#define SCE_BT_ERROR_AVCTP_SEND_NO_PRESS		(-2144401914)	/* 0x802f0606 */
#define SCE_BT_ERROR_AVCTP_SEND_NO_RELEASE		(-2144401913)	/* 0x802f0607 */
#define SCE_BT_ERROR_AVCTP_READ_NO_VOLUME		(-2144401912)	/* 0x802f0608 */
#define SCE_BT_ERROR_RFCOMM_OPEN_NO_L2C			(-2144401663)	/* 0x802f0701 */
#define SCE_BT_ERROR_RFCOMM_SEND_NO_CHANNEL		(-2144401661)	/* 0x802f0703 */
#define SCE_BT_ERROR_RFCOMM_SEND_USER_DENIED		(-2144401660)	/* 0x802f0704 */
#define SCE_BT_ERROR_SCO_OPEN_NO_CHANNEL		(-2144401407)	/* 0x802f0801 */
#define SCE_BT_ERROR_SCO_OPEN_BAD_STATE			(-2144401406)	/* 0x802f0802 */
#define SCE_BT_ERROR_SCO_ACCEPT_NO_CHANNEL		(-2144401405)	/* 0x802f0803 */
#define SCE_BT_ERROR_SCO_ACCEPT_BAD_STATE		(-2144401404)	/* 0x802f0804 */
#define SCE_BT_ERROR_SCO_CLOSE_NO_CHANNEL		(-2144401403)	/* 0x802f0805 */
#define SCE_BT_ERROR_SCO_CLOSE_BAD_STATE		(-2144401402)	/* 0x802f0806 */
#define SCE_BT_ERROR_SCO_SEND_NO_CHANNEL		(-2144401401)	/* 0x802f0807 */
#define SCE_BT_ERROR_SCO_SEND_USER_DENIED		(-2144401400)	/* 0x802f0808 */
#define SCE_BT_ERROR_SCO_SEND_BAD_STATE			(-2144401399)	/* 0x802f0809 */
#define SCE_BT_ERROR_SCO_SEND_INVALID_LENGTH		(-2144401398)	/* 0x802f080a */
#define SCE_BT_ERROR_HID_OPEN_NO_L2C			(-2144401151)	/* 0x802f0901 */
#define SCE_BT_ERROR_HID_NOT_CONNECTED			(-2144401148)	/* 0x802f0904 */
#define SCE_BT_ERROR_HID_NO_CAP				(-2144401147)	/* 0x802f0905 */
#define SCE_BT_ERROR_HID_INVALID_REQUEST_TYPE		(-2144401146)	/* 0x802f0906 */
#define SCE_BT_ERROR_HID_INVALID_BUFFER_ADDRESS		(-2144401145)	/* 0x802f0907 */
#define SCE_BT_ERROR_HID_NOT_SUPPORTED			(-2144401142)	/* 0x802f090a */
#define SCE_BT_ERROR_HID_INVALID_REPORT_HEADER		(-2144401141)	/* 0x802f090b */
#define SCE_BT_ERROR_HID_NOT_YET			(-2144401140)	/* 0x802f090c */
#define SCE_BT_ERROR_BNEP_OPEN_NO_L2C			(-2144400895)	/* 0x802f0a01 */
#define SCE_BT_ERROR_BNEP_SEND_NO_CHANNEL		(-2144400893)	/* 0x802f0a03 */
#define SCE_BT_ERROR_BNEP_SEND_INVALID_LENGTH		(-2144400892)	/* 0x802f0a04 */
#define SCE_BT_ERROR_JUMBO_UNLOCK_NOT_OWNER		(-2144400639)	/* 0x802f0b01 */
#define SCE_BT_ERROR_HCI_TX_OVERFLOW			(-2144400638)	/* 0x802f0b02 */
#define SCE_BT_ERROR_ACL_TX_BUF_OVERFLOW		(-2144400637)	/* 0x802f0b03 */
#define SCE_BT_ERROR_ACL_TX_CB_OVERFLOW			(-2144400636)	/* 0x802f0b04 */
#define SCE_BT_ERROR_TIMER_CANCEL_BAD_ID		(-2144400635)	/* 0x802f0b05 */
#define SCE_BT_ERROR_TIMER_CANCEL_NOT_INITIALIZED	(-2144400634)	/* 0x802f0b06 */
#define SCE_BT_ERROR_TIMER_SET_NOT_INITIALIZED		(-2144400633)	/* 0x802f0b07 */
#define SCE_BT_ERROR_TIMER_SET_NO_SPACE			(-2144400632)	/* 0x802f0b08 */
#define SCE_BT_ERROR_COPYIN_FAILED			(-2144400631)	/* 0x802f0b09 */
#define SCE_BT_ERROR_COPYOUT_FAILED			(-2144400630)	/* 0x802f0b0a */
#define SCE_BT_ERROR_GET_NAME_NO_DEVICE			(-2144400383)	/* 0x802f0c01 */
#define SCE_BT_ERROR_CB_TOO_MANY			(-2144400382)	/* 0x802f0c02 */
#define SCE_BT_ERROR_CB_NOT_REGISTERED			(-2144400381)	/* 0x802f0c03 */
#define SCE_BT_ERROR_CB_OVERFLOW			(-2144400380)	/* 0x802f0c04 */
#define SCE_BT_ERROR_AUDIO_START_NOT_CONNECTED		(-2144400127)	/* 0x802f0d01 */
#define SCE_BT_ERROR_AUDIO_START_NO_CAP			(-2144400126)	/* 0x802f0d02 */
#define SCE_BT_ERROR_AUDIO_STOP_NOT_CONNECTED		(-2144400125)	/* 0x802f0d03 */
#define SCE_BT_ERROR_AUDIO_STOP_NO_CAP			(-2144400124)	/* 0x802f0d04 */
#define SCE_BT_ERROR_AUDIO_SEND_NOT_CONNECTED		(-2144400123)	/* 0x802f0d05 */
#define SCE_BT_ERROR_AUDIO_SEND_NOT_STARTED		(-2144400122)	/* 0x802f0d06 */
#define SCE_BT_ERROR_AUDIO_SEND_INVALID_LENGTH		(-2144400121)	/* 0x802f0d07 */
#define SCE_BT_ERROR_AUDIO_RECV_NOT_CONNECTED		(-2144400120)	/* 0x802f0d08 */
#define SCE_BT_ERROR_AUDIO_RECV_NOT_STARTED		(-2144400119)	/* 0x802f0d09 */
#define SCE_BT_ERROR_AUDIO_RECV_INVALID_LENGTH		(-2144400118)	/* 0x802f0d0a */
#define SCE_BT_ERROR_AUDIO_START_INVALID_SERV		(-2144400117)	/* 0x802f0d0b */
#define SCE_BT_ERROR_AUDIO_STOP_INVALID_SERV		(-2144400116)	/* 0x802f0d0c */
#define SCE_BT_ERROR_AUDIO_START_SERV_FAILED		(-2144400115)	/* 0x802f0d0d */
#define SCE_BT_ERROR_AUDIO_STOP_SERV_FAILED		(-2144400114)	/* 0x802f0d0e */
#define SCE_BT_ERROR_AUDIO_FREQ_NOT_CONNECTED		(-2144400113)	/* 0x802f0d0f */
#define SCE_BT_ERROR_AUDIO_SEND_NO_CP			(-2144400112)	/* 0x802f0d10 */
#define SCE_BT_ERROR_BIP_NOT_CONNECTED			(-2144399615)	/* 0x802f0f01 */
#define SCE_BT_ERROR_BIP_OPEN_FAILED			(-2144399614)	/* 0x802f0f02 */
#define SCE_BT_ERROR_BIP_IO_FAILED			(-2144399613)	/* 0x802f0f03 */
#define SCE_BT_ERROR_BIP_INVALID_JPEG			(-2144399612)	/* 0x802f0f04 */
#define SCE_BT_ERROR_BIP_CONNECT_REJECTED		(-2144399611)	/* 0x802f0f05 */
#define SCE_BT_ERROR_BIP_DISCONNECT_REJECTED		(-2144399610)	/* 0x802f0f06 */
#define SCE_BT_ERROR_BIP_PUT_REJECTED			(-2144399609)	/* 0x802f0f07 */
#define SCE_BT_ERROR_BIP_SEND_FAILED			(-2144399608)	/* 0x802f0f08 */
#define SCE_BT_ERROR_BIP_READ_FAILED			(-2144399607)	/* 0x802f0f09 */
#define SCE_BT_ERROR_BIP_THUMBNAIL_MISMATCH		(-2144399605)	/* 0x802f0f0b */
#define SCE_BT_ERROR_BIP_NO_THUMBNAIL			(-2144399604)	/* 0x802f0f0c */
#define SCE_BT_ERROR_BIP_BUSY				(-2144399603)	/* 0x802f0f0d */
#define SCE_BT_ERROR_BIP_PATH_TOO_LONG			(-2144399600)	/* 0x802f0f10 */
#define SCE_BT_ERROR_OPP_NOT_IMPLEMENTED		(-2144399352)	/* 0x802f1008 */
#define SCE_BT_ERROR_NETIF_TX_NO_CONNECTION		(-2144399103)	/* 0x802f1101 */
#define SCE_BT_ERROR_NETIF_RX_NO_BUFFER			(-2144399102)	/* 0x802f1102 */
#define SCE_BT_ERROR_NETIF_RX_ADDRESS_MISMATCH		(-2144399101)	/* 0x802f1103 */
#define SCE_BT_ERROR_NETIF_NOT_READY			(-2144399098)	/* 0x802f1106 */
#define SCE_BT_ERROR_NETIF_NO_DEVICE			(-2144399097)	/* 0x802f1107 */
#define SCE_BT_ERROR_NETIF_RX_NOT_CONNECTED		(-2144399096)	/* 0x802f1108 */
#define SCE_BT_ERROR_NETIF_TX_NOT_CONNECTED		(-2144399095)	/* 0x802f1109 */
#define SCE_BT_ERROR_AVRCP_TOO_LONG_TITLE		(-2144398847)	/* 0x802f1201 */
#define SCE_BT_ERROR_AVRCP_INVALID_PLAY_STATUS		(-2144398846)	/* 0x802f1202 */
#define SCE_BT_ERROR_HFP_NOT_IMPLEMENTED		(-2144398591)	/* 0x802f1301 */
#define SCE_BT_ERROR_TEST_INFO_NOT_CONNECTED		(-2144398335)	/* 0x802f1401 */
#define SCE_BT_ERROR_TEST_ECHO_NOT_CONNECTED		(-2144398334)	/* 0x802f1402 */
#define SCE_BT_ERROR_TEST_ECHO_TOO_LONG			(-2144398333)	/* 0x802f1403 */
#define SCE_BT_ERROR_TEST_ECHO_BUF_NOT_CONNECTED	(-2144398332)	/* 0x802f1404 */
#define SCE_BT_ERROR_CONF_NOT_READY			(-2144398079)	/* 0x802f1501 */
#define SCE_BT_ERROR_CONF_INVALID_VALUE			(-2144398078)	/* 0x802f1502 */
#define SCE_BT_ERROR_CONF_BT_INACTIVE			(-2144398077)	/* 0x802f1503 */
#define SCE_BT_ERROR_CONF_CARD_NOT_FOUND		(-2144398075)	/* 0x802f1505 */
#define SCE_BT_ERROR_CONF_FUNCTION_NOT_FOUND		(-2144398074)	/* 0x802f1506 */
#define SCE_BT_ERROR_CONF_CANT_ENABLE_FUNCTION		(-2144398073)	/* 0x802f1507 */
#define SCE_BT_ERROR_CONF_REGISTER_SUBINTR_HANDLER	(-2144398071)	/* 0x802f1509 */
#define SCE_BT_ERROR_CONF_ENABLE_SUBINTR		(-2144398069)	/* 0x802f150b */
#define SCE_BT_ERROR_CONF_DISABLE_SUBINTR		(-2144398068)	/* 0x802f150c */
#define SCE_BT_ERROR_CONF_ON_TIMEOUT			(-2144398067)	/* 0x802f150d */
#define SCE_BT_ERROR_CONF_OFF_TIMEOUT			(-2144398066)	/* 0x802f150e */
#define SCE_BT_ERROR_CONF_SUSPEND_TIMEOUT		(-2144398065)	/* 0x802f150f */
#define SCE_BT_ERROR_SPP_NOT_CONNECTED			(-2144397822)	/* 0x802f1602 */
#define SCE_BT_ERROR_SPP_TOO_LONG			(-2144397821)	/* 0x802f1603 */
#define SCE_BT_ERROR_STATUS_INVALID_ARG			(-2144397567)	/* 0x802f1701 */
#define SCE_BT_ERROR_STATUS_UNSUPPORTED			(-2144397566)	/* 0x802f1702 */
#define SCE_BT_ERROR_STATUS_NOT_CONNECTED		(-2144397565)	/* 0x802f1703 */
#define SCE_BT_ERROR_STATUS_TEST_MODE_DISABLED		(-2144397564)	/* 0x802f1704 */
#define SCE_BT_ERROR_PAIRING_NOT_ENABLED		(-2144397311)	/* 0x802f1801 */
#define SCE_BT_ERROR_PAIRING_NOT_READY			(-2144397310)	/* 0x802f1802 */
#define SCE_BT_ERROR_PAIRING_REG_FULL			(-2144397309)	/* 0x802f1803 */
#define SCE_BT_ERROR_PAIRING_TIMEOUT			(-2144397308)	/* 0x802f1804 */
#define SCE_BT_ERROR_IN_INTR_CONTEXT			(-2144397055)	/* 0x802f1901 */
#define SCE_BT_ERROR_TOO_MANY_CONNECTION		(-2144390143)	/* 0x802f3401 */
#define SCE_BT_ERROR_TOO_MANY_HID			(-2144390142)	/* 0x802f3402 */
#define SCE_BT_ERROR_HID_VU_INVALID_DEVICE		(-2144387071)	/* 0x802f4001 */
#define SCE_BT_ERROR_HID_VU_ALREADY_REGISTERED		(-2144387070)	/* 0x802f4002 */
#define SCE_BT_ERROR_HID_VU_NOT_REGISTERED		(-2144387069)	/* 0x802f4003 */
#define SCE_BT_ERROR_HID_VU_NOT_CONNECTED		(-2144387068)	/* 0x802f4004 */
#define SCE_BT_ERROR_HID_VU_BUSY			(-2144387067)	/* 0x802f4005 */
#define SCE_BT_ERROR_HID_VU_NO_CHANNEL			(-2144387066)	/* 0x802f4006 */
#define SCE_BT_ERROR_HID_VU_INVALID_LENGTH		(-2144387065)	/* 0x802f4007 */
#define SCE_BT_ERROR_HID_VU_COPYIN_FAILED		(-2144387064)	/* 0x802f4008 */
#define SCE_BT_ERROR_DEVICE_ID_NOT_FOUND		(-2144382975)	/* 0x802f5001 */

int sceBtAvrcpReadVolume(uint64_t deviceAddress);
int sceBtAvrcpSendButton(uint64_t deviceAddress, int button);
int sceBtAvrcpSendVolume(uint64_t deviceAddress, int volume);
int sceBtAvrcpSetPlayStatus(int status);
int sceBtAvrcpSetTitle(const void *title, unsigned int length);
int sceBtDeleteRegisteredInfo(uint64_t deviceAddress);
int sceBtFreqAudio(uint64_t deviceAddress);
int sceBtGetConfiguration(void);
int sceBtGetConnectingInfo(uint64_t deviceAddress);
int sceBtGetDeviceId(uint64_t deviceAddress, void *buffer);
int sceBtGetDeviceName(uint64_t deviceAddress, char *buffer);
int sceBtGetInfoForTest(uint64_t deviceAddress, void *buffer);
int sceBtGetLastError(void);
int sceBtGetRegisteredInfo(uint64_t deviceAddress, void *buffer, int maxCount);
int sceBtGetStatusForTest(int selector, void *buffer, int size);
int sceBtHfpGetCurrentPhoneNumber(void);
int sceBtHfpRequest(void);
int sceBtHidGetReportDescriptor(uint64_t deviceAddress, void *buffer, unsigned int capacity);
int sceBtHidTransfer(uint64_t deviceAddress, struct _SceBtHidRequest *request);
int sceBtHidVuGetReportFeature(uint64_t deviceAddress, uint8_t reportId);
int sceBtHidVuGetReportInput(uint64_t deviceAddress, uint8_t reportId);
int sceBtHidVuReadEvent(void *buffer, int maxCount);
int sceBtHidVuRegisterCallback(SceUID callback, int vendorId, int productId);
int sceBtHidVuSetInterruptOutput(uint64_t deviceAddress, const void *data, int length);
int sceBtHidVuSetReportFeature(uint64_t deviceAddress, const void *data, int length);
int sceBtHidVuSetReportOutput(uint64_t deviceAddress, const void *data, int length);
int sceBtHidVuUnregisterCallback(void);
int sceBtPairingOOB(void);
int sceBtPushBip(uint64_t deviceAddress, const void *path, unsigned int length);
int sceBtPushOpp(void);
struct SceBtEvent;
int sceBtReadEvent(struct SceBtEvent *events, int maxCount);
int sceBtRecvAudio(uint64_t deviceAddress, void *buffer, SceSize size);
int sceBtRecvBip(const void *path, unsigned int length);
int sceBtRecvOpp(void);
int sceBtRecvSpp(uint64_t deviceAddress, void *data, int length);
int sceBtRegisterCallback(SceUID callback, uint64_t eventMask);
int sceBtReplyPinCode(unsigned int mac0, unsigned int mac1, unsigned char *code, SceSize length);
int sceBtReplyUserConfirmation(unsigned int mac0, unsigned int mac1, int accepted);
int sceBtSendAudio(uint64_t deviceAddress, void *buffer, SceSize size);
int sceBtSendL2capEchoRequestForTest(uint64_t deviceAddress, const void *data, unsigned int length);
int sceBtSendSpp(uint64_t deviceAddress, const void *data, unsigned int length);
int sceBtSetConfiguration(int configuration);
int sceBtSetContentProtection(int protection);
int sceBtSetInquiryResultForTest(const void *resultBuffer);
int sceBtSetInquiryScan(int enabled);
int sceBtSetL2capEchoResponseBufferForTest(uint64_t deviceAddress, uint8_t *buffer, int capacity);
int sceBtSetStatusForTest(int selector, void *buffer, int size);
int sceBtStartAudio(uint64_t deviceAddress, int profile);
int sceBtStartConnect(unsigned int mac0, unsigned int mac1);
int sceBtStartDisconnect(unsigned int mac0, unsigned int mac1);
int sceBtStartInquiry(void);
int sceBtStopAudio(uint64_t deviceAddress, int profile);
int sceBtStopInquiry(void);
int sceBtUnregisterCallback(SceUID callback);

#ifdef __cplusplus
}
#endif
