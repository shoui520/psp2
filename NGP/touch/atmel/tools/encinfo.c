/*
 * encinfo.c - Parse and validate Atmel maXTouch encrypted bootloader (.enc) frames.
 *
 * Atmel maXTouch .enc firmware images consist of a sequence of length-prefixed
 * frames sent verbatim to the on-chip masked ROM bootloader over SPI/I2C:
 *   uint16_t be_frame_len;         // payload length including 2-byte CRC
 *   uint8_t  ciphertext[len];      // AES-128 encrypted bootloader block + CRC16
 *
 * The ciphertext is decrypted exclusively inside Atmel's masked silicon ROM
 * bootloader using vendor-internal keys not present in host firmware.
 */
#include <stdio.h>
#include <stdlib.h>

#include "maxtouch_cfg.h"

static int parse_enc_file(const char *path, MxtEncSummary *out)
{
	FILE *fp;
	long fsize;
	uint8_t *buf;
	size_t off = 0;

	fp = fopen(path, "rb");
	if (!fp) {
		perror(path);
		return -1;
	}
	if (fseek(fp, 0, SEEK_END) != 0 || (fsize = ftell(fp)) < 0 || fseek(fp, 0, SEEK_SET) != 0) {
		perror(path);
		fclose(fp);
		return -1;
	}

	buf = (uint8_t *)malloc((size_t)fsize);
	if (!buf) {
		fclose(fp);
		return -1;
	}
	if (fsize > 0 && fread(buf, 1, (size_t)fsize, fp) != (size_t)fsize) {
		perror(path);
		free(buf);
		fclose(fp);
		return -1;
	}
	fclose(fp);

	out->file_size = (size_t)fsize;
	out->bytes_consumed = 0;
	out->frame_count = 0;
	out->min_frame_len = 0xFFFFU;
	out->max_frame_len = 0;
	out->exact_fit = 0;

	while (off + 2U <= out->file_size) {
		uint16_t flen = (uint16_t)(((uint16_t)buf[off] << 8) | buf[off + 1U]);
		if (flen == 0 || off + 2U + flen > out->file_size)
			break;
		if (flen < out->min_frame_len)
			out->min_frame_len = flen;
		if (flen > out->max_frame_len)
			out->max_frame_len = flen;
		out->frame_count++;
		off += 2U + flen;
	}

	out->bytes_consumed = off;
	out->exact_fit = (off == out->file_size);
	free(buf);
	return 0;
}

int main(int argc, char **argv)
{
	int i;
	int rc = 0;

	if (argc < 2) {
		fprintf(stderr, "Usage: %s <file.enc> [...]\n", argv[0]);
		return 1;
	}

	for (i = 1; i < argc; i++) {
		MxtEncSummary sum;
		if (parse_enc_file(argv[i], &sum) != 0) {
			rc = 1;
			continue;
		}
		printf("%s: size=%zu consumed=%zu exact=%s frames=%u len=[%u..%u]\n",
		       argv[i], sum.file_size, sum.bytes_consumed,
		       sum.exact_fit ? "yes" : "NO",
		       sum.frame_count,
		       sum.frame_count ? sum.min_frame_len : 0U,
		       sum.max_frame_len);
		if (!sum.exact_fit)
			rc = 1;
	}
	return rc;
}
