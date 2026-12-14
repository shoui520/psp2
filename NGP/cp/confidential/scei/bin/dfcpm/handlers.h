/*
 * What dfcpm does with the messages of its protocols, and what main asks of it: the
 * target started and stopped for the hosts, the CP's update and restart.
 */

#ifndef HANDLERS_H
#define HANDLERS_H

#include <sys/types.h>

#include "cpup.h"
#include "dcmp.h"
#include "powerp.h"
#include "protocol.h"
#include "sdcmp.h"
#include "stsmp.h"
#include "tsmp.h"
#include "ttyp.h"

/* the CP's own update */
#define UPDATE_NONE		0
#define UPDATE_TRANSFERRING	1
#define UPDATE_TRANSFERRED	2	/* the package is whole, and written to its file */
#define UPDATE_UPDATING		3
#define UPDATE_DONE		4
#define UPDATE_SWITCHED		5	/* the new bank is the active one */
#define UPDATE_FAILED		6

/* the CP's own restart */
#define RESTART_NONE		2
#define RESTART_WAITING		3	/* until the target is off, or the deadline */
#define RESTART_NOW		4

int handlers_update_check_idle(void);
int handlers_get_restart_argument(void);
int handlers_get_update_phase(void);
int handlers_get_targets(void);
int handlers_hosts(void);
int handlers_rtc_error(int error);
int handlers_battery_error(int error);
int handle_tsmp_other(int handle, struct tsmp_message *message);
int handle_powerp_get_mode(int handle, struct powerp_request *request);
int handle_powerp_get_emulation(int handle, struct powerp_request *request);
int handle_powerp_get_measures(int handle, struct powerp_request *request);
void handlers_set_update_progress(int progress);
int handle_sdcmp_status_power(int handle, struct sdcmp_power_status *status);
int handle_dcmp_echo(int handle, struct dcmp_echo *echo);
int handle_tsmp_target_word(int handle, struct tsmp_word *word);
void handlers_set_restart_deadline(int seconds);
int handle_tsmp_target_get_state(int handle, struct tsmp_request *request);
int handlers_forward(int handle, struct protocol_header *packet, u_int32_t protocol,
    bool wait);
int handlers_save_settings_info(void);
void handlers_send_log(void);
void handlers_start(const unsigned int *nodes);
void handlers_term(void);
int handle_tsmp_notify_time(int handle, struct tsmp_words *time);
int handle_powerp_other(int handle, struct powerp_message *message);
int handle_cpup_other(int handle, struct cpup_message *message);
int handle_sdcmp_other(int handle, struct sdcmp_message *message);
int handle_sdcmp_control_result(int handle, void *message);
int handle_sdcmp_echo(int handle, struct sdcmp_echo *echo);
int handle_dcmp_other(int handle, struct dcmp_message *message);
int handle_dcmp_connect_stop(int handle, u_int32_t *protocol);
int handle_dcmp_connect_third(int handle, void *message);
int handle_stsmp_other(int handle, struct stsmp_message *message);
int handle_stsmp_target_status_set(int handle, struct stsmp_target_status *status);
int handlers_init(void);
int handle_cpup_get_serial_id(int handle, struct cpup_request *request);
int handle_cpup_inquire_version(int handle, struct cpup_request *request);
int handle_dcmp_connect_down(int handle, void *message);
int handle_logp(int handle, void *message);
int handle_cpup_get_rtc(int handle, struct cpup_word *request);
int handle_powerp_set_all_parameters(int handle, struct powerp_array *array);
int handle_powerp_set_mode(int handle, struct powerp_word *request);
int handle_powerp_set_emulation(int handle, struct powerp_word *request);
int handle_powerp_set_parameters(int handle, struct powerp_array *array);
int handle_powerp_get_measure_states(int handle, struct powerp_request *request);
int handle_cpup_set_rtc(int handle, struct cpup_set_rtc *request);
int handle_tsmp_cp_get_expiry(int handle, struct tsmp_request *request);
int handle_cpup_get_progress(int handle, struct cpup_word *request);
int handle_powerp_list_parameters(int handle, struct powerp_request *request);
int handle_dcmp_status_protocol(int handle, struct dcmp_protocol_status *status);
int handlers_start_target(int locked);
int handlers_get_restart_phase(int);
int handle_tsmp_event_log_get_time(int handle, struct tsmp_request *request);
int handlers_ask_target(int handle, u_int32_t control);
int handlers_power_off_target(void);
int handle_cpup_abort_update(int handle, struct cpup_word *request);
void handlers_transport_event(int handle, int event, int kind);
int handlers_put_tty(const void *bytes, size_t size);
int handle_cpup_trigger_update(int handle, struct cpup_word *request);
int handle_cpup_transfer_package(int handle, struct cpup_package *package);
int handle_powerp_get_parameters(int handle, struct powerp_array *array);
int handle_tsmp_target_activate(int handle, struct tsmp_sized *activation);
int handle_tsmp_target_activated(int handle, struct tsmp_words *answer);
int handle_cpup_enter_update(int handle, struct cpup_enter_update *request);
int handle_sdcmp_status_protocol(int handle, struct sdcmp_protocol_status *status);
void handlers_power_changed(unsigned int state, unsigned int before);
int handlers_stop_target(int locked, int how);
int handle_tsmp_target_control(int handle, struct tsmp_word *request);
int handle_dcmp_connect_pair(int handle, struct dcmp_pair *pair);
int handle_dcmp_status_power(int handle, struct dcmp_power_status *status);
int handlers_receive_all(int handle, u_int32_t protocol, int reserved,
    struct protocol_header *packet, void *body, size_t size);
int handle_ttyp(int handle, struct ttyp_message *message);
int handle_cpup_start_update(int handle, struct cpup_word *request);
int handle_cpup_exec_command(int handle, struct cpup_word *request);
int handle_dcmp_connect_start(int handle, u_int32_t *protocol);
int handlers_settings_error(int result);
int handle_tsmp_notify_info(int handle, struct tsmp_keys *keys);
int handlers_send_waiting(int handle, struct tsmp_setting_names *request, bool alternate);
int handlers_send_setting_keys(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t count, size_t size, const char *keys, bool alternate);
void handlers_put_cp_key(const char *name, u_int32_t *key, const void *bytes, size_t size)
    __attribute__((noinline));
void handlers_put_activation_key(void) __attribute__((noinline));
void handlers_put_serial_id(void) __attribute__((noinline));
void handlers_put_cpid(void) __attribute__((noinline));
int handle_tsmp_notify_sw_info(int handle, struct tsmp_keys *keys);
int handle_tsmp_cp_set_info(int handle, struct tsmp_sized *block);
int handle_tsmp_notify_list(int handle, struct tsmp_notify_list *list);
int handle_tsmp_setting_get_file(int handle, struct tsmp_request *request);
int handle_tsmp_cp_get_info(int handle, struct tsmp_names *names);
int handle_tsmp_cp_get_sw_info(int handle, struct tsmp_names *names);
int handle_tsmp_event_log_get(int handle, struct tsmp_event_log_request *request);
int handle_stsmp_boot_param_set(int handle, struct stsmp_parameters *parameters);
int handle_tsmp_event_log_get_list(int handle, struct tsmp_request *request);
int handle_tsmp_notify_ui_file(int handle, struct tsmp_chunk *chunk);
int handle_tsmp_notify_event_log(int handle, struct tsmp_chunk *chunk);
int handle_tsmp_notify_sync_registry(int handle, struct tsmp_word *sync);
int handle_tsmp_ui_file_result(int handle, struct tsmp_word *result);
int handle_tsmp_ui_file(int handle, struct tsmp_sized *file);
int handle_tsmp_notify_registry(int handle, struct tsmp_keys *keys);
int handle_tsmp_setting_set(int handle, struct tsmp_keys *keys);
int handlers_send_host_keys(int handle, struct tsmp_setting_names *request, bool alternate);
int handlers_send_keys(int handle, struct tsmp_setting_names *request, bool alternate);
void handlers_put_cp_keys(void);
int handle_tsmp_setting_names(int handle, struct tsmp_setting_names *request);
int handle_tsmp_setting_names_alternate(int handle, struct tsmp_setting_names *request);

#endif /* HANDLERS_H */
