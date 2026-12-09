/*
 * mkcfg.c - Emit Atmel maXTouch peri2 type-0x11 configuration register streams.
 *
 * Each output .bin is a sequence of { uint16_t le_addr, uint8_t val } records
 * matching the exact peri2 firmware package payloads.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cfg_tables.h"

static const MxtConfigImage *const k_all_configs[] = {
	&g_mxt_cfg_800a_front_v0d01,
	&g_mxt_cfg_800a_front_v0d03,
	&g_mxt_cfg_800a_front_v0e01,
	&g_mxt_cfg_800a_rear_v8d01,
	&g_mxt_cfg_800a_rear_v8d02,
	&g_mxt_cfg_800a_rear_v8e01,
	&g_mxt_cfg_8227_rear_v9e0b,
	&g_mxt_cfg_8227_rear_va805,
	&g_mxt_cfg_8227_rear_vad06,
	&g_mxt_cfg_822b_front_v1e07,
	&g_mxt_cfg_8234_front_v3203,
	&g_mxt_cfg_823a_rear_vb204,
};

static int write_config_bin(const char *out_dir, const MxtConfigImage *cfg)
{
	char path[512];
	FILE *fp;
	uint8_t r;
	size_t total_regs = 0;

	if (snprintf(path, sizeof(path), "%s/%s", out_dir, cfg->filename) >= (int)sizeof(path)) {
		fprintf(stderr, "mkcfg: output path too long for %s\n", cfg->filename);
		return -1;
	}

	fp = fopen(path, "wb");
	if (!fp) {
		perror(path);
		return -1;
	}

	for (r = 0; r < cfg->run_count; r++) {
		const MxtRegRun *run = &cfg->runs[r];
		uint16_t i;
		for (i = 0; i < run->count; i++) {
			uint16_t addr = (uint16_t)(run->start_addr + i);
			uint8_t rec[3];
			rec[0] = (uint8_t)(addr & 0xFFU);
			rec[1] = (uint8_t)((addr >> 8) & 0xFFU);
			rec[2] = run->values[i];
			if (fwrite(rec, 1, sizeof(rec), fp) != sizeof(rec)) {
				perror(path);
				fclose(fp);
				return -1;
			}
			total_regs++;
		}
	}

	if (fclose(fp) != 0) {
		perror(path);
		return -1;
	}

	printf("  [OK] %-34s chip=0x%04x ver=0x%04x (%s, %zu regs, %zu bytes)\n",
	       cfg->filename, cfg->chip_id, cfg->config_version,
	       cfg->panel ? "rear" : "front", total_regs, total_regs * 3U);
	return 0;
}

int main(int argc, char **argv)
{
	const char *out_dir;
	size_t i;

	if (argc != 2) {
		fprintf(stderr, "Usage: %s <output_dir>\n", argv[0]);
		return 1;
	}

	out_dir = argv[1];
	for (i = 0; i < sizeof(k_all_configs) / sizeof(k_all_configs[0]); i++) {
		if (write_config_bin(out_dir, k_all_configs[i]) != 0)
			return 1;
	}
	return 0;
}
