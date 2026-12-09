#ifndef NGP_KERMIT_DIAGBRIDGE_H
#define NGP_KERMIT_DIAGBRIDGE_H

#include "sce_kernel_driver.h"

#define DIAG_IDSTORAGE_LEAF_SIZE       0x200u
#define DIAG_IDSTORAGE_MAX_ATOMIC_NUM  0x20

/* Internal kernel bridge implementations (diagbridge.c) */
int diagIdStorageGetLeafSize(void);
int diagIdStorageIsFormatted(void);
int diagIdStorageIsReadOnly(void);
int diagIdStorageIsDirty(void);
int diagIdStorageFormat(void);
int diagIdStorageUnformat(void);
int diagIdStorageReadLeaf(SceSize leaf, void *buf);
int diagIdStorageWriteLeaf(SceSize leaf, const void *buf);
int diagIdStorageCreateLeaf(SceSize leaf);
int diagIdStorageCreateAtomicLeaves(const SceUInt16 *leaves, int num);
int diagIdStorageDeleteLeaf(SceSize leaf);
int diagIdStorageGetFreeLeaves(void);
int diagIdStorageLookup(SceSize key, SceSize offset, void *buf, SceSize len);
int diagIdStorageUpdate(SceSize key, SceSize offset, const void *buf, SceSize len);
int diagIdStorageFlush(void);
int diagIdStorageRestart(int opt);
int diagSysconGetHardwareInfo(SceUInt32 *info);

/* User-boundary syscall exports (diagbridge_user.c) */
int _diagIdStorageGetLeafSize(void);
int _diagIdStorageIsFormatted(void);
int _diagIdStorageIsReadOnly(void);
int _diagIdStorageIsDirty(void);
int _diagIdStorageFormat(void);
int _diagIdStorageUnformat(void);
int _diagIdStorageReadLeaf(SceSize leaf, void *buf);
int _diagIdStorageWriteLeaf(SceSize leaf, const void *buf);
int _diagIdStorageCreateLeaf(SceSize leaf);
int _diagIdStorageCreateAtomicLeaves(const SceUInt16 *leaves, int num);
int _diagIdStorageDeleteLeaf(SceSize leaf);
int _diagIdStorageGetFreeLeaves(void);
int _diagIdStorageLookup(SceSize key, SceSize offset, void *buf, SceSize len);
int _diagIdStorageUpdate(SceSize key, SceSize offset, const void *buf, SceSize len);
int _diagIdStorageFlush(void);
int _diagIdStorageRestart(int opt);
int _diagSysconGetHardwareInfo(SceUInt32 *info);

#endif /* NGP_KERMIT_DIAGBRIDGE_H */
