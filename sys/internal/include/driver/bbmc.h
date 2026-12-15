#pragma once

#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>

/* SceBbmc errors (0x8033xxxx; no SDK header names them) */
#define SCE_BBMC_ERROR_FATAL			(-2144141311)	/* 0x80330001 */
#define SCE_BBMC_ERROR_INVALID_PARAM		(-2144141310)	/* 0x80330002 */
#define SCE_BBMC_ERROR_ALREADY_OFF		(-2144141309)	/* 0x80330003 */
#define SCE_BBMC_ERROR_ALREADY_INITIALIZED	(-2144141308)	/* 0x80330004 */
#define SCE_BBMC_ERROR_NO_MEMORY		(-2144141307)	/* 0x80330005 */
#define SCE_BBMC_ERROR_INVALID_STATE		(-2144141306)	/* 0x80330006 */
#define SCE_BBMC_ERROR_SUBSCRIBER_FULL		(-2144141305)	/* 0x80330007 */
#define SCE_BBMC_ERROR_BUSY			(-2144141304)	/* 0x80330008 */
#define SCE_BBMC_ERROR_BUFFER_TOO_SMALL		(-2144141303)	/* 0x80330009 */
#define SCE_BBMC_ERROR_SUSPENDING		(-2144141302)	/* 0x8033000a */
#define SCE_BBMC_ERROR_SUSPENDED		(-2144141301)	/* 0x8033000b */
#define SCE_BBMC_ERROR_UPDATER_STATE		(-2144141300)	/* 0x8033000c */
#define SCE_BBMC_ERROR_SCAN_IN_PROGRESS		(-2144141299)	/* 0x8033000d */
#define SCE_BBMC_ERROR_UNSUPPORTED_COMMAND	(-2144141298)	/* 0x8033000e */

#define BBMC_QMI_ERROR_INVALID_COMMAND		(-2144141055)	/* 0x80330101 */
#define BBMC_QMI_ERROR_UNEXPECTED_STATE		(-2144141054)	/* 0x80330102 */
#define BBMC_QMI_ERROR_INVALID_PACKET		(-2144140799)	/* 0x80330201 */
#define BBMC_QMI_ERROR_FIFO_EMPTY		(-2144140798)	/* 0x80330202 */
#define BBMC_QMI_ERROR_FIFO_FULL		(-2144140797)	/* 0x80330203 */
#define BBMC_QMI_ERROR_HEADER_SIZE		(-2144140543)	/* 0x80330301 */
#define BBMC_QMI_ERROR_INVALID_RESPONSE		(-2144140542)	/* 0x80330302 */
#define BBMC_QMI_ERROR_NO_CLIENT		(-2144140541)	/* 0x80330303 */
#define BBMC_QMI_ERROR_CLIENT_MISMATCH		(-2144140540)	/* 0x80330304 */
#define BBMC_QMI_ERROR_CLIENT_UNBOUND		(-2144140539)	/* 0x80330305 */
#define BBMC_QMI_ERROR_TIMEOUT			(-2144140538)	/* 0x80330306 */

#define BBMC_UART_ERROR_QUEUE_FULL		(-2144140288)	/* 0x80330400 */
#define BBMC_UART_ERROR_DUPLICATE_FRAME		(-2144140287)	/* 0x80330401 */
#define BBMC_UART_ERROR_INVALID_ACK		(-2144140286)	/* 0x80330402 */
#define BBMC_UART_ERROR_ACK_QUEUE_FULL		(-2144140285)	/* 0x80330403 */
#define BBMC_UART_ERROR_ACK_MISSING		(-2144140284)	/* 0x80330404 */
#define BBMC_UART_ERROR_RX_OVERFLOW		(-2144140283)	/* 0x80330405 */
#define BBMC_UART_ERROR_FRAME_INCOMPLETE	(-2144140282)	/* 0x80330406 */
#define BBMC_UART_ERROR_FRAME_CRC		(-2144140281)	/* 0x80330407 */

#define BBMC_NETIF_ERROR_NOT_READY		(-2144140031)	/* 0x80330501 */
#define BBMC_NETIF_ERROR_POWER_EVENT		(-2144140030)	/* 0x80330502 */
#define BBMC_NETIF_ERROR_CONTROL_BUSY		(-2144140029)	/* 0x80330503 */
#define BBMC_NETIF_ERROR_CONNECT_PENDING	(-2144140028)	/* 0x80330504 */
#define BBMC_NETIF_ERROR_CONNECT_FAILED		(-2144140027)	/* 0x80330505 */
#define BBMC_NETIF_ERROR_ALREADY_CONNECTED	(-2144140026)	/* 0x80330506 */
#define BBMC_NETIF_ERROR_RETRY_OR_DISCONNECT	(-2144140025)	/* 0x80330507 */
#define BBMC_NETIF_ERROR_NOT_CONNECTED		(-2144140024)	/* 0x80330508 */
#define BBMC_NETIF_ERROR_ABORTED		(-2144140023)	/* 0x80330509 */

#define BBMC_SWDL_ERROR_CRC			(-2144139520)	/* 0x80330700 */
#define BBMC_SWDL_ERROR_HEX_FORMAT		(-2144139519)	/* 0x80330701 */
#define BBMC_SWDL_ERROR_NV_MAGIC		(-2144139518)	/* 0x80330702 */
#define BBMC_SWDL_ERROR_PARTITION_TABLE		(-2144139517)	/* 0x80330703 */
#define BBMC_SWDL_ERROR_BACKUP_MAGIC		(-2144139516)	/* 0x80330704 */
#define BBMC_SWDL_ERROR_NO_ITEMS		(-2144139515)	/* 0x80330705 */
#define BBMC_SWDL_ERROR_TIMEOUT			(-2144139514)	/* 0x80330706 */
#define BBMC_SWDL_ERROR_PORT_CREATE		(-2144139513)	/* 0x80330707 */
#define BBMC_SWDL_ERROR_PROTOCOL		(-2144139512)	/* 0x80330708 */
#define BBMC_SWDL_ERROR_SPC_REJECTED		(-2144139511)	/* 0x80330709 */
#define BBMC_SWDL_ERROR_RX_OVERFLOW		(-2144139510)	/* 0x8033070a */
#define BBMC_SWDL_ERROR_TRAILER_MAGIC		(-2144139509)	/* 0x8033070b */
#define BBMC_SWDL_ERROR_BUILD_ID		(-2144139508)	/* 0x8033070c */
#define BBMC_SWDL_ERROR_NEED_CHUNK		(-2144139507)	/* 0x8033070d */
#define BBMC_SWDL_ERROR_INVALID_IMAGE		(-2144139506)	/* 0x8033070e */
#define BBMC_SWDL_ERROR_NO_ARCHIVE_VERSION	(-2144139505)	/* 0x8033070f */
#define BBMC_SWDL_ERROR_TRANSPORT_RESET		(-2144139504)	/* 0x80330710 */
#define BBMC_SWDL_ERROR_DOWNLOAD_MODE		(-2144139503)	/* 0x80330711 */

#define BBMC_TRANSPORT_ERROR_UART_BUSY		(-2144133119)	/* 0x80332001 */
#define BBMC_TRANSPORT_ERROR_UART_DISABLED	(-2144133118)	/* 0x80332002 */
#define BBMC_TRANSPORT_ERROR_USB_SUBSCRIBER_FULL (-2144132863)	/* 0x80332101 */
#define BBMC_USB_HOST_ERROR_NOT_INITIALIZED	(-2144132607)	/* 0x80332201 */
#define BBMC_USB_HOST_ERROR_DISCONNECTED	(-2144132606)	/* 0x80332202 */
#define BBMC_USB_HOST_ERROR_NOT_ATTACHED	(-2144132605)	/* 0x80332203 */
#define BBMC_USB_HOST_ERROR_CHANNEL_BUSY	(-2144132604)	/* 0x80332204 */
#define BBMC_USB_HOST_ERROR_DESCRIPTOR		(-2144132603)	/* 0x80332205 */
#define BBMC_USB_HOST_ERROR_CANCELLED		(-2144132602)	/* 0x80332206 */
#define BBMC_USB_HOST_ERROR_CALLBACK_FULL	(-2144132601)	/* 0x80332207 */

#define BBMC_QMI_CALL_END_ERROR_BASE		0x80333000U
#define BBMC_QMI_ERR_BASE			0x80335000U
#define BBMC_QMI_ERR_INTERNAL			(-2144120829)	/* 0x80335003: QMI_ERR_INTERNAL */
#define BBMC_QMI_ERR_ABORTED			(-2144120828)	/* 0x80335004: QMI_ERR_ABORTED */
#define BBMC_QMI_ERR_INCORRECT_PIN		(-2144120820)	/* 0x8033500c: QMI_ERR_INCORRECT_PIN */
#define BBMC_QMI_ERR_NOT_PROVISIONED		(-2144120816)	/* 0x80335010: QMI_ERR_NOT_PROVISIONED */
#define BBMC_QMI_ERR_DEVICE_IN_USE		(-2144120807)	/* 0x80335019: QMI_ERR_DEVICE_IN_USE */
#define BBMC_QMI_ERR_NO_EFFECT			(-2144120806)	/* 0x8033501a: QMI_ERR_NO_EFFECT */
#define BBMC_QMI_ERR_PIN_BLOCKED		(-2144120797)	/* 0x80335023: QMI_ERR_PIN_BLOCKED */
#define BBMC_QMI_ERR_UIM_UNINITIALIZED		(-2144120795)	/* 0x80335025: QMI_ERR_UIM_UNINITIALIZED */
#define BBMC_QMI_ERR_INVALID_OPERATION		(-2144120785)	/* 0x8033502f: QMI_ERR_INVALID_OPERATION */

typedef struct BbmcSubscribeFeatureIdParam {
	SceInt32 subscriberId;
	SceUID callbackId;
	SceUInt32 featureId;
	SceUInt32 eventMask;
} BbmcSubscribeFeatureIdParam;

typedef struct BbmcUpdatePackage {
	SceUInt32 chunkCount;
	SceUInt32 chunkIndex;
	void *buffer;
	SceSize size;
} BbmcUpdatePackage;

typedef struct BbmcDriverInfo {
	SceInt32 currentState;
	SceInt32 targetState;
	SceUInt32 firstBootReply;
	SceUInt32 secondBootReply;
} BbmcDriverInfo;

_Static_assert(sizeof(BbmcSubscribeFeatureIdParam) == 16,
	"BBMC subscription record size");
_Static_assert(offsetof(BbmcSubscribeFeatureIdParam, callbackId) == 4 &&
	offsetof(BbmcSubscribeFeatureIdParam, featureId) == 8 &&
	offsetof(BbmcSubscribeFeatureIdParam, eventMask) == 12,
	"BBMC subscription record layout");
_Static_assert(sizeof(BbmcUpdatePackage) == 16,
	"BBMC update package size");
_Static_assert(offsetof(BbmcUpdatePackage, chunkIndex) == 4 &&
	offsetof(BbmcUpdatePackage, buffer) == 8 &&
	offsetof(BbmcUpdatePackage, size) == 12,
	"BBMC update package layout");
_Static_assert(sizeof(BbmcDriverInfo) == 16, "BBMC driver information size");
_Static_assert(offsetof(BbmcDriverInfo, targetState) == 4 &&
	offsetof(BbmcDriverInfo, firstBootReply) == 8 &&
	offsetof(BbmcDriverInfo, secondBootReply) == 12,
	"BBMC driver information layout");

/* name unknown: the network's last reject cause and reason, as the caller's
 * byte buffer receives them */
typedef struct __attribute__((packed)) BbmcRejectCause {
	SceUInt32 cause;
	SceUInt32 reason;
} BbmcRejectCause;

struct BbmcNetworkInfo;
struct BbmcNetworkScanInfo;
struct BbmcCallEndReason;
struct BbmcProactiveCmd;
struct BbmcTerminalResponse;
struct QmiCat2CommandOptions;
struct BbmcFileRefreshDetail;
struct BbmcSimFile;
struct BbmcSimContentInfo;
struct BbmcControlKeyParam;
struct QmiIndexedResponse;
struct BbmcModemConfigurationLeaf;
struct BbmcUnblockPinParam;
struct BbmcStringPair;
struct BbmcStringSet;
struct BbmcStringPairList;

/* bbmc.c */
int SceBbmcForDriver_D98DB926(void);
int SceBbmcForDriver_D16D0845(void);
int sceBbmcNetworkScanStartForDriver(int subscriberId);
int sceBbmcNetworkScanDoneForDriver(int subscriberId, struct BbmcNetworkScanInfo *scan);
int sceBbmcNetworkScanAbortForDriver(int subscriberId);
int sceBbmcNetworkAttachForDriver(int subscriberId, SceInt32 attach);
int sceBbmcPacketReleasePDPContextForDriver(int subscriberId);
int sceBbmcPacketGetLastCallEndReasonForDriver(int subscriberId, struct BbmcCallEndReason *reason);
int sceBbmcPacketIfSetControlFlagForDriver(int subscriberId, SceUInt32 flags);
int sceBbmcPacketIfClearControlFlagForDriver(int subscriberId, SceUInt32 flags);
int sceBbmcPacketIfGetControlFlagForDriver(int subscriberId, SceUInt32 *flags);
int sceBbmcPacketGetCurrentBearerTechForDriver(int subscriberId, SceUInt32 *bearer);
int sceBbmcGetFailureInfoForDriver(SceInt32 *transition);
int sceBbmcGetProactiveCmdForDriver(int subscriberId, struct BbmcProactiveCmd *command);
int sceBbmcTerminalResponseCmdForDriver(int subscriberId, const struct BbmcTerminalResponse *response);
int sceBbmcEnvelopeCmdForDriver(int subscriberId, const struct QmiCat2CommandOptions *options);
int sceBbmcGetFileRefreshDetailForDriver(int subscriberId, struct BbmcFileRefreshDetail *detail);
int sceBbmcFileRefreshResponseForDriver(int subscriberId, SceUInt32 response);
int sceBbmcReadSimContentStartForDriver(int subscriberId, const struct BbmcSimFile *file);
int sceBbmcReadSimContentDoneForDriver(int subscriberId, struct BbmcSimContentInfo *content);
int sceBbmcDepersonalizeCKForDriver(int subscriberId, const struct BbmcControlKeyParam *param);
int sceBbmcUnblockCKForDriver(int subscriberId, const struct BbmcControlKeyParam *param);
int sceBbmcGetCKStatusForDriver(int subscriberId, SceUInt32 featureId, struct QmiIndexedResponse *status);
int sceBbmcGetIdStorageFrom3GModuleForDriver(int subscriberId, struct BbmcModemConfigurationLeaf *leaf);
int sceBbmcDLUpdaterGetLatestArchiveVersionForDriver(int subscriberId, SceUInt32 *version);
int sceBbmcNetGetRejectCauseForDriver(int subscriberId, BbmcRejectCause *cause);
int sceBbmcSimGetPLMNModeBitForDriver(int subscriberId, SceUInt32 *value);
int sceBbmcGetComFirmVersionForDriver(int subscriberId, char *revision, SceSize size);
int sceBbmcGetNetworkInfoForDriver(struct BbmcNetworkInfo *info);
int sceBbmcSubscribeFeatureIdForDriver(BbmcSubscribeFeatureIdParam *parameters);
int sceBbmcUnsubscribeFeatureForDriver(int subscriberId);
int sceBbmcClearEventForDriver(int subscriberId, SceUInt32 eventMask);
int sceBbmcResumeSubscriberCallbackForDriver(int subscriberId);
int sceBbmcTurnOnForDriver(int subscriberId);
int sceBbmcTurnOffForDriver(int subscriberId);
int sceBbmcGetPinStatusForDriver(int subscriberId, SceUInt32 *status, SceUInt16 *retries);
int sceBbmcUnblockPinForDriver(int subscriberId, struct BbmcUnblockPinParam *parameters);
int sceBbmcVerifyPinForDriver(int subscriberId, const void *pin, SceSize length);
int sceBbmcSMSGetListStartForDriver(int subscriberId);
int sceBbmcSMSGetListDoneForDriver(int subscriberId, SceUInt32 *count, SceUInt32 *indices,
	SceUInt32 capacity);
int sceBbmcSMSReadStartForDriver(int subscriberId, SceUInt32 memoryIndex);
int sceBbmcSMSReadDoneForDriver(int subscriberId, void *data, SceUInt32 *format);
int sceBbmcSMSReadAckForDriver(int subscriberId, SceUInt32 memoryIndex, SceUInt32 deleteMessage);
int sceBbmcSMSSendForDriver(int subscriberId, const void *data, SceSize length, SceUInt32 format);
int sceBbmcGetDriverInfoForDriver(int subscriberId, BbmcDriverInfo *info);
int sceBbmcReserveOperationModeForDriver(int subscriberId, SceUInt32 operationMode);
int sceBbmcSetupGetValueStartForDriver(int subscriberId, SceUInt32 type);
int sceBbmcSetupGetValueDoneForDriver(int subscriberId, SceUInt32 type, void *output, SceSize size);
int sceBbmcSetupSetValueForDriver(int subscriberId, SceUInt32 type, const void *input,
	SceSize size);
int sceBbmcSetLPMModeForDriver(int subscriberId, int mode);
int sceBbmcDLQBackupEFSNVForDriver(int subscriberId, const struct BbmcStringPair *parameters);
int sceBbmcDLQRestoreEFSNVForDriver(int subscriberId, const struct BbmcStringPair *parameters);
int sceBbmcDLQDownloadSafeImageForDriver(int subscriberId, const struct BbmcStringSet *parameters);
int sceBbmcDLQDownloadSlotImageForDriver(int subscriberId,
	const struct BbmcStringPairList *parameters);
int sceBbmcDLGetSwdlErrorForDriver(int subscriberId, SceInt32 *error);
int sceBbmcDLQAbortForDriver(int subscriberId);
int sceBbmcDLQConfirmChangePartitionForDriver(int subscriberId);
int sceBbmcDLUpdaterStartForDriver(int subscriberId, BbmcUpdatePackage *package);
int sceBbmcDLUpdaterContinueForDriver(int subscriberId, BbmcUpdatePackage *package);
int sceBbmcDLUpdaterGetArchiveVersionForDriver(int subscriberId, SceUInt32 *version);
int sceBbmcDLUpdaterGetSequenceForDriver(int subscriberId, SceUInt32 *firstStatus,
	SceUInt32 *secondStatus, BbmcDriverInfo *info);
int sceBbmcDLUpdaterGetPkgIdForDriver(int subscriberId, SceUInt32 *pkgId);
/* not written in C yet: the prototype follows update_mgr's use (bbmc_status.c) */
int sceBbmcDLUpdaterCheckComVersionForDriver(int subscriberId, SceUInt32 *matches);

/* usb_extif.c */
int sceBbmcUsbExtIfStart(int mode);
int sceBbmcUsbExtIfStop(void);
int sceBbmcUsbExtIfRead(unsigned int channel, void *data, SceSize length);
int sceBbmcUsbExtIfWrite(unsigned int channel, const void *data, SceSize length);
