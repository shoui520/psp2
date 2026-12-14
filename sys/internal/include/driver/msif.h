#ifndef SCE_MSIF_H
#define SCE_MSIF_H

#include <stdint.h>

/* SceMsif driver error codes inferred from MSPROAL translation and DMA/media checks. */
#define SCE_MSIF_ERROR_GENERAL			-2143485952	/* 0x803d0000 */
#define SCE_MSIF_ERROR_INVALID_ARGUMENT		-2143485951	/* 0x803d0001 */
#define SCE_MSIF_ERROR_UNALIGNED_BUFFER		-2143485950	/* 0x803d0002 */
#define SCE_MSIF_ERROR_WRITE_DENIED		-2143485949	/* 0x803d0003 */
#define SCE_MSIF_ERROR_DMA_SETUP		-2143485947	/* 0x803d0005 */
#define SCE_MSIF_ERROR_NOT_MOUNTED		-2143485945	/* 0x803d0007 */
#define SCE_MSIF_ERROR_DMA_ALLOC		-2143485944	/* 0x803d0008 */
#define SCE_MSIF_ERROR_CANCELLED		-2143485943	/* 0x803d0009 */
#define SCE_MSIF_ERROR_NOT_READY		-2143485920	/* 0x803d0020 */
#define SCE_MSIF_ERROR_NO_MEDIA			-2143485919	/* 0x803d0021 */
#define SCE_MSIF_ERROR_WRITE_PROTECTED		-2143485918	/* 0x803d0022 */
#define SCE_MSIF_ERROR_MEDIA_READ_ERROR		-2143485917	/* 0x803d0023 */
#define SCE_MSIF_ERROR_MEDIA_WRITE_ERROR	-2143485916	/* 0x803d0024 */
#define SCE_MSIF_ERROR_NOT_SUPPORTED		-2143485915	/* 0x803d0025 */
#define SCE_MSIF_ERROR_MEDIA_FORMAT		-2143485914	/* 0x803d0026 */
#define SCE_MSIF_ERROR_MEDIA_CORRUPT		-2143485913	/* 0x803d0027 */
#define SCE_MSIF_ERROR_MEDIA_CMD_ERROR		-2143485912	/* 0x803d0028 */
#define SCE_MSIF_ERROR_MEDIA_PARAM		-2143485911	/* 0x803d0029 */
#define SCE_MSIF_ERROR_TRANSPORT_TIMEOUT	-2143485910	/* 0x803d002a */
#define SCE_MSIF_ERROR_TRANSPORT_CRC		-2143485909	/* 0x803d002b */
#define SCE_MSIF_ERROR_TRANSPORT_FIFO		-2143485908	/* 0x803d002c */
#define SCE_MSIF_ERROR_TRANSPORT_INT		-2143485907	/* 0x803d002d */
#define SCE_MSIF_ERROR_TRANSPORT_CMD		-2143485906	/* 0x803d002e */
#define SCE_MSIF_ERROR_TRANSPORT_DATA		-2143485905	/* 0x803d002f */
#define SCE_MSIF_ERROR_TRANSPORT_DMA		-2143485904	/* 0x803d0030 */
#define SCE_MSIF_ERROR_TRANSPORT_STATE		-2143485903	/* 0x803d0031 */
#define SCE_MSIF_ERROR_AUTH_GENERAL		-2143485824	/* 0x803d0080 */
#define SCE_MSIF_ERROR_AUTH_CHALLENGE		-2143485823	/* 0x803d0081 */
#define SCE_MSIF_ERROR_AUTH_SIGNATURE		-2143485822	/* 0x803d0082 */
#define SCE_MSIF_ERROR_AUTH_KEY			-2143485821	/* 0x803d0083 */
#define SCE_MSIF_ERROR_AUTH_SESSION		-2143485820	/* 0x803d0084 */

struct MsproalHandle;

/* Complete result of SceMsifForDriver's media-information query. */
typedef struct SceMsInfo {
	int mediaType;
	int writeProtected;
	uint64_t nbytes;
	uint64_t nbytes2;
	uint64_t sector_size;
	uint32_t blockSize;
	uint32_t serialNumber;
	uint32_t assemblyModel;
	uint8_t assemblyMaker;
	uint8_t reservedBeforeDate[3];
	uint8_t assemblyDate[8];
	struct MsproalHandle *handle;
	uint8_t reserved[4];
} SceMsInfo;

int SceMsifForDriver_D0307849(SceMsInfo *info);	/* vitasdk: ksceMsifGetMsInfo */

#endif

int SceMsifForDriver_491E25B5(void);	/* vitasdk: ksceMsifGetSlowModeState */
/* vitasdk: ksceMsifReadSector */
int SceMsifForDriver_58654AA3(uint32_t sector, uint8_t *data, unsigned int count);
uint64_t SceMsifForDriver_855E1E38(void);
int SceMsifForDriver_F997286B(void);
int sceMsifZerofillSector(uint32_t sector, unsigned int count);
int sceMsifDisableSlowCardMode(void);
int sceMsifEnableSlowCardMode(void);
int sceMsifFormat(int mode);
int sceMsifGetMediaId(uint8_t *mediaId);
int sceMsifSwReset(void);
int sceMsifWriteSector(uint32_t sector, uint8_t *data, unsigned int count);
