/* The layout of DOCUMENT.DAT, the encrypted manual of a PSP or PlayStation title. */
#ifndef GAME_MANUAL_PSP_DOCUMENT_H
#define GAME_MANUAL_PSP_DOCUMENT_H

#include <stdint.h>

#define PSP_DOCUMENT_FILE_MAGIC		0x44475000	/* "\0PGD" */
#define PSP_DOCUMENT_MAGIC		0x20434F44	/* "DOC " */
#define PSP_DOCUMENT_HEADER_SIZE	0x60		/* the encrypted part */

/*
 * The words named reserved are never read by this program. Every part is followed by a trailer
 * it does not read either, then by the hash.
 */

/* the two sizes of the page index */
#define PSP_DOCUMENT_INDEX_SMALL	0
#define PSP_DOCUMENT_INDEX_LARGE	1
#define PSP_DOCUMENT_PAGE_NUM_SMALL	99
#define PSP_DOCUMENT_PAGE_NUM_LARGE	999

struct PspDocumentFileHeader {
	uint32_t magic;
	uint32_t reserved[3];
};

struct PsoneDocumentHeader {
	uint32_t magic;
	uint32_t reservedLow[6];
	uint32_t indexType;
	uint32_t reservedHigh[16];
	uint8_t trailer[16];
	uint8_t hash[16];
};

struct PspDocumentHeader {
	uint32_t magic;
	uint32_t reservedLow[6];
	uint32_t indexType;
	uint32_t reservedHigh[16];
	uint8_t trailer[16];
	uint8_t hash[32];
};

/* a page of a PlayStation title's index */
struct PsoneDocumentEntry {
	uint32_t reservedLow[4];
	uint32_t offset;
	uint32_t reservedMid[2];
	uint32_t size;
	uint32_t reservedHigh[24];
};

template<int NUM>
struct PsoneDocumentIndex {
	uint32_t reservedLow[2];
	PsoneDocumentEntry entries[NUM];
	uint32_t pageNum;
	uint32_t reservedHigh[23];
	uint8_t trailer[16];
	uint8_t hash[16];
};

/* a page of a PSP title's */
struct PspDocumentEntry {
	uint32_t offset;
	uint32_t reservedLow[2];
	uint32_t size;
	uint32_t reservedHigh[28];
};

template<int NUM>
struct PspDocumentIndex {
	uint32_t reservedLow;
	uint32_t pageNum;
	PspDocumentEntry entries[NUM];
	uint32_t reservedHigh[24];
	uint8_t trailer[16];
	uint8_t hash[32];
};

/* the head of a page: the offsets and sizes of its parts */
struct PspDocumentPart {
	uint32_t offset;
	uint32_t size;
};

struct PspDocumentPageHeader {
	uint32_t reservedLow[2];
	uint32_t partNum;
	uint32_t reservedHigh[5];
	PspDocumentPart parts[1];
};

/* psp_document_cipher.cpp */
int PsoneDocumentCheckHash(const void *data, const void *hash, uint32_t size);
int PsoneDocumentDecrypt(void *data, uint32_t size);
void PsoneDocumentInitKey(void);
int PspDocumentCheckHash(const void *data, const void *hash, uint32_t size);
int PspDocumentDecrypt(void *data, uint32_t size);
int PspDocumentSetKey(const void *key, uint32_t size);
void PspDocumentInitKey(void);

#endif
