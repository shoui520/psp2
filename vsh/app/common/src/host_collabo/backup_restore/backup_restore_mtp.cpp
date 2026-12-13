/*
 * backup_restore_mtp.cpp: the backup image's transfer to and from the MTP host (a file name of
 * ours). mtpInitAndWait, mtpGetNumOfEntries, mtpGetTargetAttr, mtpRead, mtpWrite, mtpRemove,
 * mtpCreate, SendOverMtp, ReceiveOverMtp, GetSystemBackupImageListOverMtp,
 * DeleteBackupImageOverMtp and GetSystemFreeSpaceOverMtp are Sony's names (the 0.995 build's
 * messages); the others are ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <kernel/threadmgr.h>
#include <rtc.h>
#include <std/stdlib.h>
#include <std/string.h>

#include "../../mtp_client/mtp_client_internal.h"
#include "backup_restore_internal.h"

#define MTP_CONNECT_TIMEOUT	3000000		/* us */
#define MTP_CONNECT_POLL	10000		/* us */
#define MTP_METADATA_SIZE	0x2000
#define MTP_TRANSFER_SIZE	0x100000	/* what one read or write moves */
#define MTP_WRITE_SIZE_SLOW	0x80000
#define MTP_WRITE_SIZE_MIN	0x10000

/* the host's state: 3 and 4 are connected */
#define MTP_HOST_STATE_CONNECTED	3
#define MTP_HOST_STATE_ERROR		5

/* SetDataPhaseResult's MTP response codes */
#define MTP_RESPONSE_OK			0x2001
#define MTP_RESPONSE_ERROR		0xA004

/* GetSpecifiedMetadata's property: the object's dateTimeUpdated */
#define MTP_PROPERTY_DATE_TIME_UPDATED	14

/* GetHostStorageSize's storage: where the system backups go */
#define MTP_STORAGE_SYSTEM_BACKUP	6

#pragma pack(push, 4)
struct MtpHostStorageSize {
	SceUInt64 total;
	SceUInt64 free;
	int available;
	char reserved[8];
};
#pragma pack(pop)

static MtpClient s_mtpClient;
static char s_mtpMetadata[MTP_METADATA_SIZE];
static char s_mtpBuffer[MTP_TRANSFER_SIZE];
static char s_mtpRootFolder[] = "/";	/* in .data: what mtpCreate copies for a file at the root */

/* initializes the client and waits for the host to connect */
int mtpInitAndWait(MtpClient *client)
{
	MtpClientStatus status;
	SceUInt64 start;
	int ret;

	BACKUP_RESTORE_ASSERT(client != NULL);
	ret = SceMtpClient_99E4CEED(client);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	start = sceKernelGetSystemTimeWide();
	for (;;) {
		if (sceKernelGetSystemTimeWide() - start > MTP_CONNECT_TIMEOUT) {
			BACKUP_RESTORE_PRINT_ERROR();
			ret = SCE_BACKUP_RESTORE_ERROR_MTP_TIMEOUT;
			break;
		}
		ret = SceMtpClient_BF23FD43(client, &status);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		switch (status.state) {
		case MTP_HOST_STATE_CONNECTED:
		case MTP_HOST_STATE_CONNECTED + 1:
			return 0;
		case MTP_HOST_STATE_ERROR:
			BACKUP_RESTORE_PRINT_ERROR();
			return SCE_BACKUP_RESTORE_ERROR_MTP_HOST_STATE;
		}
		sceKernelDelayThread(MTP_CONNECT_POLL);
	}
	if (SceMtpClient_8313A28C(&s_mtpClient) != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

/* the number of objects in the folder parentId */
static inline int mtpGetNumOfObject(MtpClient *client, int parentId, int *num)
{
	int handle;
	int count = 0;
	int ret;

	BACKUP_RESTORE_ASSERT(client != NULL);
	ret = SceMtpClient_B59EF409(client, parentId, 0, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = SceMtpClient_91EE6358(client, handle, &count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	*num = count;
	return 0;
}

/* the files, then the folders, in the folder parentId */
int mtpGetNumOfEntries(MtpClient *client, int parentId, MtpEntry **entries, int *num)
{
	MtpEntry *list = NULL;
	XmlResult *results;
	SceUInt64 remaining;
	int handle;
	SceSize received;
	int count = 0;
	int fileCount;
	int folderCount;
	int ret;
	int i;

	BACKUP_RESTORE_ASSERT(entries != NULL && num != NULL);
	ret = mtpGetNumOfObject(client, parentId, &count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}

	ret = SceMtpClient_D560E789(client, parentId, 0, count, 0, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	ret = SceMtpClient_C4CDB80A(client, handle, s_mtpMetadata, sizeof(s_mtpMetadata),
				    &received, &remaining);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else if (received >= sizeof(s_mtpMetadata)) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = SCE_BACKUP_RESTORE_ERROR_MTP_METADATA;
	}
	SceMtpClient_041DE727(client, handle, ret != 0 ? MTP_RESPONSE_ERROR : MTP_RESPONSE_OK);
	if (SceMtpClient_76323C27(client, handle) != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	if (ret != 0)
		goto out;

	list = (MtpEntry *)sce_paf_malloc(count * sizeof(MtpEntry));
	if (list == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
		goto out;
	}
	for (i = 0; i < count; i++) {
		list[i].name[0] = '\0';
		list[i].ohfi = -1;
		list[i].type = 0;
	}
	results = (XmlResult *)sce_paf_malloc(count * sizeof(XmlResult));
	if (results == NULL) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
		goto out;
	}

	/* each attribute is read as text into the entry's name, then converted */
	for (i = 0; i < count; i++) {
		results[i].name = "ohfi";
		results[i].value = list[i].name;
		list[i].name[0] = '\0';
	}
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/file/", NULL,
			  0, results, count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto free_results;
	}
	for (fileCount = 0; fileCount < count; fileCount++) {
		if (results[fileCount].value[0] == '\0')
			break;
		list[fileCount].ohfi = sce_paf_atoi(results[fileCount].value);
		list[fileCount].type = MTP_ENTRY_FILE;
	}
	for (i = 0; i < count; i++) {
		results[i].name = "size";
		results[i].value = list[i].name;
		list[i].name[0] = '\0';
	}
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/file/", NULL,
			  0, results, count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto free_results;
	}
	for (i = 0; i < count; i++) {
		if (results[i].value[0] == '\0')
			break;
		list[i].size = sce_paf_atoll(results[i].value);
	}
	for (i = 0; i < count; i++) {
		results[i].name = "name";
		results[i].value = list[i].name;
		list[i].name[0] = '\0';
	}
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/file/", NULL,
			  0, results, count);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto free_results;
	}

	folderCount = count - fileCount;
	for (i = 0; i < folderCount; i++) {
		results[i].name = "ohfi";
		results[i].value = list[fileCount + i].name;
		list[fileCount + i].name[0] = '\0';
	}
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/folder/",
			  NULL, 0, results, folderCount);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto free_results;
	}
	for (i = 0; i < folderCount; i++) {
		if (results[i].value[0] == '\0')
			break;
		list[fileCount + i].ohfi = sce_paf_atoi(results[i].value);
		list[fileCount + i].type = MTP_ENTRY_FOLDER;
		list[fileCount + i].size = 0;
	}
	for (i = 0; i < folderCount; i++) {
		results[i].name = "name";
		results[i].value = list[fileCount + i].name;
		list[fileCount + i].name[0] = '\0';
	}
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/folder/",
			  NULL, 0, results, folderCount);
	if (ret != 0)
		BACKUP_RESTORE_PRINT_ERROR();

free_results:
	sce_paf_free(results);
out:
	if (ret != 0) {
		if (list != NULL) {
			sce_paf_free(list);
			list = NULL;
		}
	} else {
		*num = count;
		*entries = list;
	}
	return ret;
}

/* the path's next name: copies it to name and returns what follows it (NULL after the last) */
static inline char *mtpNextName(char *path, char *name)
{
	char *slash;

	sce_paf_memset(name, 0, MTP_ENTRY_NAME_MAX);
	if (*path == '/')
		path++;
	if (path == NULL)
		return NULL;
	slash = backupRestoreFindChar(path, '/');
	if (slash == NULL) {
		sce_paf_strncpy(name, path, MTP_ENTRY_NAME_MAX);
		return NULL;
	}
	sce_paf_memcpy(name, path, slash - path);
	return slash + 1;
}

/* the entries of the folder the path's last name is in */
int mtpGetTargetEntries(MtpClient *client, int parentId, char *path, MtpEntry **entries,
			int *num)
{
	char name[MTP_ENTRY_NAME_MAX];
	MtpEntry *list;
	int count;
	bool found;
	int ret;
	int i;

	do {
		path = mtpNextName(path, name);
		ret = mtpGetNumOfEntries(client, parentId, &list, &count);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			return ret;
		}
		if (path == NULL) {
			*entries = list;
			*num = count;
			return 0;
		}
		found = false;
		for (i = 0; i < count; i++) {
			if (sce_paf_strncmp(list[i].name, name, sce_paf_strlen(list[i].name)) == 0) {
				parentId = list[i].ohfi;
				found = true;
				break;
			}
		}
		sce_paf_free(list);
	} while (found);
	BACKUP_RESTORE_PRINT_ERROR();
	return SCE_BACKUP_RESTORE_ERROR_NOT_FOUND;
}

/* the entry the path names */
int mtpGetTargetAttr(MtpClient *client, int parentId, char *path, MtpEntry *attr)
{
	char name[MTP_ENTRY_NAME_MAX];
	MtpEntry target;
	MtpEntry *list;
	int count;
	bool found;
	int ret;
	int i;

	BACKUP_RESTORE_ASSERT(attr != NULL);
	attr->name[0] = '\0';
	attr->ohfi = -1;
	attr->type = 0;
	attr->size = 0;
	if (sce_paf_strcmp(path, "/") != 0) {
		do {
			path = mtpNextName(path, name);
			BACKUP_RESTORE_ASSERT(name[0] != '\0');
			ret = mtpGetNumOfEntries(client, parentId, &list, &count);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				return ret;
			}
			found = false;
			for (i = 0; i < count; i++) {
				if (sce_paf_strncmp(list[i].name, name, MTP_ENTRY_NAME_MAX) == 0) {
					parentId = list[i].ohfi;
					sce_paf_memcpy(&target, &list[i], sizeof(target));
					found = true;
					break;
				}
			}
			sce_paf_free(list);
			if (!found) {
				BACKUP_RESTORE_PRINT_ERROR();
				return SCE_BACKUP_RESTORE_ERROR_NOT_FOUND;
			}
		} while (path != NULL);
	}
	sce_paf_memcpy(attr, &target, sizeof(*attr));
	return 0;
}

/* the dateTimeUpdated of the file the path names, in local time */
int mtpGetTargetDate(MtpClient *client, int parentId, char *path, SceDateTime *date)
{
	SceUInt64 remaining;
	int handle;
	SceSize received;
	int property;
	XmlResult result;
	SceRtcTick utc;
	SceRtcTick localTime;
	MtpEntry attr;
	int ret;
	int recvRet;

	ret = mtpGetTargetAttr(client, parentId, path, &attr);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	property = MTP_PROPERTY_DATE_TIME_UPDATED;
	ret = SceMtpClient_0ADF80E0(client, attr.ohfi, &property, 1, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	recvRet = SceMtpClient_C4CDB80A(client, handle, s_mtpMetadata, sizeof(s_mtpMetadata),
					&received, &remaining);
	if (recvRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else if (received >= sizeof(s_mtpMetadata)) {
		BACKUP_RESTORE_PRINT_ERROR();
		recvRet = SCE_BACKUP_RESTORE_ERROR_MTP_METADATA;
	}
	SceMtpClient_041DE727(client, handle, recvRet != 0 ? MTP_RESPONSE_ERROR : MTP_RESPONSE_OK);
	if (SceMtpClient_A0607634(client, handle) != 0)
		BACKUP_RESTORE_PRINT_ERROR();

	/* the date is read into the entry's name */
	result.name = "dateTimeUpdated";
	result.value = attr.name;
	attr.name[0] = '\0';
	ret = parse_main2(s_mtpMetadata, received - 1, true, false, "/objectMetadata/file/", NULL, 0,
			  &result, 1);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	if (result.value[0] == '\0')
		return 0;
	ret = sceRtcParseDateTime(&utc, result.value);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceRtcConvertUtcToLocalTime(&utc, &localTime);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = sceRtcSetTick(date, &localTime);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* reads up to size bytes of the object ohfi from offset (of its totalSize) into buffer */
int mtpRead(MtpClient *client, int ohfi, void *buffer, SceUInt64 size, SceUInt64 offset,
	    SceUInt64 totalSize, SceSize *readSize)
{
	int handle;
	SceUInt64 remaining;
	SceSize received;
	SceSize chunk;
	SceUInt64 total;
	int ret;
	int endRet;

	BACKUP_RESTORE_ASSERT(client != NULL && buffer != NULL && readSize != NULL);
	*readSize = 0;
	if (offset == totalSize) {
		*readSize = 0;
		return 0;
	}
	if (totalSize < offset + size)
		size = totalSize - offset;
	ret = SceMtpClient_E59BD57C(client, ohfi, offset, size, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	chunk = size >= MTP_TRANSFER_SIZE ? MTP_TRANSFER_SIZE : size;
	total = 0;
	for (;;) {
		ret = RecvData2(client, handle, buffer, chunk, &received, &remaining);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		total += received;
		if (remaining == 0)
			break;
		buffer = (char *)buffer + received;
	}
	SceMtpClient_041DE727(client, handle, MTP_RESPONSE_OK);
	endRet = SceMtpClient_FD780F8B(client, handle);
	if (endRet != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	*readSize = total;
	return ret != 0 ? ret : endRet;
}

/* writes size bytes from buffer to the object ohfi at offset */
int mtpWrite(MtpClient *client, int ohfi, const void *buffer, SceSize size, SceUInt64 offset,
	     SceSize *writtenSize)
{
	int handle;
	SceUInt64 remaining;
	SceSize sent;
	SceSize chunk;
	SceUInt64 total;
	int ret;
	int endRet;

	BACKUP_RESTORE_ASSERT(client != NULL && buffer != NULL);
	if (writtenSize != NULL)
		*writtenSize = 0;
	ret = SceMtpClient_4F90EE05(client, ohfi, offset, size, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	chunk = size < MTP_TRANSFER_SIZE ? size : MTP_TRANSFER_SIZE;
	total = 0;
	for (;;) {
		ret = SendData2(client, handle, buffer, chunk, &sent, &remaining);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			break;
		}
		total += sent;
		if (remaining == 0)
			break;
		buffer = (const char *)buffer + sent;
	}
	endRet = SceMtpClient_81C63E0D(client, handle);
	if (endRet != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	if (writtenSize != NULL)
		*writtenSize = total;
	return ret != 0 ? ret : endRet;
}

/* deletes the object ohfi */
static inline int mtpRemove(MtpClient *client, int ohfi)
{
	int handle;
	int ret;

	ret = SceMtpClient_13F702BF(client, ohfi, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = SceMtpClient_F7AC9BB2(client, handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* creates the file the path names; its folder must exist */
int mtpCreate(MtpClient *client, int parentId, char *path, int *targetIdCreated)
{
	char folder[MTP_ENTRY_NAME_MAX + 1];
	MtpEntry attr;
	const char *name;
	char *slash;
	int folderId;
	int handle;
	int ret;

	BACKUP_RESTORE_ASSERT(client != NULL && targetIdCreated != NULL);
	*targetIdCreated = -1;
	BACKUP_RESTORE_ASSERT(path != NULL);
	sce_paf_memset(folder, 0, sizeof(folder));
	slash = backupRestoreFindLastChar(path, '/');
	BACKUP_RESTORE_ASSERT(slash != NULL);
	if (slash == path) {
		sce_paf_strncpy(folder, s_mtpRootFolder, sizeof(folder));
	} else {
		BACKUP_RESTORE_ASSERT(slash - path - 1 < (int)sizeof(folder));
		sce_paf_strncat(folder, path, slash - path);
	}
	name = slash + 1;
	folderId = parentId;
	if (sce_paf_strcmp(folder, "/") != 0) {
		mtpGetTargetAttr(client, parentId, folder, &attr);
		folderId = attr.ohfi;
	}
	ret = SceMtpClient_25FA91E0(client, name, sce_paf_strlen(name) + 1, folderId, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = SceMtpClient_A17E7303(client, handle, targetIdCreated);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* the backup's last stage: writes what the pipe gives to the file path on the host */
int SendOverMtp(SceSize argSize, void *argp)
{
	SendOverMtpArg *arg = *(SendOverMtpArg **)argp;
	SceUInt64 total = 0;
	Pipe *in = arg->in;
	int parentId = arg->parentId;
	char *path = arg->path;
	SceUInt64 *sentSize = arg->sentSize;
	MtpEntry attr;
	int endRet;
	SceSize readSize;
	int targetId;
	int ret;

	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	ret = mtpGetTargetAttr(&s_mtpClient, parentId, path, &attr);
	if (ret != 0 && ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	targetId = attr.ohfi;
	if (targetId != -1) {
		ret = mtpRemove(&s_mtpClient, targetId);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto out;
		}
	}
	ret = mtpCreate(&s_mtpClient, parentId, path, &targetId);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		MtpClientStatus status;
		SceUInt64 offset = total;
		SceSize writeSize = MTP_WRITE_SIZE_SLOW;

		if (SceMtpClient_BF23FD43(&s_mtpClient, &status) == 0 && status.transport != 1 &&
		    status.transport != 10)
			writeSize = MTP_TRANSFER_SIZE;
		do {
			const char *data;
			SceSize written;

			if (g_cancelFlags & BACKUP_RESTORE_CANCEL_MTP) {
				BACKUP_RESTORE_PRINT_ERROR();
				g_cancelFlags &= ~BACKUP_RESTORE_CANCEL_MTP;
				ret = SCE_BACKUP_RESTORE_ERROR_CANCELED;
				goto out;
			}
			ret = in->read2(s_mtpBuffer, writeSize, &readSize);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
				goto out;
			}
			total += readSize;
			if (readSize == 0)
				goto out;
			data = s_mtpBuffer;
			written = 0;
			for (;;) {
				SceSize size = writeSize;

				if (writeSize < MTP_WRITE_SIZE_MIN)
					break;
				if (written + size > readSize)
					size = readSize - written;
				ret = mtpWrite(&s_mtpClient, targetId, data, size, offset, NULL);
				if (ret == MTP_SERVICE_ERROR_INCOMPLETE_TRANSFER) {
					/* the host takes less at a time */
					writeSize >>= 1;
				} else {
					if (ret != 0)
						break;
					written += size;
					offset += size;
					if (readSize <= written)
						break;
					data += size;
				}
			}
		} while (ret == 0);
		BACKUP_RESTORE_PRINT_ERROR();
	}
out:
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		if (ret == 0)
			ret = endRet;
	}
	if (ret != 0) {
		in->getStatus(&endRet, NULL);
		if (endRet == PIPE_STATUS_OPEN)
			in->setStatus(PIPE_STATUS_CLOSED, ret);
	}
	if (sentSize != NULL)
		*sentSize = total;
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* the restore's first stage: reads the file path on the host into the pipe */
int ReceiveOverMtp(SceSize argSize, void *argp)
{
	ReceiveOverMtpArg *arg = *(ReceiveOverMtpArg **)argp;
	Pipe *out = arg->out;
	SceUInt64 offset = 0;
	int parentId = arg->parentId;
	char *path = arg->path;
	MtpEntry attr;
	SceUInt64 totalSize;
	int ohfi;
	int endRet;
	SceSize writtenSize;
	SceSize readSize;
	int ret;

	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	ret = mtpGetTargetAttr(&s_mtpClient, parentId, path, &attr);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	totalSize = attr.size;
	ohfi = attr.ohfi;
	g_totalSize = totalSize;
	do {
		if (g_cancelFlags & BACKUP_RESTORE_CANCEL_MTP) {
			BACKUP_RESTORE_PRINT_ERROR();
			g_cancelFlags &= ~BACKUP_RESTORE_CANCEL_MTP;
			ret = SCE_BACKUP_RESTORE_ERROR_CANCELED;
			goto out;
		}
		ret = mtpRead(&s_mtpClient, ohfi, s_mtpBuffer, MTP_TRANSFER_SIZE, offset, totalSize,
			      &readSize);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			goto out;
		}
		offset += readSize;
		g_receivedSize += readSize;
		if (readSize == 0)
			goto out;
		ret = out->write2(s_mtpBuffer, readSize, &writtenSize);
	} while (ret == 0);
	sce_paf_printf_dummy();
out:
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		if (ret == 0)
			ret = endRet;
	}
	if (ret != 0) {
		out->getStatus(&endRet, NULL);
		if (endRet == PIPE_STATUS_OPEN)
			out->setStatus(PIPE_STATUS_CLOSED, ret);
	} else {
		out->setStatus(PIPE_STATUS_EOF, ret);
	}
	SceThreadmgrCoredumpTime_sceKernelExitThread(ret);
	return 0;
}

/* the image folders in the folder path, with their .psvimg's dates */
int GetSystemBackupImageListOverMtp(int parentId, char *path, BackupImageInfo **infos, int *num)
{
	int count;
	MtpEntry *list = NULL;
	BackupImageInfo *images;
	char fileName[MTP_ENTRY_NAME_MAX];
	int ret;
	int endRet;
	int i;

	BACKUP_RESTORE_ASSERT(infos != NULL && num != NULL);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		images = NULL;
	} else {
		ret = mtpGetTargetEntries(&s_mtpClient, parentId, path, &list, &count);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
			images = NULL;
		} else {
			images = (BackupImageInfo *)sce_paf_malloc(count * sizeof(BackupImageInfo));
			if (images == NULL) {
				BACKUP_RESTORE_PRINT_ERROR();
				ret = SCE_BACKUP_RESTORE_ERROR_NO_MEMORY;
			} else {
				for (i = 0; i < count; i++) {
					sce_paf_strncpy(images[i].name, list[i].name,
							sizeof(images[i].name));
					sce_paf_strncpy(fileName, list[i].name, sizeof(fileName));
					sce_paf_strncat(fileName, ".psvimg",
							sizeof(fileName) - sce_paf_strlen(fileName));
					if (mtpGetTargetDate(&s_mtpClient, list[i].ohfi, fileName,
							     &images[i].updated) != 0)
						BACKUP_RESTORE_PRINT_ERROR();
				}
			}
		}
	}
	if (list != NULL)
		sce_paf_free(list);
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		ret = ret != 0 ? ret : endRet;
	}
	if (ret == 0) {
		*num = count;
		*infos = images;
	}
	return ret;
}

/* the name, type and size of what the path names */
int GetBackupImageAttrOverMtp(int parentId, char *path, BackupImageAttr *attr)
{
	MtpEntry target;
	int ret;

	BACKUP_RESTORE_ASSERT(path != NULL);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		ret = mtpGetTargetAttr(&s_mtpClient, parentId, path, &target);
		if (ret == 0 && attr != NULL) {
			attr->name[0] = '\0';
			sce_paf_strncat(attr->name, target.name, sizeof(attr->name) - 1);
			attr->type = target.type;
			attr->size = target.size;
		}
	}
	if (SceMtpClient_8313A28C(&s_mtpClient) != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret;
}

#define MTP_DELETE_DEPTH_MAX	10

/* deletes what the path names, a folder with everything in it */
int DeleteBackupImageOverMtp(int parentId, char *path)
{
	MtpEntry *list = NULL;
	int depth = 0;
	int parents[MTP_DELETE_DEPTH_MAX];
	MtpEntry attr;
	int count;
	int folderId;
	int ret;
	int endRet;
	int i;

	BACKUP_RESTORE_ASSERT(sce_paf_strcmp(path, "/") != 0);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	ret = mtpGetTargetAttr(&s_mtpClient, parentId, path, &attr);
	if (ret != 0) {
		if (ret != SCE_BACKUP_RESTORE_ERROR_NOT_FOUND)
			BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}
	if (attr.type == MTP_ENTRY_FILE) {
		ret = mtpRemove(&s_mtpClient, attr.ohfi);
		if (ret != 0)
			BACKUP_RESTORE_PRINT_ERROR();
		goto out;
	}

	/* the files first, then down into the first folder; a folder goes once it is empty */
	folderId = attr.ohfi;
	for (;;) {
		ret = mtpGetNumOfEntries(&s_mtpClient, folderId, &list, &count);
		if (ret != 0)
			break;
		for (i = 0; i < count; i++) {
			if ((list[i].type & MTP_ENTRY_FILE) == 0)
				break;
			ret = mtpRemove(&s_mtpClient, list[i].ohfi);
			if (ret != 0)
				goto error;
		}
		if (i < count) {
			parents[depth++] = folderId;
			folderId = list[i].ohfi;
			sce_paf_free(list);
			list = NULL;
			continue;
		}
		sce_paf_free(list);
		list = NULL;
		ret = mtpRemove(&s_mtpClient, folderId);
		if (ret != 0)
			break;
		if (depth == 0)
			goto out;
		folderId = parents[--depth];
	}
error:
	BACKUP_RESTORE_PRINT_ERROR();
out:
	if (list != NULL) {
		sce_paf_free(list);
		list = NULL;
	}
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret != 0 ? ret : endRet;
}

/* creates the folder name in the folder parentId */
static inline int mtpCreateDir(MtpClient *client, const char *name, int parentId, int *folderId)
{
	int handle;
	int ret;

	ret = SceMtpClient_48C9F280(client, name, sce_paf_strlen(name) + 1, parentId, &handle);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	ret = SceMtpClient_302DD6F9(client, handle, folderId);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		return ret;
	}
	return 0;
}

/* creates the folder name in the folder parentId */
int CreateDirOverMtp(int parentId, const char *name)
{
	int folderId;
	int ret;
	int endRet;

	BACKUP_RESTORE_ASSERT(name != NULL);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		folderId = -1;
		ret = mtpCreateDir(&s_mtpClient, name, parentId, &folderId);
		if (ret != 0)
			BACKUP_RESTORE_PRINT_ERROR();
	}
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		if (ret == 0)
			ret = endRet;
	}
	return ret;
}

/* renames what the path names to name */
int RenameOverMtp(int parentId, char *path, const char *name)
{
	MtpEntry attr;
	int handle;
	int ret;
	int endRet;

	BACKUP_RESTORE_ASSERT(path != NULL && name != NULL);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
	} else {
		ret = mtpGetTargetAttr(&s_mtpClient, parentId, path, &attr);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			ret = SceMtpClient_5F67E346(&s_mtpClient, name, sce_paf_strlen(name) + 1,
						    attr.ohfi, &handle);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
			} else {
				ret = SceMtpClient_8BEA9700(&s_mtpClient, handle);
				if (ret != 0)
					BACKUP_RESTORE_PRINT_ERROR();
			}
		}
		if (ret != 0)
			BACKUP_RESTORE_PRINT_ERROR();
	}
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0) {
		BACKUP_RESTORE_PRINT_ERROR();
		if (ret == 0)
			ret = endRet;
	}
	return ret;
}

/* the host's free space for system backups */
int GetSystemFreeSpaceOverMtp(SceUInt64 *freeSpace, bool *available)
{
	int handle;
	MtpHostStorageSize storage;
	int ret;
	int endRet;

	BACKUP_RESTORE_ASSERT(freeSpace != NULL && available != NULL);
	ret = mtpInitAndWait(&s_mtpClient);
	if (ret == 0) {
		ret = SceMtpClient_D637EAE2(&s_mtpClient, MTP_STORAGE_SYSTEM_BACKUP, &handle);
		if (ret != 0) {
			BACKUP_RESTORE_PRINT_ERROR();
		} else {
			ret = SceMtpClient_6F043EE9(&s_mtpClient, handle, &storage);
			if (ret != 0) {
				BACKUP_RESTORE_PRINT_ERROR();
			} else {
				*freeSpace = storage.free;
				*available = storage.available != 0;
			}
		}
	}
	endRet = SceMtpClient_8313A28C(&s_mtpClient);
	if (endRet != 0)
		BACKUP_RESTORE_PRINT_ERROR();
	return ret != 0 ? ret : endRet;
}
