/*
 * dfcpm itself: what it is started with, what it keeps between runs (in the boot
 * loader's environment and in /work), the target's boot parameters, and the threads
 * that run beside the protocols.
 */

#ifndef MAIN_H
#define MAIN_H

#include <sys/types.h>
#include <sys/time.h>

/* what main_get_setting() gives the settings by */
#define MAIN_USBDIRECT		1
#define MAIN_LOG_VIA_CTTYP	2
#define MAIN_LOG_VIA_NTTYP	3
#define MAIN_TIMER_EN		4
#define MAIN_DL_RECOVERY	5
#define MAIN_BOOTPARAM_STATUS	6

/* the target as main sees it: not there, and the CP's own update in the way */
#define MAIN_TARGET_DOWN	1
#define MAIN_TARGET_UPDATING	2

void main_bootparam_put_word(unsigned int offset, u_int32_t word);
u_int32_t main_pack_version(int board_id, int board_class, unsigned int version);
int main_bootparam_bit(unsigned int bit);
void main_nothing(void);
void main_nothing_more(void);
int main_zero(void);
const void *main_get_bootparam(void);
void main_set_usbdirect(int on);
int main_set_log_via_cttyp(int on);
int main_set_log_via_nttyp(int on);
int main_get_log_via_nttyp(void);
int main_is_development_mode(void);
const void *main_get_cpid(void);
const void *main_get_serial_id(void);
const void *main_get_activation_key(void);
u_int32_t main_get_bootparam_status(void);
int main_target_down(void);
int main_get_status(void);
int main_zero_more(void);
void main_before_restart(void);
int main_set_timer_en(int on);
int main_put_tty_line(const char *line);
int main_save_settings_info(void);
int main_get_expiry(int *remain, int *base);
int main_read_ids(void);
bool main_get_dl_recovery(void);
bool main_get_settings_dirty(void);
bool main_get_auto_power_on(void);
int main_env_get(const char *name, char *text, int size);
bool main_get_mode_changed(void);
int main_set_expiry(int seconds);
int main_set_hw_info(int hw_info);
int main_save_rtc_difference(void);
int main_set_dl_recovery(int on);
int main_env_set(const char *name, const char *text);
int main_set_mode_changed(int on);
int main_clear_cache(int all);
int main_before_start(void);
int main_power_changing(int stopping);
int main_serial_event(int handle, int event);
void main_log_notify(void);
int main_tty_term(void);
void main_sleep_forever(void) __attribute__((noreturn));
int main_update_target_down(void);
bool main_parse_arguments(int argc, char **argv);
void main_serial_byte(u_int8_t *byte);
void main_print_hook(const char *string, int length);
int main_tty_init(void);
int main_bootparam_init(void) __attribute__((noinline));
bool main_is_before(const struct timeval *start, const struct timeval *span);
int main_update_hw_info(void);
void *main_syscon_thread(void *argument);
int main_set_activation_key(const void *key);
void *main_versions_thread(void *argument);
int main_save_event_log(const char *name, const void *bytes, size_t size);
int main_copy_bootparam(void *bytes);
int main_event_ignored(void);
int main_start_bootparam_thread(void);
int main_start_light_thread(void);
int main_send_bootparam(int fresh);
int main_after_reset(void);
void main_bootparam_thread(void *argument) __attribute__((noreturn));
int main_load_event_log(const char *name, void **bytes, size_t *size);
int main_load_event_log_default(void **bytes, size_t *size, u_int32_t *more);
int main_read_file(const char *path, void **bytes, size_t *size);
int main_load_settings_info(void);
int main_set_auto_power_on(int on);
int main_rtc_init(void);
void *main_rtc_thread(void *argument);
void main_set_settings_dirty(int dirty);
int main_save_settings(void);
int main_enable_settings_save(void);
int main_link_event(int handle, int event);
int main_log_versions(void);
int main_load_settings(void);
u_int32_t main_get_setting(int which);
void main_update_state(int light);
int main_tell_status(int count);
void main_print_uptime(void);
void main_state_changed(unsigned int state, unsigned int before);
int main_set_bootparam(const void *bytes);
int main_run(int argc, char **argv);
void *main_light_thread(void *argument) __attribute__((noreturn));

#endif /* MAIN_H */
