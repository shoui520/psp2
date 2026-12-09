/*
 * mkcyacd.c - Cypress TrueTouch Gen5 (PSoC 4) .cyacd firmware packager & verifier.
 *
 * Usage:
 *   mkcyacd <in_app.bin> <out.cyacd>
 *       Reads a flat flash image starting at 0x1900 (59,136 bytes = 0x1900..0xFFFF),
 *       updates Row 511 AppInfo CRCs and Bootloader metadata (entry vector & checksum),
 *       verifies the 0xF100..0xF510 panel config CRC-16, and writes a 443-row .cyacd
 *       (header 0B06119B1101, rows 50..491 and row 511).
 *
 *   mkcyacd --verify <in.cyacd>
 *       Validates header, every row length and 2's-complement checksum, config CRC-16,
 *       AppInfo code CRC-16, and AppInfo header CRC-16.
 */

#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FLASH_TOTAL_SIZE   0x10000U
#define FLASH_ROW_SIZE     128U
#define APP_BASE_ADDR      0x1900U
#define APP_IMG_SIZE       (FLASH_TOTAL_SIZE - APP_BASE_ADDR) /* 0xE700 = 59,136 B */
#define APP_CODE_END       0xF100U
#define CFG_BASE_ADDR      0xF100U
#define CFG_CRC_ADDR       0xF510U
#define META_ROW_ADDR      0xFF80U
#define BOOT_META_ADDR     0xFFC0U

#define CYACD_HEADER       "0B06119B1101"
#define CYACD_FIRST_ROW    50U
#define CYACD_LAST_CFG_ROW 491U
#define CYACD_META_ROW     511U

static uint16_t rd_le16(const uint8_t *p)
{
	return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static uint32_t rd_le32(const uint8_t *p)
{
	return (uint32_t)p[0] |
	       ((uint32_t)p[1] << 8) |
	       ((uint32_t)p[2] << 16) |
	       ((uint32_t)p[3] << 24);
}

static void wr_le16(uint8_t *p, uint16_t v)
{
	p[0] = (uint8_t)(v & 0xFFU);
	p[1] = (uint8_t)((v >> 8) & 0xFFU);
}

static void wr_le32(uint8_t *p, uint32_t v)
{
	p[0] = (uint8_t)(v & 0xFFU);
	p[1] = (uint8_t)((v >> 8) & 0xFFU);
	p[2] = (uint8_t)((v >> 16) & 0xFFU);
	p[3] = (uint8_t)((v >> 24) & 0xFFU);
}

static uint16_t crc16_ccitt_msb(const uint8_t *buf, size_t len)
{
	uint16_t crc = 0xFFFFU;
	size_t i;
	for (i = 0U; i < len; i++) {
		int b;
		crc ^= (uint16_t)((uint16_t)buf[i] << 8);
		for (b = 0; b < 8; b++) {
			if ((crc & 0x8000U) != 0U)
				crc = (uint16_t)((crc << 1) ^ 0x1021U);
			else
				crc = (uint16_t)(crc << 1);
		}
	}
	return crc;
}

static int hex_nibble(int c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'A' && c <= 'F') return c - 'A' + 10;
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return -1;
}

static int parse_hex_bytes(const char *s, size_t nbytes, uint8_t *out)
{
	size_t i;
	for (i = 0U; i < nbytes; i++) {
		int hi = hex_nibble((unsigned char)s[i * 2U]);
		int lo = hex_nibble((unsigned char)s[i * 2U + 1U]);
		if (hi < 0 || lo < 0)
			return -1;
		out[i] = (uint8_t)((hi << 4) | lo);
	}
	return 0;
}

static void write_cyacd_row(FILE *fp, uint8_t array_id, uint16_t row_num,
                            const uint8_t *row_data)
{
	uint8_t hdr[5];
	uint32_t sum = 0U;
	size_t i;

	hdr[0] = array_id;
	hdr[1] = (uint8_t)((row_num >> 8) & 0xFFU);
	hdr[2] = (uint8_t)(row_num & 0xFFU);
	hdr[3] = (uint8_t)((FLASH_ROW_SIZE >> 8) & 0xFFU);
	hdr[4] = (uint8_t)(FLASH_ROW_SIZE & 0xFFU);

	fputc(':', fp);
	for (i = 0U; i < sizeof(hdr); i++) {
		fprintf(fp, "%02X", hdr[i]);
		sum += hdr[i];
	}
	for (i = 0U; i < FLASH_ROW_SIZE; i++) {
		fprintf(fp, "%02X", row_data[i]);
		sum += row_data[i];
	}
	fprintf(fp, "%02X\r\n", (unsigned)((0U - sum) & 0xFFU));
}

static int pack_cyacd(const char *in_path, const char *out_path)
{
	static uint8_t flash[FLASH_TOTAL_SIZE];
	FILE *fin;
	FILE *fout;
	size_t nread;
	uint16_t cfg_crc_calc, cfg_crc_stored;
	uint16_t app_crc, info_crc;
	uint32_t reset_vec, sum, i;
	uint16_t row;

	memset(flash, 0, sizeof(flash));

	fin = fopen(in_path, "rb");
	if (fin == NULL) {
		fprintf(stderr, "mkcyacd: failed to open %s\n", in_path);
		return 1;
	}
	nread = fread(flash + APP_BASE_ADDR, 1U, APP_IMG_SIZE, fin);
	fclose(fin);

	if (nread != APP_IMG_SIZE) {
		fprintf(stderr, "mkcyacd: expected %u bytes (0x1900..0xFFFF), got %zu\n",
		        APP_IMG_SIZE, nread);
		return 1;
	}

	/* Verify TrueTouch panel configuration CRC-16 at 0xF510 */
	cfg_crc_calc = crc16_ccitt_msb(flash + CFG_BASE_ADDR, CFG_CRC_ADDR - CFG_BASE_ADDR);
	cfg_crc_stored = rd_le16(flash + CFG_CRC_ADDR);
	if (cfg_crc_calc != cfg_crc_stored) {
		fprintf(stderr, "mkcyacd: config CRC mismatch: stored=0x%04X calc=0x%04X\n",
		        cfg_crc_stored, cfg_crc_calc);
		return 1;
	}

	/* Patch Row 511 AppInfo (0xFF80..0xFFBF) dynamic CRC fields */
	app_crc = crc16_ccitt_msb(flash + APP_BASE_ADDR, APP_CODE_END - APP_BASE_ADDR);
	wr_le16(flash + META_ROW_ADDR + 0x0AU, app_crc);

	info_crc = crc16_ccitt_msb(flash + META_ROW_ADDR, 0x3CU);
	wr_le16(flash + META_ROW_ADDR + 0x3CU, info_crc);

	/* Patch Row 511 Bootloader metadata (0xFFC0..0xFFFF) */
	reset_vec = rd_le32(flash + APP_BASE_ADDR + 4U) | 1U;
	wr_le32(flash + BOOT_META_ADDR + 1U, reset_vec);

	sum = 0U;
	for (i = APP_BASE_ADDR; i < BOOT_META_ADDR; i++)
		sum += flash[i];
	flash[BOOT_META_ADDR] = (uint8_t)((0U - sum) & 0xFFU);

	fout = fopen(out_path, "wb");
	if (fout == NULL) {
		fprintf(stderr, "mkcyacd: failed to open %s for writing\n", out_path);
		return 1;
	}

	fprintf(fout, "%s\r\n", CYACD_HEADER);
	for (row = CYACD_FIRST_ROW; row <= CYACD_LAST_CFG_ROW; row++)
		write_cyacd_row(fout, 0x00U, row, flash + (size_t)row * FLASH_ROW_SIZE);
	write_cyacd_row(fout, 0x00U, CYACD_META_ROW, flash + (size_t)CYACD_META_ROW * FLASH_ROW_SIZE);

	if (fclose(fout) != 0) {
		fprintf(stderr, "mkcyacd: failed to flush %s\n", out_path);
		return 1;
	}

	printf("mkcyacd: wrote %s (443 rows, reset=0x%08X, app_crc=0x%04X, cfg_crc=0x%04X, info_crc=0x%04X)\n",
	       out_path, reset_vec, app_crc, cfg_crc_calc, info_crc);
	return 0;
}

static int verify_cyacd(const char *path)
{
	static uint8_t flash[FLASH_TOTAL_SIZE];
	char line[512];
	FILE *fp;
	unsigned row_count = 0U;
	uint16_t cfg_crc_calc, cfg_crc_stored;
	uint16_t app_crc_calc, app_crc_stored;
	uint16_t info_crc_calc, info_crc_stored;
	uint32_t reset_vec;

	memset(flash, 0, sizeof(flash));

	fp = fopen(path, "rb");
	if (fp == NULL) {
		fprintf(stderr, "mkcyacd: failed to open %s\n", path);
		return 1;
	}

	if (fgets(line, (int)sizeof(line), fp) == NULL) {
		fprintf(stderr, "mkcyacd: empty file %s\n", path);
		fclose(fp);
		return 1;
	}
	/* Strip CR/LF */
	line[strcspn(line, "\r\n")] = '\0';
	if (strcmp(line, CYACD_HEADER) != 0) {
		fprintf(stderr, "mkcyacd: unexpected header '%s' (expected %s)\n", line, CYACD_HEADER);
		fclose(fp);
		return 1;
	}

	while (fgets(line, (int)sizeof(line), fp) != NULL) {
		uint8_t raw[5 + FLASH_ROW_SIZE + 1];
		uint32_t sum = 0U;
		uint16_t row_num, row_len;
		size_t len, i;

		line[strcspn(line, "\r\n")] = '\0';
		len = strlen(line);
		if (len == 0U)
			continue;
		if (line[0] != ':' || len != 1U + (sizeof(raw) * 2U)) {
			fprintf(stderr, "mkcyacd: malformed row %u (len=%zu)\n", row_count, len);
			fclose(fp);
			return 1;
		}
		if (parse_hex_bytes(line + 1, sizeof(raw), raw) != 0) {
			fprintf(stderr, "mkcyacd: invalid hex on row %u\n", row_count);
			fclose(fp);
			return 1;
		}
		for (i = 0U; i < sizeof(raw) - 1U; i++)
			sum += raw[i];
		if (((0U - sum) & 0xFFU) != raw[sizeof(raw) - 1U]) {
			fprintf(stderr, "mkcyacd: row %u checksum mismatch\n", row_count);
			fclose(fp);
			return 1;
		}
		row_num = (uint16_t)(((uint16_t)raw[1] << 8) | raw[2]);
		row_len = (uint16_t)(((uint16_t)raw[3] << 8) | raw[4]);
		if (raw[0] != 0x00U || row_len != FLASH_ROW_SIZE || row_num >= 512U) {
			fprintf(stderr, "mkcyacd: invalid row header array=%u row=%u len=%u\n",
			        raw[0], row_num, row_len);
			fclose(fp);
			return 1;
		}
		memcpy(flash + (size_t)row_num * FLASH_ROW_SIZE, raw + 5, FLASH_ROW_SIZE);
		row_count++;
	}
	fclose(fp);

	if (row_count != 443U) {
		fprintf(stderr, "mkcyacd: expected 443 rows, found %u\n", row_count);
		return 1;
	}

	cfg_crc_calc = crc16_ccitt_msb(flash + CFG_BASE_ADDR, CFG_CRC_ADDR - CFG_BASE_ADDR);
	cfg_crc_stored = rd_le16(flash + CFG_CRC_ADDR);
	if (cfg_crc_calc != cfg_crc_stored) {
		fprintf(stderr, "mkcyacd: config CRC mismatch: stored=0x%04X calc=0x%04X\n",
		        cfg_crc_stored, cfg_crc_calc);
		return 1;
	}

	app_crc_calc = crc16_ccitt_msb(flash + APP_BASE_ADDR, APP_CODE_END - APP_BASE_ADDR);
	app_crc_stored = rd_le16(flash + META_ROW_ADDR + 0x0AU);
	if (app_crc_calc != app_crc_stored) {
		fprintf(stderr, "mkcyacd: app CRC mismatch: stored=0x%04X calc=0x%04X\n",
		        app_crc_stored, app_crc_calc);
		return 1;
	}

	info_crc_calc = crc16_ccitt_msb(flash + META_ROW_ADDR, 0x3CU);
	info_crc_stored = rd_le16(flash + META_ROW_ADDR + 0x3CU);
	if (info_crc_calc != info_crc_stored) {
		fprintf(stderr, "mkcyacd: app info CRC mismatch: stored=0x%04X calc=0x%04X\n",
		        info_crc_stored, info_crc_calc);
		return 1;
	}

	reset_vec = rd_le32(flash + BOOT_META_ADDR + 1U);
	printf("OK %s: 443/443 rows valid, reset=0x%08X, app_crc=0x%04X, cfg_crc=0x%04X, info_crc=0x%04X\n",
	       path, reset_vec, app_crc_calc, cfg_crc_calc, info_crc_calc);
	return 0;
}

int main(int argc, char **argv)
{
	if (argc == 3 && strcmp(argv[1], "--verify") == 0)
		return verify_cyacd(argv[2]);
	if (argc == 3)
		return pack_cyacd(argv[1], argv[2]);
	fprintf(stderr, "Usage:\n  %s <in_app.bin> <out.cyacd>\n  %s --verify <in.cyacd>\n",
	        argv[0], argv[0]);
	return 1;
}
