#include <stdio.h>
#include <string.h>

#include "config.h"
#include "dataflash.h"

/*
 * Host-side deterministic Data Flash (1024 B) builder for TI bq27520 / Abby.
 * Produces big-endian binary identical to Sony's extracted Data Flash image
 * for both ABBY_FW=0x0413 (DF v004a) and ABBY_FW=0x0414 (DF v004c).
 */

static uint16_t host_be16(uint16_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return (uint16_t)(((v & 0x00ffU) << 8) | ((v >> 8) & 0x00ffU));
#endif
}

static uint32_t host_be32(uint32_t v)
{
#if defined(__BYTE_ORDER__) && (__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)
    return v;
#else
    return ((v & 0x000000ffUL) << 24) |
           ((v & 0x0000ff00UL) << 8)  |
           ((v & 0x00ff0000UL) >> 8)  |
           ((v & 0xff000000UL) >> 24);
#endif
}

static void put_u16_array(uint16_t *dst, const uint16_t *src, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++) {
        dst[i] = host_be16(src[i]);
    }
}

static void put_s16_array(int16_t *dst, const int16_t *src, size_t count)
{
    size_t i;
    for (i = 0; i < count; i++) {
        dst[i] = (int16_t)host_be16((uint16_t)src[i]);
    }
}

static void build_df_image(df_image_t *df)
{
    static const uint16_t k_ocv_curve[40] = {
        4195, 4168, 4141, 4117, 4092, 4070, 4048, 4028,
        4008, 3990, 3972, 3956, 3941, 3926, 3909, 3888,
        3868, 3849, 3833, 3823, 3814, 3807, 3800, 3795,
        3791, 3787, 3786, 3785, 3783, 3778, 3768, 3756,
        3738, 3717, 3707, 3701, 3670, 3632, 3499, 2987
    };

    static const int16_t k_docv_curve[40] = {
        -213, -191, -170, -159, -153, -197, -234, -223,
        -223, -277, -331, -385, -418, -385, -280,    2,
         154,   46,  -30,  -51,  -73,  -95, -137, -202,
        -294, -414, -781, -1357, -1811, -2180, -2245, -2126,
        -2052, -1998, -1801, -1552, -1616, -1768, -4963, -22301
    };

    static const int16_t k_ra0_def[15] = {
        -62, -62, -89, -117, -37, -25, -31, 7,
         23,  18,   5,   30,  78,   7, -41
    };

    static const int16_t k_ra_pack1[15] = {
        -367, -367, -336, -297, -337, -358, -362, -427,
        -433, -419, -423, -468, -434, -281, -197
    };

    static const int16_t k_ra1_def[15] = {
        114, 207, 223, 246, 199, 197, 216, 206,
        197, 180, 201, 217, 204, 275, 712
    };

    static const uint16_t k_ext_coeff_a[5] = { 0xd61fU, 0x463aU, 0xb52aU, 0x6d0cU, 0x054eU };
    static const uint16_t k_ext_coeff_b[5] = { 0xfefdU, 0x01ccU, 0xf598U, 0x1197U, 0x2db7U };
    static const uint16_t k_int_coeff_a[4] = { 0x0000U, 0x0000U, 0xd07eU, 0x17dfU };
    static const uint16_t k_int_coeff_b[5] = { 0x0000U, 0x17f3U, 0x0000U, 0x3a36U, 0xfd91U };
    static const uint16_t k_int_extra[5]   = { 0x0025U, 0x3001U, 0x008fU, 0x9c2dU, 0x0fcfU };

    static const uint8_t k_cal_curr[19] = {
        0xef, 0x05, 0x11, 0x05, 0x01, 0x00, 0x00, 0x10,
        0x01, 0x00, 0x3c, 0x00, 0x50, 0x3c, 0x00, 0x64,
        0x3c, 0x00, 0x20
    };

    static const uint8_t k_it_cfg[89] = {
        0x01, 0x00, 0x02, 0xbc, 0x01, 0x2c, 0x00, 0x1e, 0x00, 0xc8,
        0xc8, 0x14, 0x08, 0x00, 0x3c, 0x0e, 0x10, 0x00, 0x0a, 0x46,
        0x05, 0x1e, 0x03, 0x0f, 0x0a, 0x03, 0x20, 0x00, 0x64, 0x46,
        0x50, 0x0a, 0x0e, 0xd9, 0x0e, 0x9d, 0x01, 0x90, 0x00, 0x64,
        0x19, 0x25, 0x5a, 0x0b, 0x14, 0x60, 0x0b, 0xb8, 0x01, 0x2c,
        0x28, 0x01, 0xf4, 0x00, 0x00, 0x03, 0xe8, 0x03, 0xe8, 0x00,
        0x0a, 0x46, 0x50, 0x03, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x43, 0x80, 0x04, 0x01, 0x14, 0x00, 0x1e,
        0x00, 0x00, 0x00, 0x00, 0x13, 0x88, 0x00, 0xc8, 0x0a
    };

    static const uint8_t k_data_limits[13] = {
        0x00, 0x84, 0x00, 0x19, 0x00, 0x32, 0x28, 0x5a, 0x46, 0x64,
        0x46, 0x00, 0x32
    };

    static const uint8_t k_power_raw[14] = {
        0x05, 0x00, 0x32, 0x01, 0xc2, 0x14, 0x14, 0x00, 0x08, 0x00,
        0x00, 0x01, 0x00, 0x00
    };

    static const uint8_t k_curr_raw[6] = {
        0x00, 0x3c, 0x3c, 0x01, 0x01, 0x90
    };

    static const uint8_t k_auth_key[16] = {
        0x01, 0x23, 0x45, 0x67, 0x89, 0xab, 0xcd, 0xef,
        0xfe, 0xdc, 0xba, 0x98, 0x76, 0x54, 0x32, 0x10
    };

    static const uint8_t k_cfg_data[37] = {
        0x00, 0x64, 0x01, 0xb0, 0x00, 0x0a, 0x0e, 0x10, 0xf6, 0xf8,
        0x30, 0x00, 0x31, 0x00, 0x21, 0x00, 0x01, 0x00, 0x00, 0x08,
        0xa2, 0x5a, 0x64, 0x09, 0x10, 0x21, 0x88, 0xfe, 0x46, 0x07,
        'b',  'q',  '2',  '7',  '5',  '2',  '0'
    };

    static const uint8_t k_cfg_extra[23] = {
        0xb9, 0xba, 0x5c, 0x5d, 0x32, 0x00, 0x00, 0x00, 0x00, 0x05,
        0x00, 0x00, 0x00, 0x00, 0x05, 0x0b, 0xb8, 0x00, 0x00, 0xfc,
        0xd6, 0xf4, 0x48
    };

    static const uint16_t k_task_stacks[7] = {
        0x0400U, 0x0367U, 0x034fU, 0x0302U, 0x0400U, 0x0367U, 0x0325U
    };
    static const uint8_t k_task_flags[7] = {
        0xe0U, 0xa2U, 0xa1U, 0xa0U, 0xe0U, 0xa0U, 0xa0U
    };

#if ABBY_FW == 0x0413
    static const uint16_t k_task_entries[7] = {
        0x323dU, 0x0781U, 0x2862U, 0x1797U, 0x06ccU, 0x03cbU, 0x0427U
    };
    const f4_t cc_gain = 0x806a3d60UL;
    const f4_t cc_delta = 0x95053f90UL;
    const int16_t cc_offset = (int16_t)0xfab6U;
    const uint16_t cal_extra = 0x0702U;
    const uint16_t if_hdr_flags = 0x0400U;
    const uint32_t if_crc32 = 0x92d5068dUL;
    const uint8_t if_ctrl = 0x00U;
    const uint32_t df_write_count = 0x00000027UL;
#else
    static const uint16_t k_task_entries[7] = {
        0x3247U, 0x0781U, 0x286cU, 0x17a1U, 0x06ccU, 0x03cbU, 0x0427U
    };
    const f4_t cc_gain = 0x806d2596UL;
    const f4_t cc_delta = 0x9506e902UL;
    const int16_t cc_offset = (int16_t)0xfa8eU;
    const uint16_t cal_extra = 0x0701U;
    const uint16_t if_hdr_flags = 0x2f00U;
    const uint32_t if_crc32 = 0x90f93ff3UL;
    const uint8_t if_ctrl = 0x01U;
    const uint32_t df_write_count = 0x00000083UL;
#endif

    size_t i;

    memset(df, 0xff, sizeof(*df));

    /* Subclass Task Table (0x4000..0x4022) */
    for (i = 0; i < 7; i++) {
        df->task_table[i].entry = host_be16(k_task_entries[i]);
        df->task_table[i].stack_top = host_be16(k_task_stacks[i]);
        df->task_table[i].flags = k_task_flags[i];
    }

    /* SC 0x68: Calibration Data (0x4023..0x4032) */
    df->sc68_cal.cc_gain = host_be32(cc_gain);
    df->sc68_cal.cc_delta = host_be32(cc_delta);
    df->sc68_cal.cc_offset = (int16_t)host_be16((uint16_t)cc_offset);
    df->sc68_cal.board_offset = 0;
    df->sc68_cal.int_temp_offset = 0x4c;
    df->sc68_cal.ext_temp_offset = 0;
    df->sc68_cal.pack_v_offset = 0;
    df->sc68_cal.cal_extra_flags = host_be16(cal_extra);

    /* SC 0x69: Calibration Config (0x4033..0x4045) */
    df->sc69_cal_cfg.cc_gain_min_mv = (int16_t)host_be16(3000U);
    df->sc69_cal_cfg.cc_gain_max_mv = (int16_t)host_be16(4200U);
    df->sc69_cal_cfg.volt_cal_min_mv = (int16_t)host_be16(2980U);
    df->sc69_cal_cfg.temp_cal_delay_ms = host_be16(1000U);
    df->sc69_cal_cfg.pad0 = 0x00U;
    df->sc69_cal_cfg.cc_cal_samples = 32U;
    df->sc69_cal_cfg.adc_cal_delay_ms = host_be16(1000U);
    df->sc69_cal_cfg.pad1 = 0x00U;
    df->sc69_cal_cfg.v_cal_samples = 32U;
    df->sc69_cal_cfg.pad2 = 0x00U;
    df->sc69_cal_cfg.t_cal_samples = 32U;
    df->sc69_cal_cfg.board_cal_v = host_be16(0x1096U);
    df->sc69_cal_cfg.flags = 0x00U;

    /* SC 0x6a: Temperature Model (0x4046..0x4077) */
    put_u16_array((uint16_t *)df->sc6a_temp_model.ext_coeff_a, k_ext_coeff_a, 5);
    put_u16_array((uint16_t *)df->sc6a_temp_model.ext_coeff_b, k_ext_coeff_b, 5);
    df->sc6a_temp_model.ext_r0 = (int16_t)host_be16(0x2c4aU);
    put_u16_array((uint16_t *)df->sc6a_temp_model.int_coeff_a, k_int_coeff_a, 4);
    put_u16_array((uint16_t *)df->sc6a_temp_model.int_coeff_b, k_int_coeff_b, 5);
    put_u16_array((uint16_t *)df->sc6a_temp_model.int_extra, k_int_extra, 5);

    /* SC 0x6b: Current Calibration & Deadbands (0x4078..0x408a) */
    memcpy(df->sc6b_cal_curr.raw, k_cal_curr, sizeof(k_cal_curr));

    /* SC 0x52: State (0x408b..0x409f) */
    df->sc52_state.qmax_cell0 = (int16_t)host_be16(2394U);
    df->sc52_state.cycle_count = host_be16(0U);
    df->sc52_state.update_status = 0x06U;
    df->sc52_state.ocv_init = host_be16(4200U);
    df->sc52_state.avg_i_raw = (int32_t)host_be32(0x0000fcd6UL);
    df->sc52_state.avg_i_last_run = (int16_t)host_be16(0xf448U);
    df->sc52_state.avg_p_last_run = (int16_t)host_be16(0x0000U);
    df->sc52_state.delta_v_init = (int16_t)host_be16(700U);
    df->sc52_state.t_ambient = (int16_t)host_be16(0x019cU);
    df->sc52_state.state_extra = host_be16(0x04eeU);

    /* SC 0x50: Impedance Track Config (0x40a0..0x40f8) */
    memcpy(df->sc50_it_cfg.raw, k_it_cfg, sizeof(k_it_cfg));

    /* SC 0x53: ChemID & OCV Table (0x40f9..0x414c) */
    df->sc53_ra0.chem_id = host_be16(0x0162U);
    df->sc53_ra0.qmax_init = (int16_t)host_be16(0x095aU);
    put_u16_array(df->sc53_ra0.ocv, k_ocv_curve, 40);

    /* SC 0x54 / 0x55 / 0x6c / 0x57 */
    put_s16_array(df->sc54_docv, k_docv_curve, 40);
    put_s16_array(df->sc55_ra0_def, k_ra0_def, 15);
    put_s16_array(df->sc6c_rapack1, k_ra_pack1, 15);
    put_s16_array(df->sc57_ra1_def, k_ra1_def, 15);

    /* SC 0x20: Charging (0x41f7..0x41fc) */
    df->sc20_chg.inhibit_temp_lo = (int16_t)host_be16((uint16_t)(int16_t)-300);
    df->sc20_chg.inhibit_temp_hi = (int16_t)host_be16(900U);
    df->sc20_chg.inhibit_temp_hys = (int16_t)host_be16(50U);

    /* SC 0x22: Charge Termination (0x41fd..0x4206) */
    df->sc22_chg_term.taper_current = (int16_t)host_be16(200U);
    df->sc22_chg_term.taper_voltage = (int16_t)host_be16(4200U);
    df->sc22_chg_term.min_taper_cap = (int16_t)host_be16(50U);
    df->sc22_chg_term.taper_window = (int16_t)host_be16((uint16_t)(int16_t)-50);
    df->sc22_chg_term.chg_term_extra = host_be16(0x028aU);

    /* SC 0x24 / 0x40 / 0x44 / 0x51 */
    memcpy(df->sc24_data.raw, k_data_limits, sizeof(k_data_limits));
    df->sc40_regs.op_cfg = host_be16(0x21f9U);
    df->sc40_regs.op_cfg_b = 0xc2U;
    df->sc40_regs.i2c_cfg = 0x0bU;
    df->sc40_regs.bat_insert_cfg[0] = 0x00U;
    df->sc40_regs.bat_insert_cfg[1] = 0x00U;
    df->sc40_regs.bat_insert_cfg[2] = 0x14U;

    df->sc44_power.flash_update_ok_v = host_be16(2800U);
    df->sc44_power.sleep_current = (int16_t)host_be16(10U);
    memcpy(df->sc44_power.raw, k_power_raw, sizeof(k_power_raw));

    df->sc51_curr.dsg_current_th = (int16_t)host_be16(60U);
    df->sc51_curr.chg_current_th = (int16_t)host_be16(65U);
    df->sc51_curr.quit_current = (int16_t)host_be16(40U);
    memcpy(df->sc51_curr.raw, k_curr_raw, sizeof(k_curr_raw));

    /* SC 0x70: Security (0x4239..0x4254) */
    df->sc70_sec.unseal_key[0] = host_be16(0x3672U);
    df->sc70_sec.unseal_key[1] = host_be16(0x0414U);
    df->sc70_sec.full_access_key[0] = host_be16(0xffffU);
    df->sc70_sec.full_access_key[1] = host_be16(0xffffU);
    memcpy(df->sc70_sec.auth_key, k_auth_key, sizeof(k_auth_key));
    df->sc70_sec.seal_csum[0] = host_be16(0x0defU);
    df->sc70_sec.seal_csum[1] = host_be16(0x0facU);

    /* SC 0x02: Safety (0x4255..0x425f) */
    df->sc02_safety.ot_chg_temp = host_be16(600U);
    df->sc02_safety.ot_chg_time = 5U;
    df->sc02_safety.ot_chg_rec = host_be16(550U);
    df->sc02_safety.ot_dsg_temp = host_be16(600U);
    df->sc02_safety.ot_dsg_time = 5U;
    df->sc02_safety.ot_dsg_rec = host_be16(550U);
    df->sc02_safety.extra_flag = 0x0cU;

    /* SC 0x33: GG Extra (0x4260..0x4269) */
    memset(df->sc33_gg, 0x00, sizeof(df->sc33_gg));

    /* SC 0x38: IF CRC32 & Control (0x426a..0x4270) */
    df->sc38_fw_csum.hdr_flags = host_be16(if_hdr_flags);
    df->sc38_fw_csum.if_crc32 = host_be32(if_crc32);
    df->sc38_fw_csum.ctrl = if_ctrl;

    /* SC 0x30 / 0x31 / 0x39 / page0_init (0x4271..0x42ed) */
    memcpy(df->sc30_cfg_data.raw, k_cfg_data, sizeof(k_cfg_data));
    memcpy(df->sc31_cfg_extra, k_cfg_extra, sizeof(k_cfg_extra));
    memset(df->sc39_mfr_info, 0x00, sizeof(df->sc39_mfr_info));
    df->sc39_mfr_info[0] = (uint8_t)(ABBY_DF_VERSION & 0xffU);
    df->sc39_mfr_info[2] = 0x01U;
    df->sc39_mfr_info[6] = 0xa2U;
    df->sc39_mfr_info[7] = 0x08U;
    df->sc39_mfr_info[8] = 0x10U;
    df->sc39_mfr_info[9] = 0x09U;
    df->page0_init = 0x01U;

    /* SC 0x5b / 0x5d: Active Ra0 / Ra1 rows (0x4300..0x437f) */
    df->sc5b_ra0_row.flag = (int16_t)host_be16(0x0055U);
    put_s16_array(df->sc5b_ra0_row.ra, k_ra1_def, 15);
    memset(df->sc5b_ra0_row.pad, 0x00, sizeof(df->sc5b_ra0_row.pad));

    df->sc5d_ra1_row.flag = (int16_t)host_be16(0xffffU);
    put_s16_array(df->sc5d_ra1_row.ra, k_ra1_def, 15);
    memset(df->sc5d_ra1_row.pad, 0x00, sizeof(df->sc5d_ra1_row.pad));

    /* Row 29 (0x4380..0x43bf): Flash backup mirror of Row 9 (0x4240..0x427f) */
    memcpy(df->df_backup_row, ((const uint8_t *)df) + 0x0240U, ABBY_DF_ROW_SIZE);

    /* Row 30 (0x43c0..0x43ff): Meta row */
    df->df_meta_row.backup_status = host_be32(0xffffffffUL);
    df->df_meta_row.write_count = host_be32(df_write_count);
    df->df_meta_row.write_count_comp = host_be32((~df_write_count) - 1UL);
}

int main(int argc, char **argv)
{
    df_image_t df;
    const char *out_path;
    FILE *fp;

    if (argc != 2) {
        fprintf(stderr, "usage: %s <output-df.bin>\n", argv[0]);
        return 2;
    }
    out_path = argv[1];

    build_df_image(&df);

    fp = fopen(out_path, "wb");
    if (fp == NULL) {
        perror("fopen");
        return 1;
    }
    if (fwrite(&df, 1, sizeof(df), fp) != sizeof(df)) {
        perror("fwrite");
        fclose(fp);
        return 1;
    }
    if (fclose(fp) != 0) {
        perror("fclose");
        return 1;
    }
    return 0;
}
