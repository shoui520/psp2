/*
 * SceStoreCheckoutPlugin: RFTT free-trial license file writer
 * (0x81070560..0x81070B31).
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <kernel/iofilemgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include <std/string>
#include <common/shared_ptr.h>
#include <thread/thread.h>
#include <datetime/datetime.h>
#include <file/file.h>
#include <file/localfile.h>

#include "ftt_license.h"
#include "white_list.h"

using namespace paf;

#define CHECKOUT_FTT_MAGIC "RFTT"
#define CHECKOUT_FTT_ERROR_READ  (-2146430598) /* 0x8010117A */
#define CHECKOUT_FTT_ERROR_WRITE (-2146430597) /* 0x8010117B */

struct CheckoutFttFile {
	char magic[4];
	char mac[32];
	uint32_t version;
	uint32_t dataOffset;
	uint32_t dataSize;
	GameFttLicense license;
};

static thread::Mutex s_checkoutFttMutex("SceGameUpdateWhiteListFtt", 0);

static __attribute__((noinline)) int CheckoutRfttSign(common::SharedPtr<File> file, SceUInt64 seed)
{
	char key[16];
	char text[32];

	sce_paf_memset(text, 0, sizeof(text));
	sce_paf_snprintf(text, sizeof(text), "%016llx", seed);
	sce_paf_memset(key, 0, sizeof(key));
	sce_paf_memcpy(key, text, sizeof(key));

	int ret = gameWhiteListFileSign(file, key, offsetof(CheckoutFttFile, mac));
	if (ret < 0)
		return ret;
	return 0;
}

int CheckoutRfttWriteFile(const paf::string &path, const void *licenseData,
	paf::common::SharedPtr<paf::File> dataFile)
{
	s_checkoutFttMutex.Lock();

	const GameFttLicense *license = static_cast<const GameFttLicense *>(licenseData);
	int err = 0;

	{
		SceUInt64 startTick = license->startTime;
		datetime::DateTime startDt = datetime::DateTime::ConvertRtcTickToDateTime(&startTick);
		SceUInt64 expireTick = license->expireTime;
		datetime::DateTime expireDt = datetime::DateTime::ConvertRtcTickToDateTime(&expireTick);
		(void)startDt;
		(void)expireDt;
	}

	{
		common::SharedPtr<File> tempRef(dataFile);
		(void)tempRef;
	}

	if (path.empty()) {
		s_checkoutFttMutex.Unlock();
		return GAME_WHITE_LIST_ERROR_BAD_FILE;
	}

	if (license->macSeed == 0 ||
	    sce_paf_strlen(license->contentId) == 0 ||
	    sce_paf_strlen(license->contentId) != 36 ||
	    license->startTime == 0 ||
	    license->expireTime == 0 ||
	    license->otherField == 0) {
		err = GAME_WHITE_LIST_ERROR_BAD_FILE;
		s_checkoutFttMutex.Unlock();
		return err;
	}

	bool hasData = true;
	if (dataFile.get() != NULL) {
		SceOff fileSize = dataFile->GetFileSize();
		if (fileSize < 0) {
			s_checkoutFttMutex.Unlock();
			return static_cast<int>(fileSize);
		}
		if (fileSize == 0) {
			s_checkoutFttMutex.Unlock();
			return GAME_WHITE_LIST_ERROR_BAD_FILE;
		}
	} else {
		hasData = false;
	}

	SceSize dataSize = 0;
	if (hasData)
		dataSize = static_cast<SceSize>(dataFile->GetFileSize());

	CheckoutFttFile *header = new CheckoutFttFile;
	common::SharedPtr<File> outFile;
	if (header == NULL) {
		err = GAME_WHITE_LIST_ERROR_NO_MEMORY;
	} else {
		sce_paf_memset(header, 0, sizeof(CheckoutFttFile));
		sce_paf_strncpy(header->magic, CHECKOUT_FTT_MAGIC, 4);
		sce_paf_memset(header->mac, 0, sizeof(header->mac));
		header->version = 1;
		header->dataSize = dataSize;
		header->dataOffset = sizeof(CheckoutFttFile);
		sce_paf_memcpy(&header->license, license, sizeof(GameFttLicense));

		outFile = LocalFile::Open(path.c_str(),
			SCE_O_RDWR | SCE_O_CREAT | SCE_O_TRUNC, 06, &err);
		if (err >= 0) {
			int written = outFile->Write(header, sizeof(CheckoutFttFile));
			if (written < 0) {
				err = written;
			} else if (written != static_cast<int>(sizeof(CheckoutFttFile))) {
				err = CHECKOUT_FTT_ERROR_WRITE;
			} else {
				uint8_t *buf = NULL;
				bool ok = true;
				if (hasData) {
					buf = new uint8_t[dataSize];
					if (buf == NULL) {
						err = GAME_WHITE_LIST_ERROR_NO_MEMORY;
						ok = false;
					} else {
						dataFile->Seek(0, SCE_SEEK_SET);
						int readBytes = dataFile->Read(buf, dataSize);
						if (readBytes < 0) {
							err = readBytes;
							ok = false;
						} else if (static_cast<SceOff>(readBytes) != static_cast<SceOff>(dataSize)) {
							err = CHECKOUT_FTT_ERROR_READ;
							ok = false;
						} else {
							int dataWritten = outFile->Write(buf, dataSize);
							if (dataWritten < 0) {
								err = dataWritten;
								ok = false;
							} else if (dataWritten != static_cast<int>(dataSize)) {
								err = CHECKOUT_FTT_ERROR_WRITE;
								ok = false;
							}
						}
					}
				}
				if (ok)
					err = CheckoutRfttSign(outFile, license->macSeed);
				if (buf != NULL)
					delete[] buf;
			}
		}
	}

	if (header != NULL)
		delete header;
	if (outFile.get() != NULL && outFile->IsOpened())
		outFile->Close();

	int ret = err;
	s_checkoutFttMutex.Unlock();
	return ret;
}
