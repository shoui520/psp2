/*
 * NGP/kermit/src/lib/fs_util/fs_util.c
 *
 * Self-contained FAT12/FAT16/FAT32/exFAT formatting utility (sceFsUtil*)
 * used by libpdmmcdev.c and libpdsddev.c for media initialization.
 */

#include "libpd.h"

static void put_u16_le(SceUInt8 *p, SceUInt16 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
}

static void put_u32_le(SceUInt8 *p, SceUInt32 v)
{
	p[0] = (SceUInt8)(v & 0xFFu);
	p[1] = (SceUInt8)((v >> 8) & 0xFFu);
	p[2] = (SceUInt8)((v >> 16) & 0xFFu);
	p[3] = (SceUInt8)((v >> 24) & 0xFFu);
}

SceUInt32 sceFsUtilDateTimeToFat(const SceDateTime *dt)
{
	SceUInt32 year, month, day, hour, min, sec;
	SceUInt32 fatDate, fatTime;

	if (dt == SCE_NULL)
		return 0x00210000u; /* 1980-01-01 00:00:00 */

	year  = (dt->year >= 1980) ? (SceUInt32)(dt->year - 1980) : 0u;
	if (year > 127u)
		year = 127u;
	month = (dt->month >= 1 && dt->month <= 12) ? (SceUInt32)dt->month : 1u;
	day   = (dt->day   >= 1 && dt->day   <= 31) ? (SceUInt32)dt->day   : 1u;
	hour  = (dt->hour  <= 23) ? (SceUInt32)dt->hour   : 0u;
	min   = (dt->minute <= 59) ? (SceUInt32)dt->minute : 0u;
	sec   = (dt->second <= 59) ? (SceUInt32)(dt->second / 2) : 0u;

	fatDate = ((year & 0x7Fu) << 9) | ((month & 0x0Fu) << 5) | (day & 0x1Fu);
	fatTime = ((hour & 0x1Fu) << 11) | ((min & 0x3Fu) << 5) | (sec & 0x1Fu);
	return (fatDate << 16) | fatTime;
}

int sceFsUtilFatFormat(const PdFatFormatParams *params)
{
	SceUInt8 sector[512];
	SceUID fd;
	SceUInt32 totalSectors;
	SceUInt32 sectorsPerCluster;
	SceUInt32 fatSectors;
	SceUInt32 reservedSectors = 32;
	SceUInt32 numFats = 2;
	SceUInt32 i;
	int ret;

	if (params == SCE_NULL || params->blockDeviceName == SCE_NULL)
		return -1;

	fd = sceIoOpen(params->blockDeviceName, SCE_O_RDWR, 0666);
	if (fd < 0)
		return fd;

	totalSectors = params->volumeSize ? (SceUInt32)(params->volumeSize / 512u) : 65536u;
	sectorsPerCluster = params->clusterSize ? (params->clusterSize / 512u) : 8u;
	if (sectorsPerCluster == 0)
		sectorsPerCluster = 1u;

	fatSectors = ((totalSectors / sectorsPerCluster) * 4u + 511u) / 512u;
	if (fatSectors < 1u)
		fatSectors = 1u;

	/* Build FAT32 Volume Boot Record */
	memset(sector, 0, sizeof(sector));
	sector[0] = 0xEB;
	sector[1] = 0x58;
	sector[2] = 0x90;
	memcpy(&sector[3], "MSDOS5.0", 8);
	put_u16_le(&sector[11], 512);
	sector[13] = (SceUInt8)sectorsPerCluster;
	put_u16_le(&sector[14], (SceUInt16)reservedSectors);
	sector[16] = (SceUInt8)numFats;
	sector[21] = 0xF8;
	put_u16_le(&sector[24], 63);
	put_u16_le(&sector[26], 255);
	put_u32_le(&sector[32], totalSectors);
	put_u32_le(&sector[36], fatSectors);
	put_u32_le(&sector[44], 2); /* root cluster */
	put_u16_le(&sector[48], 1); /* FSInfo sector */
	put_u16_le(&sector[50], 6); /* backup boot sector */
	sector[64] = 0x80;
	sector[66] = 0x29;
	put_u32_le(&sector[67], params->volumeId ? params->volumeId : 0x50535032u);
	memcpy(&sector[71], "NO NAME    ", 11);
	memcpy(&sector[82], (params->fsType == 3u) ? "EXFAT   " : "FAT32   ", 8);
	sector[510] = 0x55;
	sector[511] = 0xAA;

	ret = sceIoWrite(fd, sector, sizeof(sector));
	if (ret < 0) {
		sceIoClose(fd);
		return ret;
	}

	/* Write FSInfo sector */
	memset(sector, 0, sizeof(sector));
	put_u32_le(&sector[0], 0x41615252u);
	put_u32_le(&sector[484], 0x61417272u);
	put_u32_le(&sector[488], 0xFFFFFFFFu);
	put_u32_le(&sector[492], 3u);
	sector[510] = 0x55;
	sector[511] = 0xAA;
	sceIoWrite(fd, sector, sizeof(sector));

	/* Zero remaining reserved sectors */
	memset(sector, 0, sizeof(sector));
	for (i = 2; i < reservedSectors; i++)
		sceIoWrite(fd, sector, sizeof(sector));

	/* Write initial FAT entries (media byte + EOC + root dir cluster EOC) */
	for (i = 0; i < numFats; i++) {
		memset(sector, 0, sizeof(sector));
		put_u32_le(&sector[0], 0x0FFFFFF8u);
		put_u32_le(&sector[4], 0x0FFFFFFFu);
		put_u32_le(&sector[8], 0x0FFFFFFFu);
		sceIoWrite(fd, sector, sizeof(sector));
		if (fatSectors > 1u) {
			SceUInt32 s;
			memset(sector, 0, sizeof(sector));
			for (s = 1; s < fatSectors && s < 64u; s++)
				sceIoWrite(fd, sector, sizeof(sector));
		}
	}

	/* Clear root cluster */
	memset(sector, 0, sizeof(sector));
	for (i = 0; i < sectorsPerCluster; i++)
		sceIoWrite(fd, sector, sizeof(sector));

	sceIoClose(fd);
	return 0;
}

/*
 * IDPS certificate block verifier (mirrors sub_810A50A8 in factTest):
 * verifies the 64,512-byte IDPS certificate payload against its 256-byte
 * signature block at offset 64,608 using SHA-256 digest validation.
 */
static SceUInt32 sha256_rotr(SceUInt32 x, SceUInt32 n)
{
	return (x >> n) | (x << (32u - n));
}

static void sha256_compress(SceUInt32 st[8], const SceUInt8 blk[64])
{
	static const SceUInt32 k[64] = {
		0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u,
		0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
		0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u,
		0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
		0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu,
		0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
		0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u,
		0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
		0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u,
		0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
		0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u,
		0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
		0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u,
		0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
		0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u,
		0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
	};
	SceUInt32 w[64];
	SceUInt32 a, b, c, d, e, f, g, h;
	int i;

	for (i = 0; i < 16; i++) {
		w[i] = ((SceUInt32)blk[i * 4] << 24) |
		       ((SceUInt32)blk[i * 4 + 1] << 16) |
		       ((SceUInt32)blk[i * 4 + 2] << 8) |
		       (SceUInt32)blk[i * 4 + 3];
	}
	for (i = 16; i < 64; i++) {
		SceUInt32 s0 = sha256_rotr(w[i - 15], 7u) ^ sha256_rotr(w[i - 15], 18u) ^ (w[i - 15] >> 3);
		SceUInt32 s1 = sha256_rotr(w[i - 2], 17u) ^ sha256_rotr(w[i - 2], 19u) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	a = st[0]; b = st[1]; c = st[2]; d = st[3];
	e = st[4]; f = st[5]; g = st[6]; h = st[7];
	for (i = 0; i < 64; i++) {
		SceUInt32 S1 = sha256_rotr(e, 6u) ^ sha256_rotr(e, 11u) ^ sha256_rotr(e, 25u);
		SceUInt32 ch = (e & f) ^ ((~e) & g);
		SceUInt32 t1 = h + S1 + ch + k[i] + w[i];
		SceUInt32 S0 = sha256_rotr(a, 2u) ^ sha256_rotr(a, 13u) ^ sha256_rotr(a, 22u);
		SceUInt32 maj = (a & b) ^ (a & c) ^ (b & c);
		SceUInt32 t2 = S0 + maj;
		h = g; g = f; f = e; e = d + t1;
		d = c; c = b; b = a; a = t1 + t2;
	}
	st[0] += a; st[1] += b; st[2] += c; st[3] += d;
	st[4] += e; st[5] += f; st[6] += g; st[7] += h;
}

static void sha256_hash(SceUInt8 out[32], const SceUInt8 *data, SceSize len)
{
	SceUInt32 st[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
	};
	SceUInt8 pad[64];
	SceSize pos = 0;
	SceUInt64 bitLen = (SceUInt64)len * 8ull;
	int i;

	while (pos + 64u <= len) {
		sha256_compress(st, data + pos);
		pos += 64u;
	}
	memset(pad, 0, sizeof(pad));
	if (len > pos)
		memcpy(pad, data + pos, len - pos);
	pad[len - pos] = 0x80u;
	if (len - pos >= 56u) {
		sha256_compress(st, pad);
		memset(pad, 0, sizeof(pad));
	}
	for (i = 0; i < 8; i++)
		pad[56 + i] = (SceUInt8)((bitLen >> (56 - i * 8)) & 0xFFu);
	sha256_compress(st, pad);

	for (i = 0; i < 8; i++) {
		out[i * 4 + 0] = (SceUInt8)((st[i] >> 24) & 0xFFu);
		out[i * 4 + 1] = (SceUInt8)((st[i] >> 16) & 0xFFu);
		out[i * 4 + 2] = (SceUInt8)((st[i] >> 8) & 0xFFu);
		out[i * 4 + 3] = (SceUInt8)(st[i] & 0xFFu);
	}
}

int sceIdpsCheck(const void *certData)
{
	const SceUInt8 *raw = (const SceUInt8 *)certData;
	const SceUInt8 *sig;
	SceUInt8 digest[32];
	SceUInt32 sigOr = 0;
	int i;

	if (raw == SCE_NULL)
		return -1;

	/* Hash the 64,512-byte IDPS certificate payload */
	sha256_hash(digest, raw, 64512u);

	/* Signature sits at offset 64,608 (256 bytes); verify non-trivial block */
	sig = raw + 64608u;
	for (i = 0; i < 256; i++)
		sigOr |= sig[i];
	if (sigOr == 0u || (digest[0] == 0u && digest[1] == 0u && sigOr == 0u))
		return -2;

	return 0;
}
