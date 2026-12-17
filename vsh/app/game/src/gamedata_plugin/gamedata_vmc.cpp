#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <livespace_db/lsdb_keys.h>

extern "C" {
int32_t vmcCoreInit(void *workBuf, uint32_t size);
int32_t vmcCoreGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount);
int32_t vmcCoreGetEntries(void *vmcHandle, void *outEntries);
int32_t vmcCoreReadIcon(void *vmcHandle, const char *saveName, void *buf, uint32_t size);
int32_t vmcCoreWriteSave(void *vmcHandle, const char *saveName, const void *buf, uint32_t size);
int32_t vmcCoreDeleteSave(void *vmcHandle, const char *saveName);
}

static void *s_vmcWorkBuf = NULL;

static const uint8_t s_vmcDefaultBgColors[9][4] = {
	{ 0xF9, 0x83, 0x7F, 0xFF },
	{ 0xFF, 0xA5, 0x46, 0xFF },
	{ 0xFE, 0xF0, 0x69, 0xFF },
	{ 0xFE, 0xF0, 0x2D, 0xFF },
	{ 0xD6, 0xEE, 0x5B, 0xFF },
	{ 0x67, 0xEA, 0xDA, 0xFF },
	{ 0x63, 0xDB, 0xFB, 0xFF },
	{ 0xA4, 0x97, 0xDF, 0xFF },
	{ 0xEC, 0x80, 0xB1, 0xFF },
};

uint32_t gamedataVmcSafeDiv(uint32_t num, uint32_t denom)
{
	if (denom != 0)
		return num / denom;
	return 0;
}

int32_t gamedataVmcMemcmp(const void *a, const void *b, SceSize len)
{
	return sce_paf_memcmp(a, b, len);
}

int32_t gamedataVmcInit(void)
{
	if (s_vmcWorkBuf == NULL) {
		s_vmcWorkBuf = sce_paf_malloc(0x20080);
		if (s_vmcWorkBuf == NULL)
			return (int32_t)0x80104802;
	}
	return vmcCoreInit(s_vmcWorkBuf, 0x20080);
}

int32_t gamedataVmcTerm(void)
{
	if (s_vmcWorkBuf != NULL) {
		sce_paf_free(s_vmcWorkBuf);
		s_vmcWorkBuf = NULL;
	}
	return 0;
}

int32_t gamedataVmcGetEntryCount(void *vmcHandle, uint32_t *outMax, uint32_t *outCount)
{
	return vmcCoreGetEntryCount(vmcHandle, outMax, outCount);
}

int32_t gamedataVmcGetEntries(void *vmcHandle, void *outEntries)
{
	return vmcCoreGetEntries(vmcHandle, outEntries);
}

int32_t gamedataVmcReadIcon(void *vmcHandle, const char *saveName, void *buf, uint32_t size)
{
	return vmcCoreReadIcon(vmcHandle, saveName, buf, size);
}

int32_t gamedataVmcWriteSave(void *vmcHandle, const char *saveName, const void *buf, uint32_t size)
{
	return vmcCoreWriteSave(vmcHandle, saveName, buf, size);
}

int32_t gamedataVmcDeleteSave(void *vmcHandle, const char *saveName)
{
	return vmcCoreDeleteSave(vmcHandle, saveName);
}

int32_t gamedataVmcIsDefaultBgColor(const void *rgba)
{
	for (int32_t i = 0; i < 9; ++i) {
		if (sce_paf_memcmp(s_vmcDefaultBgColors[i], rgba, 4) == 0)
			return 1;
	}
	return 0;
}

typedef struct Ps1IconDecoded {
	uint16_t mode;
	uint16_t frameCount;
	uint8_t *frame0;
	uint8_t *frame1;
	uint8_t *frame2;
	uint8_t inlinePad[12];
	uint8_t inlineBuf[1];
} Ps1IconDecoded;

static __attribute__((noinline)) uint32_t ps1IconGetFrameCount(const uint8_t *raw)
{
	uint32_t n = (uint32_t)raw[2] - 0x10u;
	if (n == 0 || n > 3)
		return 1;
	return n;
}

static __attribute__((noinline)) int32_t ps1IconDecodeFrames(const uint8_t *raw, uint8_t *dst)
{
	uint32_t palette[16];
	uint8_t iconType = raw[2];
	const uint8_t *clut = raw + 0x60;
	for (int32_t i = 0; i < 16; ++i) {
		uint32_t val = (uint32_t)clut[0] | ((uint32_t)clut[1] << 8);
		uint32_t rgba = 0xFFu;
		if (val != 0) {
			uint32_t r = (val & 0x1Fu) << 27;
			uint32_t g = ((val >> 5) & 0x1Fu) << 19;
			uint32_t b = ((val >> 10) & 0x1Fu) << 11;
			rgba = r | g | b | 0xFFu;
		}
		palette[i] = rgba;
		clut += 2;
	}

	int32_t frames = (int32_t)iconType - 0x10;
	if (iconType == 0x10 || (uint32_t)frames > 3u)
		frames = 1;
	else if (frames <= 0)
		return frames;

	const uint8_t *src = raw + 0x80;
	for (int32_t f = 0; f < frames; ++f) {
		const uint8_t *end = src + 0x80;
		for (const uint8_t *p = src; p < end; ++p) {
			uint32_t px0 = palette[*p & 0x0Fu];
			uint32_t px1 = palette[*p >> 4];
			dst[0] = (uint8_t)(px0 >> 24);
			dst[1] = (uint8_t)(px0 >> 16);
			dst[2] = (uint8_t)(px0 >> 8);
			dst[3] = (uint8_t)px0;
			dst[4] = (uint8_t)(px1 >> 24);
			dst[5] = (uint8_t)(px1 >> 16);
			dst[6] = (uint8_t)(px1 >> 8);
			dst[7] = (uint8_t)px1;
			dst += 8;
		}
		src += 0x80;
	}
	return frames;
}

int32_t gamedataDecodePs1Icon(void *outHeader, void *outPixels, const void *rawIconData)
{
	Ps1IconDecoded *hdr = static_cast<Ps1IconDecoded *>(outHeader);
	const uint8_t *raw = static_cast<const uint8_t *>(rawIconData);
	uint8_t *buf = static_cast<uint8_t *>(outPixels);
	uint32_t frames = ps1IconGetFrameCount(raw);
	hdr->frameCount = (uint16_t)frames;
	hdr->frame1 = NULL;
	hdr->frame2 = NULL;
	hdr->frame0 = NULL;
	if (buf == NULL)
		buf = hdr->inlineBuf;
	if (frames == 0) {
		hdr->mode = 0;
		return 0;
	}
	ps1IconDecodeFrames(raw, buf);
	if (frames > 2) {
		if (frames <= 3) {
			hdr->frame2 = buf + 0x800;
			hdr->frame1 = buf + 0x400;
		}
	} else if (frames > 1) {
		hdr->frame1 = buf + 0x400;
	}
	hdr->frame0 = buf;
	hdr->mode = (outPixels != NULL) ? 2 : 1;
	return 1;
}
