/*
 * What dfcpm does with the messages of its protocols: the hosts' and the target's
 * connections, the target's power as the host asks for it, the CP's own update, its
 * clock, the battery it stands in for, and the settings it keeps or passes on.
 */

#include <sys/types.h>
#include <sys/time.h>

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "battery.h"
#include "bootparam.h"
#include "cpup.h"
#include "cpupdate.h"
#include "datetime.h"
#include "dcmp.h"
#include "deci_settings.h"
#include "event_log.h"
#include "handlers.h"
#include "log.h"
#include "logbuf.h"
#include "logp.h"
#include "power.h"
#include "powerp.h"
#include "protocol.h"
#include "route.h"
#include "rtc.h"
#include "sdcmp.h"
#include "sensor.h"
#include "settings_cache.h"
#include "store.h"
#include "stsmp.h"
#include "text.h"
#include "transport.h"
#include "tsmp.h"
#include "ttyp.h"

#define LOG_FILE_HANDLERS	0x1100

#define HANDLE_HOSTS		((int)0x80000000)	/* every host; a host's is negative */

/* the answers' errors */
#define ERROR_NO_MEMORY		1
#define ERROR_NOT_FOUND		2
#define ERROR_NO_NODE		4
#define ERROR_BUSY		4
#define ERROR_NOT_ALLOWED	5
#define ERROR_OUT_OF_RANGE	7
#define ERROR_BAD_REQUEST	8
#define ERROR_POWER_STATE	0x2007
#define ERROR_ACTIVATE_SIZE	0x2008
#define ERROR_NO_TARGET		0x2009
#define ERROR_NOT_READY		0x200f
#define ERROR_NOT_DEVELOPMENT	0x2010
#define ERROR_TARGET_DOWN	0x2011
#define ERROR_NO_EXPIRY		0x2012
#define ERROR_CONTROLS_LOCKED	0x2014
#define ERROR_UPDATE_PHASE	0x3001
#define ERROR_UPDATE_OVERFLOW	0x3002
#define ERROR_FAILED		0x3003

/* the versions told of the protocols and of the list of the power board's parameters */
#define PROTOCOL_VERSION_TOLD	0x01000004
#define PROTOCOL_SUBVERSION_TOLD 0x00020000
#define CPUP_VERSION_TOLD	0x01000700
#define POWERP_LIST_VERSION	0x01003000
#define LINK_VERSION_TOLD	0x01000500
#define LINK_SUBVERSION_TOLD	0x00020004
#define LINK_NODE		0xa000
#define LINK_PROTOCOL_FIRST	0x00000101	/* DCMP on the target's first link, */
#define LINK_PROTOCOL_SECOND	0x00000102	/* and on its second */
#define TARGET_POWER_NODE	0xa300
#define TSMP_VERSION_SYNC	0x02100000	/* from it on the target is always told */
#define SERIAL_ID_SIZE		0x80

/* what the host asks of the target's power, and the target is asked in turn */
#define CONTROL_POWER_OFF	0x00000000
#define CONTROL_POWER_ON	0x00000100
#define CONTROL_SUSPEND		0x00000200
#define CONTROL_UNSUPPORTED	0x00001000
#define CONTROL_REBOOT		0x00008000
#define CONTROL_CUT_POWER	0x00008001	/* off without asking the target */
#define CONTROL_CUT_REBOOT	0x00008002
#define CONTROL_BY_PIN		0x40000000	/* added: the start is by the pin */
#define CONTROL_RESET		0x80000000
#define CONTROL_ANY_STATE	0x80000000	/* added to the two reboots: on if it is off */
#define CONTROL_ASK_POWER_OFF	0x90000000
#define CONTROL_SHUT_DOWN	0xa0000000

/* how handlers_stop_target() stops it */
#define STOP_POWER		0
#define STOP_RESET		1
#define STOP_SHUT_DOWN		2

/* the power's status as DCMP tells it */
#define POWER_TOLD_ON		0x000	/* 1 added when it was suspended */
#define POWER_TOLD_STOPPING	0x080
#define POWER_TOLD_OFF		0x180
#define POWER_TOLD_SUSPENDED	0x181
#define POWER_TOLD_START_FAILED	0x300	/* 1 added for a resume */

/* DCMP's power status from the target: its kind and state as one number */
#define TARGET_READY		0x0001
#define TARGET_READY_AGAIN	0x0101
#define TARGET_NODE_UP_FIRST	0x0e01
#define TARGET_NODE_UP_SECOND	0x0f01
#define TARGET_POWERS_OFF	0x8000
#define TARGET_SUSPENDS		0x8100
#define TARGET_LINK_FIRST	0x8e00
#define TARGET_NODE_DOWN_FIRST	0x8e01
#define TARGET_LINK_SECOND	0x8f00
#define TARGET_NODE_DOWN_SECOND	0x8f01

/* CPUP_EXEC_COMMAND's commands */
#define COMMAND_LOCK_CONTROLS	0
#define COMMAND_UNLOCK_CONTROLS	1
#define COMMAND_RESTART		2
#define COMMAND_REBOOT_TARGET	3
#define COMMAND_RESTART_POWER_ON 4
#define COMMAND_OPTION_POWER_ON	5
#define COMMAND_OPTION_TARGET_OFF 6

#define BANK_INACTIVE		((int)0x80000000)
#define BOOTPARAM_DEVELOPMENT_MODE 159
#define BOOTPARAM_MEMORY_SIZE_SWITCH 128
#define TRANSPORT_KIND_UNCOUNTED 0x8000000
#define TTYP_TYPE_REPLAY	0x80
#define TTYP_CP_CHANNEL		0x81
#define WAITING_ROOM		0x10fdc
#define REJECTED_ROOM		0x10fe0
#define EVENT_LOGS_ROOM		0x800
#define EVENT_LOG_RECORD_MIN	0x40
#define CP_KEY_ROOM		0x400
#define TSMP_NAMES_BOOTPARAM	0xffff

#define RESTART_SECONDS		30
#define FORWARD_TRIES		100
#define TTY_CHUNK		0x100
#define TTY_LINE_ROOM		0x200

#define TTYP_CP_PROTOCOL	0x80030081	/* the CP's own output */
#define LOGP_HOST_PROTOCOL	0x80001101
#define TTYP_SECOND_PROTOCOL	0x90030000

/* the CP's own update */
#define UPDATE_NONE		0
#define UPDATE_TRANSFERRING	1
#define UPDATE_TRANSFERRED	2	/* the package is whole, and written to its file */
#define UPDATE_UPDATING		3
#define UPDATE_DONE		4
#define UPDATE_SWITCHED		5	/* the new bank is the active one */
#define UPDATE_FAILED		6

#define UPDATE_OPTION_POWER_ON	1	/* the target is started when the CP is up again */
#define UPDATE_OPTION_TARGET_OFF 2	/* the target is asked to turn off first */

#define UPDATE_PACKAGE		"/tmp/cpupdate.bin"
#define UPDATE_KEY		"/confidential/cpupdate_key.pub"
#define UPDATE_WORK		"/tmp"

/* the CP's own restart */
#define RESTART_NONE		2
#define RESTART_WAITING		3	/* until the target is off, or the deadline */
#define RESTART_NOW		4

#define NODES_MAX		0x100
#define LOG_ENTRIES		16
#define LIST_ROOM		0x10fd8
#define LIST_NAME_MAX		0x100
#define BATTERY_MODE_MAX	4
#define BATTERY_MINUTES_UNKNOWN	0xffff

/* main's, until main is written */
int main_target_down(void);
int main_get_log_via_nttyp(void);
int main_is_development_mode(void);
const void *main_get_cpid(void);
const void *main_get_serial_id(void);
const void *main_get_activation_key(void);
int main_save_settings_info(void);
int main_get_expiry(int *remain, int *base);
int main_set_expiry(int seconds);
int main_save_rtc_difference(void);
void main_set_activation_key(const u_int32_t *key);
int main_put_tty_line(const char *line);
void main_copy_bootparam(void *bytes);
int main_set_auto_power_on(int on);
void main_before_restart(void);
int main_set_settings_dirty(int dirty);
int main_save_settings(void);
int main_enable_settings_save(void);
int main_save_event_log(const char *name, const void *bytes, size_t size);
int main_load_event_log(const char *name, void **bytes, size_t *size);
int main_load_event_log_default(void **bytes, size_t *size, u_int32_t *more);

struct handler {
	unsigned int type;
	unsigned int code;
	protocol_handler_t handler;
};

struct code_handler {
	unsigned int code;
	protocol_handler_t handler;
};

/* a measure of the power board, and whether what it is rated at is known */
struct measure_state {
	u_int16_t reading;
	u_int16_t rated_known;
	float rated;
};

/* a parameter of the power board in the list: its name, then these */
struct list_entry {
	size_t size;
	size_t name_size;
	char name[0];
};

struct list_entry_tail {
	int unit;
	float scale;
};

struct parameter_pair {
	u_int32_t parameter;
	u_int32_t value;
};

static int node_max = 1;
static volatile char tty_to_hosts = 1;
static int update_progress = 1;
static int update_context = -1;
static int update_handle = -1;
static u_int32_t update_requester = 0xffffffff;
static int expiry_remain = -1;
static int expiry_base = -1;

static char target_word;
static int restart_phase;
static int restart_argument;
static char log_to_hosts;
static volatile int hosts;	/* how many are connected */
static volatile int targets;		/* how many of the target's links are */
static int target_nodes;
static char controls_locked;
static char restart_wanted;	/* the target is started again once it is off */
static char start_by_pin;
static char target_told_power;
static char target_connecting;
static int update_phase;
static void *update_package;
static size_t update_package_size;
static u_int32_t update_options;
static pthread_mutex_t update_mutex;
static time_t restart_deadline;
static struct logbuf_entry log_entries[LOG_ENTRIES];
static char *ui_file;			/* the setting UI file as the target sends it */
static size_t ui_file_size;
static u_int32_t *event_log;		/* an event log as the target sends it */
static size_t event_log_size;
static char registry_loading;

/* where an answer goes: a host's has no node */
static inline int
answer_node(int handle)
{
	return handle < 0 ? 0 : NODE_TARGET;
}

static inline int
cp_node(void)
{
	return route_address == NODE_CP ? 0 : NODE_CP;
}

/* the protocols the CP itself takes from the hosts are told to one, or to all */
static inline void
tell_protocols(int handle)
{
	dcmp_send_protocol_status(handle, TTYP_CP_PROTOCOL, PROTOCOL_VERSION_TOLD,
	    PROTOCOL_SUBVERSION_TOLD, NODE_CP, 1);
	if (main_get_log_via_nttyp()) {
		dcmp_send_protocol_status(handle, LOGP_HOST_PROTOCOL, PROTOCOL_VERSION_TOLD,
		    PROTOCOL_SUBVERSION_TOLD, NODE_CP, 1);
	}
}

/* the target's nodes of DCMP are told that the hosts are gone */
static inline void
tell_hosts_down(int handle)
{
	unsigned int index;
	int *nodes;
	int count;

	if (node_max * sizeof(nodes[0]) == 0)
		return;
	count = node_max;
	nodes = (int *)malloc(node_max * sizeof(nodes[0]));
	if (nodes == NULL)
		return;
	if (route_nodes(handle, DCMP_PROTOCOL, &count, nodes) == 0) {
		for (index = 0; index < (unsigned int)count; index++) {
			dcmp_send(nodes[index], NODE_TARGET, DCMP_CONNECT, DCMP_CONNECT_DOWN,
			    NULL, 0);
		}
	}
	free(nodes);
}

/* the CP restarts once the target is off, or at once */
static inline void
restart_begin(int control)
{
	struct timeval now;

	if (!(update_options & UPDATE_OPTION_TARGET_OFF) ||
	    handlers_ask_target(HANDLE_HOSTS, control) != 0) {
		restart_phase = RESTART_NOW;
	} else {
		now.tv_sec = 0;
		now.tv_usec = 0;
		gettimeofday(&now, NULL);
		restart_deadline = now.tv_sec + RESTART_SECONDS;
		restart_phase = RESTART_WAITING;
	}
}

int
handlers_update_check_idle(void)
{
	if (update_context == -1)
		return 0;
	return -1;
}

int
handlers_get_restart_argument(void)
{
	return restart_argument;
}

int
handlers_get_update_phase(void)
{
	return update_phase;
}

int
handlers_get_targets(void)
{
	int count = 0;

	if (targets > 0)
		count = targets;
	return count;
}

int
handlers_hosts(void)
{
	return HANDLE_HOSTS;
}

int
handlers_rtc_error(int error)
{
	int answer = 0;

	if (error != -3 && error != 0)
		answer = ERROR_FAILED;
	return answer;
}

int
handlers_battery_error(int error)
{
	int answer;

	switch (error) {
	case BATTERY_OK:
		answer = 0;
		break;
	case BATTERY_READ_ONLY:
		answer = ERROR_NOT_ALLOWED;
		break;
	case BATTERY_BAD_REGISTER:
		answer = ERROR_NOT_FOUND;
		break;
	case BATTERY_OUT_OF_RANGE:
		answer = ERROR_OUT_OF_RANGE;
		break;
	case BATTERY_LOCKED:
		answer = POWERP_ERROR_LOCKED;
		break;
	default:
		answer = ERROR_BAD_REQUEST;
		break;
	}
	return answer;
}

int
handle_tsmp_other(int handle, struct tsmp_message *message)
{
	return PROTOCOL_PASSED;
}

int
handle_powerp_get_mode(int handle, struct powerp_request *request)
{
	powerp_send_words(handle, 0, 0, battery_get_mode(), POWERP_GET_MODE + POWERP_ANSWER,
	    request->id[0], request->id[1]);
	return 0;
}

int
handle_powerp_get_emulation(int handle, struct powerp_request *request)
{
	powerp_send_words(handle, 0, 0, battery_is_held(),
	    POWERP_GET_EMULATION + POWERP_ANSWER, request->id[0], request->id[1]);
	return 0;
}

int
handle_powerp_get_measures(int handle, struct powerp_request *request)
{

	if (main_target_down()) {
		powerp_send_measures(handle, request->id[0], request->id[1],
		    POWERP_ERROR_BUSY, NULL, 0);
	} else if (sensor_is_present()) {
		u_int16_t readings[SENSOR_CHANNELS] = { 0 };

		power_get_readings(readings, SENSOR_CHANNELS);
		powerp_send_measures(handle, request->id[0], request->id[1], 0, readings,
		    SENSOR_CHANNELS);
	} else {
		powerp_send_measures(handle, request->id[0], request->id[1],
		    POWERP_ERROR_NOT_READY, NULL, 0);
	}
	return 0;
}

/* how far the update is, from what watches it; none left (sic: or less) ends it */
void
handlers_set_update_progress(int progress)
{
	pthread_mutex_lock(&update_mutex);
	update_progress = progress;
	if (progress <= 0)
		update_phase = UPDATE_DONE;
	pthread_mutex_unlock(&update_mutex);
}

int
handle_sdcmp_status_power(int handle, struct sdcmp_power_status *status)
{
	if (status->kind == 0x0f && status->state == 1)
		sdcmp_send(handle, NODE_TARGET, SDCMP_CONNECT, SDCMP_CONNECT_UP, NULL, 0);
	return 0;
}

int
handle_dcmp_echo(int handle, struct dcmp_echo *echo)
{
	dcmp_send_echo(handle, echo->id, echo->sequence, echo->bytes, echo->size, true);
	return 0;
}

int
handle_tsmp_target_word(int handle, struct tsmp_word *word)
{
	if (word->word < 2)
		target_word = word->word;
	tsmp_send_word(handle, 0, 0, TSMP_TARGET, TSMP_TARGET_WORD_RESULT, word->id[0],
	    word->id[1]);
	return 0;
}

/* the CP waits no longer than this for the target to go off before it restarts */
void
handlers_set_restart_deadline(int seconds)
{
	struct timeval now = { 0, 0 };

	gettimeofday(&now, NULL);
	restart_deadline = seconds + now.tv_sec;
}

int
handle_tsmp_target_get_state(int handle, struct tsmp_request *request)
{
	int state = 1;

	if (!main_target_down())
		state = power_get_status();
	tsmp_send_words(handle, 0, 0, state, TSMP_TARGET, TSMP_TARGET_STATE, request->id[0],
	    request->id[1]);
	return 0;
}

int
handlers_forward(int handle, struct protocol_header *packet, u_int32_t protocol, bool wait)
{
	if (handle < 0)
		handle = HANDLE_HOSTS;
	return protocol_forward(handle, packet, protocol, wait);
}

int
handlers_save_settings_info(void)
{
	return main_save_settings_info();
}

/* the log's lines go to the hosts that asked for them */
void
handlers_send_log(void)
{
	int count;

	if (!log_to_hosts || !main_get_log_via_nttyp())
		return;
	while ((count = logbuf_get(log_entries, LOG_ENTRIES)) != 0) {
		logp_send(HANDLE_HOSTS, 0, 1, log_entries, count * sizeof(log_entries[0]), 0, 0,
		    0, 0, 0);
	}
}

void
handlers_start(const unsigned int *nodes)
{
	if (*nodes <= NODES_MAX)
		node_max = *nodes;
	handlers_put_cp_keys();
	restart_phase = RESTART_NONE;
}

void
handlers_term(void)
{
	store_term();
	deci_settings_term();
	settings_cache_destroy(0);
	settings_cache_term();
	event_log_term();
	logp_term();
	ttyp_term();
	powerp_term();
	cpup_term();
	pthread_mutex_destroy(&update_mutex);
	stsmp_term();
	tsmp_term();
	sdcmp_term();
	dcmp_term();
}

int
handle_tsmp_notify_time(int handle, struct tsmp_words *time)
{
	event_log_set_time(time->first, time->second);
	return 0;
}

int
handle_powerp_other(int handle, struct powerp_message *message)
{
	return PROTOCOL_PASSED;
}

int
handle_cpup_other(int handle, struct cpup_message *message)
{
	return PROTOCOL_PASSED;
}

int
handle_sdcmp_other(int handle, struct sdcmp_message *message)
{
	return PROTOCOL_PASSED;
}

int
handle_sdcmp_control_result(int handle, void *message)
{
	return 0;
}

int
handle_sdcmp_echo(int handle, struct sdcmp_echo *echo)
{
	return 0;
}

int
handle_dcmp_other(int handle, struct dcmp_message *message)
{
	return PROTOCOL_PASSED;
}

/* a host wants a protocol's packets no more */
int
handle_dcmp_connect_stop(int handle, u_int32_t *protocol)
{
	if (*protocol == TTYP_CP_PROTOCOL) {
		tty_to_hosts = 0;
		return 0;
	}
	if (*protocol == LOGP_HOST_PROTOCOL) {
		log_to_hosts = 0;
		return 0;
	}
	return PROTOCOL_PASSED;
}

int
handle_dcmp_connect_third(int handle, void *message)
{
	return target_connecting ^ 1;
}

int
handle_stsmp_other(int handle, struct stsmp_message *message)
{
	return PROTOCOL_PASSED;
}

int
handle_stsmp_target_status_set(int handle, struct stsmp_target_status *status)
{
	char text[LOG_LINE_SIZE];

	if (status->status == 0)
		log_code(text, LOG_FILE_HANDLERS, 1861);
	return 0;
}

static const struct handler dcmp_handlers[] = {
	{ DCMP_STATUS, DCMP_STATUS_PROTOCOL, (protocol_handler_t)handle_dcmp_status_protocol },
	{ DCMP_STATUS, DCMP_STATUS_POWER, (protocol_handler_t)handle_dcmp_status_power },
	{ DCMP_ECHO, DCMP_ECHO_TARGET, (protocol_handler_t)handle_dcmp_echo },
	{ DCMP_CONNECT, DCMP_CONNECT_DOWN, (protocol_handler_t)handle_dcmp_connect_down },
	{ DCMP_CONNECT, 3, (protocol_handler_t)handle_dcmp_connect_third },
	{ DCMP_CONNECT, DCMP_CONNECT_START, (protocol_handler_t)handle_dcmp_connect_start },
	{ DCMP_CONNECT, DCMP_CONNECT_STOP, (protocol_handler_t)handle_dcmp_connect_stop },
	{ DCMP_CONNECT, DCMP_CONNECT_PAIR, (protocol_handler_t)handle_dcmp_connect_pair },
	{ DCMP_TYPES, DCMP_CODES, NULL }
};

static const struct handler sdcmp_handlers[] = {
	{ SDCMP_STATUS, SDCMP_STATUS_PROTOCOL,
	    (protocol_handler_t)handle_sdcmp_status_protocol },
	{ SDCMP_STATUS, SDCMP_STATUS_POWER, (protocol_handler_t)handle_sdcmp_status_power },
	{ SDCMP_ECHO, SDCMP_ECHO_HOST, (protocol_handler_t)handle_sdcmp_echo },
	{ SDCMP_CONTROL, SDCMP_CONTROL_RESULT,
	    (protocol_handler_t)handle_sdcmp_control_result },
	{ SDCMP_TYPES, SDCMP_CODES, NULL }
};

static const struct handler tsmp_handlers[] = {
	{ TSMP_CP, TSMP_CP_GET_INFO, (protocol_handler_t)handle_tsmp_cp_get_info },
	{ TSMP_CP, TSMP_CP_SET_INFO, (protocol_handler_t)handle_tsmp_cp_set_info },
	{ TSMP_CP, TSMP_CP_GET_SW_INFO, (protocol_handler_t)handle_tsmp_cp_get_sw_info },
	{ TSMP_TARGET, TSMP_TARGET_GET_STATE,
	    (protocol_handler_t)handle_tsmp_target_get_state },
	{ TSMP_TARGET, TSMP_TARGET_CONTROL, (protocol_handler_t)handle_tsmp_target_control },
	{ TSMP_SETTING, TSMP_SETTING_NAMES, (protocol_handler_t)handle_tsmp_setting_names },
	{ TSMP_SETTING, TSMP_SETTING_NAMES + TSMP_SETTING_ALTERNATE,
	    (protocol_handler_t)handle_tsmp_setting_names_alternate },
	{ TSMP_SETTING, TSMP_SETTING_SET, (protocol_handler_t)handle_tsmp_setting_set },
	{ TSMP_SETTING, TSMP_SETTING_UI_FILE, (protocol_handler_t)handle_tsmp_ui_file },
	{ TSMP_SETTING, TSMP_SETTING_UI_FILE_RESULT,
	    (protocol_handler_t)handle_tsmp_ui_file_result },
	{ TSMP_SETTING, TSMP_SETTING_GET_FILE,
	    (protocol_handler_t)handle_tsmp_setting_get_file },
	{ TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY, (protocol_handler_t)handle_tsmp_notify_registry },
	{ TSMP_NOTIFY, TSMP_NOTIFY_INFO, (protocol_handler_t)handle_tsmp_notify_info },
	{ TSMP_NOTIFY, TSMP_NOTIFY_SW_INFO, (protocol_handler_t)handle_tsmp_notify_sw_info },
	{ TSMP_NOTIFY, TSMP_NOTIFY_SYNC_REGISTRY,
	    (protocol_handler_t)handle_tsmp_notify_sync_registry },
	{ TSMP_NOTIFY, TSMP_NOTIFY_UI_FILE, (protocol_handler_t)handle_tsmp_notify_ui_file },
	{ TSMP_CP, TSMP_CP_GET_EXPIRY, (protocol_handler_t)handle_tsmp_cp_get_expiry },
	{ TSMP_TARGET, TSMP_TARGET_ACTIVATE, (protocol_handler_t)handle_tsmp_target_activate },
	{ TSMP_TARGET, TSMP_TARGET_ACTIVATED,
	    (protocol_handler_t)handle_tsmp_target_activated },
	{ TSMP_NOTIFY, TSMP_NOTIFY_TIME, (protocol_handler_t)handle_tsmp_notify_time },
	{ TSMP_NOTIFY, TSMP_NOTIFY_EVENT_LOG,
	    (protocol_handler_t)handle_tsmp_notify_event_log },
	{ TSMP_NOTIFY, TSMP_NOTIFY_LIST, (protocol_handler_t)handle_tsmp_notify_list },
	{ TSMP_EVENT_LOG, TSMP_EVENT_LOG_GET_LIST,
	    (protocol_handler_t)handle_tsmp_event_log_get_list },
	{ TSMP_EVENT_LOG, TSMP_EVENT_LOG_GET, (protocol_handler_t)handle_tsmp_event_log_get },
	{ TSMP_EVENT_LOG, TSMP_EVENT_LOG_GET_TIME,
	    (protocol_handler_t)handle_tsmp_event_log_get_time },
	{ TSMP_TYPES, TSMP_CODES, NULL }
};

static const struct handler stsmp_handlers[] = {
	{ STSMP_BOOT_PARAM, STSMP_BOOT_PARAM_SET,
	    (protocol_handler_t)handle_stsmp_boot_param_set },
	{ STSMP_TARGET_STATUS, STSMP_TARGET_STATUS_SET,
	    (protocol_handler_t)handle_stsmp_target_status_set },
	{ STSMP_TYPES, STSMP_CODES, NULL }
};

static const struct code_handler cpup_handlers[] = {
	{ CPUP_INQUIRE_VERSION, (protocol_handler_t)handle_cpup_inquire_version },
	{ CPUP_ENTER_UPDATE, (protocol_handler_t)handle_cpup_enter_update },
	{ CPUP_ABORT_UPDATE, (protocol_handler_t)handle_cpup_abort_update },
	{ CPUP_TRANSFER_PACKAGE, (protocol_handler_t)handle_cpup_transfer_package },
	{ CPUP_TRIGGER_UPDATE, (protocol_handler_t)handle_cpup_trigger_update },
	{ CPUP_GET_PROGRESS, (protocol_handler_t)handle_cpup_get_progress },
	{ CPUP_START_UPDATE, (protocol_handler_t)handle_cpup_start_update },
	{ CPUP_EXEC_COMMAND, (protocol_handler_t)handle_cpup_exec_command },
	{ CPUP_GET_RTC, (protocol_handler_t)handle_cpup_get_rtc },
	{ CPUP_SET_RTC, (protocol_handler_t)handle_cpup_set_rtc },
	{ CPUP_GET_SERIAL_ID, (protocol_handler_t)handle_cpup_get_serial_id },
	{ CPUP_CODES, NULL }
};

static const struct code_handler powerp_handlers[] = {
	{ POWERP_LIST_PARAMETERS, (protocol_handler_t)handle_powerp_list_parameters },
	{ POWERP_GET_MEASURES, (protocol_handler_t)handle_powerp_get_measures },
	{ POWERP_GET_MEASURE_STATES, (protocol_handler_t)handle_powerp_get_measure_states },
	{ POWERP_GET_PARAMETERS, (protocol_handler_t)handle_powerp_get_parameters },
	{ POWERP_SET_PARAMETERS, (protocol_handler_t)handle_powerp_set_parameters },
	{ POWERP_SET_EMULATION, (protocol_handler_t)handle_powerp_set_emulation },
	{ POWERP_GET_EMULATION, (protocol_handler_t)handle_powerp_get_emulation },
	{ POWERP_SET_MODE, (protocol_handler_t)handle_powerp_set_mode },
	{ POWERP_GET_MODE, (protocol_handler_t)handle_powerp_get_mode },
	{ POWERP_SET_ALL_PARAMETERS, (protocol_handler_t)handle_powerp_set_all_parameters },
	{ CPUP_CODES, NULL }	/* sic: not POWERP_CODES */
};

int
handlers_init(void)
{
	const struct code_handler *code_entry;
	const struct handler *entry;

	dcmp_init();
	for (entry = dcmp_handlers; entry->handler != NULL; entry++)
		dcmp_set_handler(entry->type, entry->code, entry->handler);
	dcmp_set_handler(DCMP_TYPES, DCMP_ANY, (protocol_handler_t)handle_dcmp_other);
	sdcmp_init();
	for (entry = sdcmp_handlers; entry->handler != NULL; entry++)
		sdcmp_set_handler(entry->type, entry->code, entry->handler);
	sdcmp_set_handler(SDCMP_TYPES, SDCMP_ANY, (protocol_handler_t)handle_sdcmp_other);
	tsmp_init();
	for (entry = tsmp_handlers; entry->handler != NULL; entry++)
		tsmp_set_handler(entry->type, entry->code, entry->handler);
	tsmp_set_handler(TSMP_TYPES, TSMP_ANY, (protocol_handler_t)handle_tsmp_other);
	stsmp_init();
	for (entry = stsmp_handlers; entry->handler != NULL; entry++)
		stsmp_set_handler(entry->type, entry->code, entry->handler);
	stsmp_set_handler(STSMP_TYPES, STSMP_ANY, (protocol_handler_t)handle_stsmp_other);
	pthread_mutex_init(&update_mutex, NULL);
	cpup_init();
	for (code_entry = cpup_handlers; code_entry->handler != NULL; code_entry++)
		cpup_set_handler(code_entry->code, code_entry->handler);
	cpup_set_handler(CPUP_ANY, (protocol_handler_t)handle_cpup_other);
	powerp_init();
	for (code_entry = powerp_handlers; code_entry->handler != NULL; code_entry++)
		powerp_set_handler(code_entry->code, code_entry->handler);
	powerp_set_handler(POWERP_ANY, (protocol_handler_t)handle_powerp_other);
	ttyp_init();
	ttyp_set_handler((protocol_handler_t)handle_ttyp);
	logp_init();
	logp_set_handler((protocol_handler_t)handle_logp);
	protocol_set_receive_all(handlers_receive_all);
	event_log_init();
	settings_cache_init(event_log_filter);
	settings_cache_create(0);
	deci_settings_init(1);
	main_get_expiry(&expiry_remain, &expiry_base);
	if (main_get_log_via_nttyp()) {
		dcmp_send_protocol_status(HANDLE_HOSTS, LOGP_HOST_PROTOCOL,
		    PROTOCOL_VERSION_TOLD, PROTOCOL_SUBVERSION_TOLD, NODE_CP, 1);
	}
	store_init();
	store_add_protocol(TTYP_PROTOCOL);
	store_add_protocol(TTYP_SECOND_PROTOCOL);
	return 0;
}

int
handle_cpup_get_serial_id(int handle, struct cpup_request *request)
{
	if (handle >= 0) {
		cpup_send_serial_id(handle, request->id[0], request->id[1], SERIAL_ID_SIZE,
		    main_get_serial_id());
	}
	return 0;
}

int
handle_cpup_inquire_version(int handle, struct cpup_request *request)
{
	int recovery_firmware_version = 0;
	int firmware_version = 0;
	int board_id = 0;
	int version = 0;
	int active_bank;
	int boot_bank;

	if (cpupdate_get_versions(&version, &board_id, &firmware_version,
	    &recovery_firmware_version, handle >= 0) != 0 ||
	    (active_bank = 0, boot_bank = 0,
	    cpupdate_get_banks(&boot_bank, &active_bank) != 0)) {
		cpup_send_version(handle, request->id[0], request->id[1], ERROR_FAILED, 0, 0, 0,
		    0, 0);
	} else {
		cpup_send_version(handle, request->id[0], request->id[1], 0, CPUP_VERSION_TOLD,
		    firmware_version, board_id, recovery_firmware_version, boot_bank == 2);
	}
	return 0;
}

int
handle_dcmp_connect_down(int handle, void *message)
{
	return target_connecting ^ 1;
}

int
handle_logp(int handle, void *message)
{
	if (main_get_log_via_nttyp())
		route_dump();
	return 0;
}

int
handle_cpup_get_rtc(int handle, struct cpup_word *request)
{
	unsigned int seconds;
	int error;

	if (handle < 0) {
		cpup_send_rtc(handle, request->id[0], request->id[1], ERROR_NOT_ALLOWED, 0, 0);
		return 0;
	}
	seconds = 0;
	if (request->word & CPUP_RTC_PHYSICAL)
		error = rtc_get_seconds(&seconds);
	else
		error = rtc_get_time(&seconds);
	cpup_send_rtc(handle, request->id[0], request->id[1], handlers_rtc_error(error),
	    seconds, 0);
	return 0;
}

/* pairs of a parameter and its value given to the battery, all or none */
static inline int
set_parameters(struct powerp_array *array, int privileged, bool *apply)
{
	struct parameter_pair *pairs;
	unsigned int index;
	int error;

	for (index = 0; index < array->count; index++) {
		pairs = (struct parameter_pair *)array->entries;
		error = battery_set_register(pairs[index].parameter, pairs[index].value,
		    privileged);
		if (error != 0) {
			*apply = false;
			return handlers_battery_error(error);
		}
	}
	*apply = true;
	return 0;
}

int
handle_powerp_set_all_parameters(int handle, struct powerp_array *array)
{
	bool apply;
	int error;

	battery_begin();
	error = set_parameters(array, 1, &apply);
	battery_end(apply);
	powerp_send_word(handle, 0, error, POWERP_SET_ALL_PARAMETERS + POWERP_ANSWER,
	    array->id[0], array->id[1]);
	return 0;
}

int
handle_powerp_set_mode(int handle, struct powerp_word *request)
{
	int error;

	if (request->word > BATTERY_MODE_MAX)
		error = ERROR_OUT_OF_RANGE;
	else
		error = handlers_battery_error(battery_set_mode(request->word));
	powerp_send_word(handle, 0, error, POWERP_SET_MODE + POWERP_ANSWER, request->id[0],
	    request->id[1]);
	return 0;
}

int
handle_powerp_set_emulation(int handle, struct powerp_word *request)
{
	int error;

	if (request->word > 1)
		error = ERROR_OUT_OF_RANGE;
	else
		error = handlers_battery_error(battery_set_held(request->word == 1));
	powerp_send_word(handle, 0, error, POWERP_SET_EMULATION + POWERP_ANSWER,
	    request->id[0], request->id[1]);
	return 0;
}

int
handle_powerp_set_parameters(int handle, struct powerp_array *array)
{
	bool apply;
	int error;

	battery_begin();
	error = set_parameters(array, 0, &apply);
	battery_end(apply);
	powerp_send_word(handle, 0, error, POWERP_SET_PARAMETERS + POWERP_ANSWER,
	    array->id[0], array->id[1]);
	return 0;
}

int
handle_powerp_get_measure_states(int handle, struct powerp_request *request)
{
	struct measure_state states[SENSOR_CHANNELS];
	float rated[SENSOR_CHANNELS];
	int index;

	if (main_target_down()) {
		powerp_send_measure_states(handle, request->id[0], request->id[1],
		    POWERP_ERROR_BUSY, NULL, 0);
	} else if (sensor_is_present()) {
		u_int16_t readings[SENSOR_CHANNELS] = { 0 };

		power_get_readings(readings, SENSOR_CHANNELS);
		memset(rated, 0, sizeof(readings));	/* sic: the half of it */
		if (power_get_rated(rated, SENSOR_CHANNELS) != 0) {
			for (index = 0; index < SENSOR_CHANNELS; index++) {
				states[index].reading = readings[index];
				states[index].rated_known = 0;
				states[index].rated = 0;
			}
		} else {
			for (index = 0; index < SENSOR_CHANNELS; index++) {
				states[index].reading = readings[index];
				states[index].rated_known = 1;
				states[index].rated = rated[index];
			}
		}
		powerp_send_measure_states(handle, request->id[0], request->id[1], 0, states,
		    SENSOR_CHANNELS);
	} else {
		powerp_send_measure_states(handle, request->id[0], request->id[1],
		    POWERP_ERROR_NOT_READY, NULL, 0);
	}
	return 0;
}

int
handle_cpup_set_rtc(int handle, struct cpup_set_rtc *request)
{
	int error = 0;
	int result;

	if (handle < 0) {
		cpup_send_word(handle, NODE_CP, ERROR_NOT_ALLOWED, CPUP_SET_RTC + CPUP_ANSWER,
		    request->id[0], request->id[1]);
		return 0;
	}
	if (request->rtc != 0) {
		if (request->flags & CPUP_RTC_PHYSICAL) {
			result = rtc_set_seconds(request->rtc);
			if (result == 0)
				rtc_set_difference(0, 0);
		} else {
			result = rtc_set_difference_from(request->rtc);
		}
		if (result == 0) {
			rtc_set_system_time(request->rtc);
			main_save_rtc_difference();
		} else if (result != -3) {
			error = ERROR_FAILED;
		}
	}
	if (request->flags & CPUP_RTC_KEY) {
		main_set_activation_key(request->key);
		handlers_put_activation_key();
	}
	cpup_send_word(handle, NODE_CP, error, CPUP_SET_RTC + CPUP_ANSWER, request->id[0],
	    request->id[1]);
	return 0;
}

/* the seconds left of the kit's activation */
int
handle_tsmp_cp_get_expiry(int handle, struct tsmp_request *request)
{
	int error = ERROR_NO_EXPIRY;
	unsigned int left = 0;

	if (expiry_remain != -1) {
		unsigned int now = 0;
		unsigned int elapsed;

		datetime_now(&now);
		elapsed = now - expiry_base;
		left = 0;
		if (elapsed < (unsigned int)expiry_remain)
			left = expiry_remain - elapsed;
		error = 0;
	}
	tsmp_send_words(handle, 0, error, left, TSMP_CP, TSMP_CP_EXPIRY, request->id[0],
	    request->id[1]);
	return 0;
}

/* whether a request about the update comes from who entered it */
static inline bool
update_is_of(int handle, u_int32_t context, u_int32_t id)
{
	return context == (u_int32_t)update_context && id == update_requester &&
	    handle == update_handle;
}

int
handle_cpup_get_progress(int handle, struct cpup_word *request)
{
	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_NONE && update_phase != UPDATE_UPDATING &&
	    update_phase != UPDATE_DONE) {
		cpup_send_progress(handle, request->id[0], request->id[1], ERROR_UPDATE_PHASE,
		    1, 0, 0);
	} else if (!update_is_of(handle, request->word, request->id[0])) {
		cpup_send_progress(handle, request->id[0], request->id[1], ERROR_NOT_FOUND, 1,
		    0, 0);
	} else {
		if (update_progress == 0)
			update_phase = UPDATE_DONE;
		else if (update_progress < 0)
			update_phase = UPDATE_FAILED;
		cpup_send_progress(handle, request->id[0], request->id[1], 0, update_progress,
		    0, 0);
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

/* a parameter put in the list: the bytes it takes, 0 when it has no room */
static inline size_t
list_entry_put(struct list_entry *entry, char *end, const char *name, int unit, float scale)
{
	struct list_entry_tail *tail;
	size_t name_size;
	size_t padded;
	size_t size;

	if (name != NULL && name[0] != '\0') {
		size_t length = 0;

		do {
			length++;
		} while (name[length] != '\0' && length < LIST_NAME_MAX);
		padded = (length + 4) & ~3;
		name_size = length + 1;
	} else {
		padded = 4;
		name_size = 1;
	}
	size = padded + sizeof(*entry) + sizeof(*tail);
	if (end < (char *)entry + size)
		return 0;
	memset(entry, 0, size);
	entry->size = size;
	entry->name_size = name_size;
	tail = (struct list_entry_tail *)&entry->name[padded];
	tail->scale = scale;
	tail->unit = unit;
	if (name != NULL)
		memcpy(entry->name, name, name_size);
	return size;
}

int
handle_powerp_list_parameters(int handle, struct powerp_request *request)
{
	struct list_entry *entries;
	struct list_entry *entry;
	const char *name;
	unsigned int channel;
	float scale;
	size_t size;
	int unit;

	if (main_target_down()) {
		powerp_send_list(handle, request->id[0], request->id[1], POWERP_ERROR_BUSY,
		    POWERP_LIST_VERSION, 0, NULL, 0);
		return 0;
	}
	if (!sensor_is_present()) {
		powerp_send_list(handle, request->id[0], request->id[1],
		    POWERP_ERROR_NOT_READY, POWERP_LIST_VERSION, 0, NULL, 0);
		return 0;
	}
	entries = (struct list_entry *)malloc(LIST_ROOM);
	if (entries == NULL) {
		powerp_send_list(handle, request->id[0], request->id[1],
		    POWERP_ERROR_NOT_READY, POWERP_LIST_VERSION, 0, NULL, 0);
		return 0;
	}
	entry = entries;
	channel = 0;
	name = NULL;
	unit = 0;
	scale = 0;
	for (;;) {
		sensor_get_channel(channel, &name, &unit, &scale);
		size = list_entry_put(entry, (char *)entries + LIST_ROOM, name, unit, scale);
		if (size == 0)
			break;
		channel++;
		entry = (struct list_entry *)((char *)entry + size);
		if (channel == SENSOR_CHANNELS) {
			powerp_send_list(handle, request->id[0], request->id[1], 0,
			    POWERP_LIST_VERSION, SENSOR_CHANNELS, entries,
			    (char *)entry - (char *)entries);
			free(entries);
			return 0;
		}
	}
	free(entries);
	powerp_send_list(handle, request->id[0], request->id[1], ERROR_NO_MEMORY,
	    POWERP_LIST_VERSION, 0, NULL, 0);
	return 0;
}

/* a host or the target tells of a protocol it takes, or takes no more */
int
handle_dcmp_status_protocol(int handle, struct dcmp_protocol_status *status)
{
	char text[LOG_LINE_SIZE];
	int waiting;
	int unready;

	if (status->protocol == TTYP_CP_PROTOCOL)
		return 0;
	if (!(status->status & 1)) {
		route_unregister_protocol(handle, status->protocol, -1);
		return PROTOCOL_PASSED;
	}
	route_register_protocol(handle, status->protocol, status->version, status->subversion,
	    status->node, HANDLE_HOSTS, NULL);
	if (status->protocol != TSMP_PROTOCOL)
		return PROTOCOL_PASSED;
	if (status->version < TSMP_VERSION_SYNC) {
		if (settings_cache_is_unready(0)) {
			log_code(text, LOG_FILE_HANDLERS, 1934);
			tsmp_send_word(handle, NODE_TARGET, 0xffffffff, TSMP_NOTIFY,
			    TSMP_NOTIFY_SYNC, 0, 0);
		}
	} else {
		log_code(text, LOG_FILE_HANDLERS, 1925);
		unready = settings_cache_is_unready(0);
		if (unready)
			unready = -1;
		tsmp_send_word(handle, NODE_TARGET, unready, TSMP_NOTIFY, TSMP_NOTIFY_SYNC, 0,
		    0);
	}
	waiting = 0;
	settings_cache_put(0, 7, 0, NULL, &waiting);
	if (waiting != 0) {
		settings_cache_set_syncing(0, 1);
		tsmp_send_word(handle, NODE_TARGET, waiting, TSMP_NOTIFY, TSMP_NOTIFY_RECEIVED,
		    0, 0);
	}
	return PROTOCOL_PASSED;
}

/* the target started as a host asked; `locked': under the power's own lock */
int
handlers_start_target(int locked)
{
	char text[LOG_LINE_SIZE];
	int error;
	int status;

	if (locked)
		power_lock();
	status = power_get_status();
	if (status == POWER_STATUS_OFF || status == POWER_STATUS_SUSPENDED) {
		if (targets != 0) {
			log_line(LOG_FILE_HANDLERS, 1224, "%08x %08x\n", targets);
			while (power_get_status() == POWER_STATUS_ON || targets != 0)
				usleep(1000);
			log_code(text, LOG_FILE_HANDLERS, 1233);
		}
		if (start_by_pin)
			power_set_start_method(POWER_START_PIN);
		power_event(POWER_EVENT_START);
		error = 0;
	} else {
		error = ERROR_POWER_STATE;
	}
	start_by_pin = 0;
	if (locked)
		power_unlock();
	return error;
}

int
handlers_get_restart_phase(void)
{
	if (restart_phase == RESTART_WAITING) {
		struct timeval now;

		if (power_get_status() == POWER_STATUS_OFF ||
		    (now.tv_sec = 0, now.tv_usec = 0, gettimeofday(&now, NULL),
		    now.tv_sec >= restart_deadline))
			restart_phase = RESTART_NOW;
	}
	return restart_phase;
}

int
handle_tsmp_event_log_get_time(int handle, struct tsmp_request *request)
{
	struct timeval now;

	now.tv_sec = 0;
	now.tv_usec = 0;
	gettimeofday(&now, NULL);
	tsmp_send_time(handle, request->id[0], request->id[1], 0, now.tv_sec, 0);
	return 0;
}

/* the running target asked to turn itself off, suspend or restart */
int
handlers_ask_target(int handle, u_int32_t control)
{
	char text[LOG_LINE_SIZE];
	int node;
	int count;

	if (power_get_status() != POWER_STATUS_ON)
		return ERROR_POWER_STATE;
	node = -1;
	count = 1;
	if (route_nodes(handle, SDCMP_PROTOCOL, &count, &node) != 0) {
		log_code(text, LOG_FILE_HANDLERS, 1334);
		return ERROR_NO_NODE;
	}
	switch (control) {
	case CONTROL_SUSPEND:
		log_code(text, LOG_FILE_HANDLERS, 1323);
		break;
	case CONTROL_REBOOT:
		log_code(text, LOG_FILE_HANDLERS, 1327);
		break;
	case CONTROL_POWER_OFF:
		log_code(text, LOG_FILE_HANDLERS, 1319);
		break;
	default:
		break;
	}
	sdcmp_send_word(node, TARGET_POWER_NODE, control, SDCMP_CONTROL, SDCMP_CONTROL_POWER);
	return 0;
}

int
handlers_power_off_target(void)
{
	return handlers_ask_target(HANDLE_HOSTS, CONTROL_POWER_OFF);
}

int
handle_cpup_abort_update(int handle, struct cpup_word *request)
{
	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_FAILED && update_phase != UPDATE_TRANSFERRING &&
	    update_phase != UPDATE_TRANSFERRED) {
		cpup_send_word(handle, answer_node(handle), ERROR_UPDATE_PHASE,
		    CPUP_ABORT_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else if (!update_is_of(handle, request->word, request->id[0])) {
		cpup_send_word(handle, answer_node(handle), ERROR_NOT_FOUND,
		    CPUP_ABORT_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else {
		cpup_send_word(handle, answer_node(handle), 0, CPUP_ABORT_UPDATE + CPUP_ANSWER,
		    request->id[0], request->id[1]);
		update_context = -1;
		update_phase = UPDATE_NONE;
		if (update_package != NULL) {
			free(update_package);
			update_package = NULL;
		}
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

/* a link came up or went down; `kind' 0x8000000: one that is not counted */
void
handlers_transport_event(int handle, int event, int kind)
{
	int nodes[NODES_MAX];
	unsigned int index;
	int count;

	if (event == TRANSPORT_EVENT_OPENED) {
		transport_set_receive(handle, protocol_receive);
		if (kind == TRANSPORT_KIND_UNCOUNTED)
			return;
		if (handle >= 0) {
			route_register_protocol(handle, DCMP_PROTOCOL, LINK_VERSION_TOLD,
			    LINK_SUBVERSION_TOLD, LINK_NODE, HANDLE_HOSTS, NULL);
			count = -1;
			transport_describe(handle, sizeof(count), &count);
			route_register_protocol(handle,
			    count == 0 ? LINK_PROTOCOL_FIRST : LINK_PROTOCOL_SECOND,
			    LINK_VERSION_TOLD, LINK_SUBVERSION_TOLD, LINK_NODE, HANDLE_HOSTS,
			    NULL);
			targets++;
			route_dump();
		} else {
			count = node_max;
			hosts++;
			if (route_nodes(handle, DCMP_PROTOCOL, &count, nodes) == 0) {
				for (index = 0; index < (unsigned int)count; index++) {
					dcmp_send(nodes[index], NODE_TARGET, DCMP_CONNECT,
					    DCMP_CONNECT_UP, NULL, 0);
				}
			}
			tell_protocols(handle);
			route_dump();
		}
	} else if (event == TRANSPORT_EVENT_CLOSED) {
		if (kind == TRANSPORT_KIND_UNCOUNTED)
			return;
		if (handle < 0) {
			hosts--;
			if (hosts < 0)
				hosts = 0;
			tell_hosts_down(handle);
		} else {
			targets--;
			if (targets < 0)
				targets = 0;
			if (targets == 0)
				power_unused();
		}
	} else if (event == TRANSPORT_EVENT_WRITABLE) {
		dcmp_send(HANDLE_HOSTS, 0, DCMP_STATUS, DCMP_STATUS_SPACE, NULL, 0);
	}
}

/* the CP's own console output: kept for who asks later, and sent to the hosts */
int
handlers_put_tty(const void *bytes, size_t size)
{
	struct ttyp_packet *packet;

	packet = (struct ttyp_packet *)protocol_malloc(size + sizeof(*packet));
	if (packet != NULL) {
		ttyp_make(packet, 0, TTYP_CHANNEL_CP, bytes, size, 0, 0, 0, 0, 0, 0);
		store_put(packet, packet->header.size & PROTOCOL_SIZE_MASK);
	}
	if (tty_to_hosts)
		ttyp_send(HANDLE_HOSTS, 0, TTYP_CHANNEL_CP, bytes, size, 0, 0, 0, 0, 0, 0);
	return 0;
}

int
handle_cpup_trigger_update(int handle, struct cpup_word *request)
{
	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_TRANSFERRED) {
		cpup_send_word(handle, answer_node(handle), ERROR_UPDATE_PHASE,
		    CPUP_TRIGGER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else if (!update_is_of(handle, request->word, request->id[0])) {
		cpup_send_word(handle, answer_node(handle), ERROR_NOT_FOUND,
		    CPUP_TRIGGER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else if (cpupdate_update(UPDATE_PACKAGE, UPDATE_KEY, UPDATE_WORK, HANDLE_HOSTS,
	    handle >= 0, true) != 0) {
		cpup_send_word(handle, answer_node(handle), ERROR_FAILED,
		    CPUP_TRIGGER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else {
		cpup_send_word(handle, answer_node(handle), 0,
		    CPUP_TRIGGER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
		update_phase = UPDATE_UPDATING;
		update_progress = 1;
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

int
handle_cpup_transfer_package(int handle, struct cpup_package *package)
{
	int file;

	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_TRANSFERRING) {
		cpup_send_word(handle, answer_node(handle), ERROR_UPDATE_PHASE,
		    CPUP_TRANSFER_PACKAGE + CPUP_ANSWER, package->id[0], package->id[1]);
	} else if (!update_is_of(handle, package->context, package->id[0])) {
		cpup_send_word(handle, answer_node(handle), ERROR_NOT_FOUND,
		    CPUP_TRANSFER_PACKAGE + CPUP_ANSWER, package->id[0], package->id[1]);
	} else if (package->offset + package->size > update_package_size) {
		update_phase = UPDATE_FAILED;
		cpup_send_word(handle, answer_node(handle), ERROR_UPDATE_OVERFLOW,
		    CPUP_TRANSFER_PACKAGE + CPUP_ANSWER, package->id[0], package->id[1]);
	} else {
		memcpy((char *)update_package + package->offset, package->bytes, package->size);
		cpup_send_word(handle, answer_node(handle), 0,
		    CPUP_TRANSFER_PACKAGE + CPUP_ANSWER, package->id[0], package->id[1]);
		if (package->offset + package->size == update_package_size) {
			update_phase = UPDATE_TRANSFERRED;
			file = open(UPDATE_PACKAGE, O_WRONLY | O_CREAT, 0);
			write(file, update_package, update_package_size);
			close(file);
		}
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

/*
 * The values of the battery's parameters asked for. While the target runs and has not
 * told of its power, the minutes left are not known.
 */
int
handle_powerp_get_parameters(int handle, struct powerp_array *array)
{
	struct parameter_pair *pairs;
	u_int32_t *parameters;
	unsigned int index;
	bool told;

	if (array->count * sizeof(pairs[0]) > LIST_ROOM + 3 ||
	    array->count * sizeof(pairs[0]) == 0 ||
	    (pairs = (struct parameter_pair *)malloc(array->count * sizeof(pairs[0]))) ==
	    NULL) {
		powerp_send_parameters(handle, array->id[0], array->id[1], ERROR_NO_MEMORY,
		    NULL, 0);
		return 0;
	}
	told = true;
	if (power_get_status() == POWER_STATUS_ON)
		told = target_told_power;
	for (index = 0; index < array->count; index++) {
		parameters = (u_int32_t *)array->entries;
		pairs[index].parameter = parameters[index];
		if (told && parameters[index] == BATTERY_MINUTES_LEFT) {
			pairs[index].value = BATTERY_MINUTES_UNKNOWN;
		} else if (battery_get_register(parameters[index], &pairs[index].value) != 0) {
			free(pairs);
			powerp_send_parameters(handle, array->id[0], array->id[1],
			    ERROR_NOT_FOUND, NULL, 0);
			return 0;
		}
	}
	powerp_send_parameters(handle, array->id[0], array->id[1], 0, pairs, array->count);
	free(pairs);
	return 0;
}

/* a host's activation of the kit goes to the target, in development mode */
int
handle_tsmp_target_activate(int handle, struct tsmp_sized *activation)
{
	int error;
	int count;
	int node;

	if (!main_is_development_mode()) {
		error = ERROR_NOT_DEVELOPMENT;
	} else {
		node = -1;
		count = 1;
		error = ERROR_NO_TARGET;
		if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
			error = ERROR_ACTIVATE_SIZE;
			if (activation->size != 1) {
				tsmp_send_activate(node, activation->id[0], activation->id[1],
				    activation->size, activation->bytes);
				return 0;
			}
		}
	}
	tsmp_send_words(handle, cp_node(), error, 0, TSMP_TARGET, TSMP_TARGET_ACTIVATED,
	    activation->id[0], activation->id[1]);
	return 0;
}

/* the target's answer: the seconds the kit is activated for are kept, the host told */
int
handle_tsmp_target_activated(int handle, struct tsmp_words *answer)
{
	char text[LOG_LINE_SIZE];
	u_int32_t seconds;
	int count;
	int node;

	if (answer->first == 0) {
		log_line(LOG_FILE_HANDLERS, 1722, "%08x %08x\n", answer->second);
		main_set_expiry(answer->second);
		main_get_expiry(&expiry_remain, &expiry_base);
	}
	if (answer->id[0] == 0xffffffff) {
		log_code(text, LOG_FILE_HANDLERS, 1733);
		return 0;
	}
	node = -1;
	count = 1;
	if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
		seconds = 0;
		if (answer->first == 0)
			seconds = answer->second;
		tsmp_send_words(node, cp_node(), answer->first, seconds, TSMP_TARGET,
		    TSMP_TARGET_ACTIVATED, answer->id[0], answer->id[1]);
	}
	return 0;
}

int
handle_cpup_enter_update(int handle, struct cpup_enter_update *request)
{
	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_NONE) {
		cpup_send_words(handle, answer_node(handle), ERROR_BUSY, 0xffffffff,
		    CPUP_ENTER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else {
		update_package_size = request->package_size;
		update_package = protocol_malloc(update_package_size);
		if (update_package == NULL) {
			cpup_send_words(handle, answer_node(handle), ERROR_NO_MEMORY,
			    0xffffffff, CPUP_ENTER_UPDATE + CPUP_ANSWER, request->id[0],
			    request->id[1]);
		} else {
			update_context = update_context == -1 ? 0 : -1;
			update_phase = UPDATE_TRANSFERRING;
			update_options = request->options;
			update_handle = handle;
			update_requester = request->id[0];
			if (handle < 0)
				update_options |= UPDATE_OPTION_TARGET_OFF;
			cpup_send_words(handle, answer_node(handle), 0, update_context,
			    CPUP_ENTER_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
		}
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

int
handle_sdcmp_status_protocol(int handle, struct sdcmp_protocol_status *status)
{
	if (!(status->status & 1)) {
		route_unregister_protocol(handle, status->protocol, -1);
	} else {
		route_register_protocol(handle, status->protocol, status->version,
		    status->subversion, status->node, HANDLE_HOSTS, NULL);
		if (hosts == 0)
			tell_hosts_down(HANDLE_HOSTS);
	}
	return 0;
}

/* main's word that the power's state changed: the hosts are told what it is to them */
void
handlers_power_changed(unsigned int state, unsigned int before)
{
	int status = power_state_status(state);
	int before_status = power_state_status(before);
	int count;
	int node;

	if ((before == POWER_STATE_RESUMING || before == POWER_STATE_STARTING) &&
	    state == POWER_STATE_OFF && hosts != 0) {
		dcmp_send_word(HANDLE_HOSTS, 0,
		    POWER_TOLD_START_FAILED | (before != POWER_STATE_STARTING), DCMP_STATUS,
		    DCMP_STATUS_POWER);
		return;
	}
	if (status == before_status)
		return;
	if (status == POWER_STATUS_OFF || status == POWER_STATUS_SUSPENDED)
		target_told_power = 0;
	if (hosts != 0) {
		if (status == POWER_STATUS_ON) {
			dcmp_send_word(HANDLE_HOSTS, 0,
			    POWER_TOLD_ON | (before_status != POWER_STATUS_OFF), DCMP_STATUS,
			    DCMP_STATUS_POWER);
			tell_protocols(HANDLE_HOSTS);
		} else if (status == POWER_STATUS_SUSPENDED || status == POWER_STATUS_OFF) {
			node = -1;
			count = 1;
			if (route_nodes(HANDLE_HOSTS, SDCMP_PROTOCOL, &count, &node) == 0)
				route_unregister_protocol(node, SDCMP_PROTOCOL, HANDLE_HOSTS);
			dcmp_send_word(HANDLE_HOSTS, 0,
			    status != POWER_STATUS_OFF ? POWER_TOLD_SUSPENDED : POWER_TOLD_OFF,
			    DCMP_STATUS, DCMP_STATUS_POWER);
			tell_protocols(HANDLE_HOSTS);
		}
	}
	if (status == POWER_STATUS_OFF && restart_wanted) {
		restart_wanted = 0;
		handlers_start_target(0);
	}
}

/* the target stopped as a host asked; `locked': under the power's own lock */
int
handlers_stop_target(int locked, int how)
{
	int error;
	int status;

	if (locked)
		power_lock();
	status = power_get_status();
	if (how == STOP_POWER && status != POWER_STATUS_ON) {
		error = ERROR_POWER_STATE;
	} else {
		if (status == POWER_STATUS_ON) {
			dcmp_send_word(HANDLE_HOSTS, 0, POWER_TOLD_STOPPING, DCMP_STATUS,
			    DCMP_STATUS_POWER);
		}
		if (how == STOP_RESET)
			power_event(POWER_EVENT_RESET);
		else if (how == STOP_SHUT_DOWN)
			power_event(POWER_EVENT_SHUT_DOWN);
		else
			power_event(POWER_EVENT_STOP);
		error = 0;
	}
	if (locked)
		power_unlock();
	return error;
}

static inline int
target_control(int handle, u_int32_t control)
{
	int error;

	if (control == (CONTROL_ANY_STATE | CONTROL_REBOOT) ||
	    control == (CONTROL_ANY_STATE | CONTROL_CUT_REBOOT)) {
		switch (power_get_status()) {
		case POWER_STATUS_OFF:
			control = CONTROL_POWER_ON;
			break;
		case POWER_STATUS_ON:
			if (control == (CONTROL_ANY_STATE | CONTROL_REBOOT))
				control = CONTROL_REBOOT;
			else
				control = CONTROL_CUT_REBOOT;
			break;
		case POWER_STATUS_SUSPENDED:
			restart_wanted = 1;
			return handlers_stop_target(1, STOP_SHUT_DOWN);
		default:
			return ERROR_BAD_REQUEST;
		}
	}
	switch (control) {
	case CONTROL_POWER_OFF:
		restart_wanted = 0;
		error = handlers_ask_target(handle, CONTROL_POWER_OFF);
		if (error == ERROR_NO_NODE) {
			restart_wanted = 0;
			error = handlers_stop_target(1, STOP_POWER);
		}
		break;
	case CONTROL_BY_PIN | CONTROL_POWER_ON:
		start_by_pin = 1;
		/* FALLTHROUGH */
	case CONTROL_POWER_ON:
		restart_wanted = 0;
		error = handlers_start_target(1);
		break;
	case CONTROL_SUSPEND:
		restart_wanted = 0;
		error = handlers_ask_target(handle, CONTROL_SUSPEND);
		break;
	case CONTROL_UNSUPPORTED:
		error = ERROR_BAD_REQUEST;
		restart_wanted = 0;
		break;
	case CONTROL_REBOOT:
		error = handlers_ask_target(handle, CONTROL_REBOOT);
		if (error != ERROR_NO_NODE)
			break;
		/* FALLTHROUGH */
	case CONTROL_CUT_REBOOT:
		restart_wanted = 1;
		error = handlers_stop_target(1, STOP_POWER);
		break;
	case CONTROL_CUT_POWER:
		restart_wanted = 0;
		error = handlers_stop_target(1, STOP_POWER);
		break;
	case CONTROL_BY_PIN | CONTROL_REBOOT:
	case CONTROL_BY_PIN | CONTROL_CUT_REBOOT:
		start_by_pin = 1;
		restart_wanted = 1;
		if (control != (CONTROL_BY_PIN | CONTROL_REBOOT) ||
		    (error = handlers_ask_target(handle, CONTROL_POWER_OFF)) == ERROR_NO_NODE)
			error = handlers_stop_target(1, STOP_POWER);
		break;
	case CONTROL_RESET:
		restart_wanted = 0;
		error = handlers_stop_target(1, STOP_RESET);
		break;
	case CONTROL_ASK_POWER_OFF:
		restart_wanted = 0;
		error = handlers_ask_target(handle, CONTROL_POWER_OFF);
		break;
	case CONTROL_SHUT_DOWN:
		restart_wanted = 0;
		error = handlers_stop_target(1, STOP_SHUT_DOWN);
		break;
	default:
		error = ERROR_BAD_REQUEST;
		break;
	}
	return error;
}

int
handle_tsmp_target_control(int handle, struct tsmp_word *request)
{
	int error;

	if (controls_locked)
		error = ERROR_CONTROLS_LOCKED;
	else if (main_target_down())
		error = ERROR_TARGET_DOWN;
	else
		error = target_control(handle, request->word);
	tsmp_send_word(handle, 0, error, TSMP_TARGET, TSMP_TARGET_CONTROL_RESULT,
	    request->id[0], request->id[1]);
	return 0;
}

/* a host tells the nodes of one of the target's links that it is down, or its third word */
int
handle_dcmp_connect_pair(int handle, struct dcmp_pair *pair)
{
	int nodes[NODES_MAX];
	unsigned int index;
	u_int32_t protocol;
	bool third;
	int count;

	if (handle >= 0)
		return 0;
	if (pair->first == 1)
		third = false;
	else if (pair->first == 3)
		third = true;
	else
		return 0;
	target_connecting = 1;
	if (pair->second == 0)
		protocol = LINK_PROTOCOL_FIRST;
	else if (pair->second == 1)
		protocol = LINK_PROTOCOL_SECOND;
	else
		return 0;
	count = node_max;
	if (route_nodes(handle, protocol, &count, nodes) == 0) {
		if (third) {
			for (index = 0; index < (unsigned int)count; index++)
				dcmp_send(nodes[index], NODE_TARGET, DCMP_CONNECT, 3, NULL, 0);
		} else {
			for (index = 0; index < (unsigned int)count; index++) {
				dcmp_send(nodes[index], NODE_TARGET, DCMP_CONNECT,
				    DCMP_CONNECT_DOWN, NULL, 0);
			}
		}
	}
	return 0;
}

/* the target tells of its power, of its nodes and of the link it is on */
int
handle_dcmp_status_power(int handle, struct dcmp_power_status *status)
{
	char text[LOG_LINE_SIZE];
	unsigned int code = status->kind << 8 | status->state;
	u_int8_t last = status->parameters[1];
	int destination;
	int count;
	int which;
	int node;

	switch (code) {
	case TARGET_POWERS_OFF:
		target_told_power = 1;
		power_set_suspending(0);
		break;
	case TARGET_SUSPENDS:
		target_told_power = 1;
		power_set_suspending(1);
		break;
	case TARGET_READY:
		if (hosts != 0) {
			count = 1;
			which = route_nodes(HANDLE_HOSTS, TSMP_PROTOCOL, &count, &node);
			settings_cache_set_syncing(0, 0);
			if (which == 0) {
				char none[] = "\0";

				log_code(text, LOG_FILE_HANDLERS, 2077);
				tsmp_send_activate(node, 0xffffffff, 0, 1, none);
			}
			break;
		}
		dcmp_send(handle, NODE_TARGET, DCMP_CONNECT, DCMP_CONNECT_DOWN, NULL, 0);
		break;
	case TARGET_READY_AGAIN:
		if (hosts == 0) {
			dcmp_send(handle, NODE_TARGET, DCMP_CONNECT, DCMP_CONNECT_DOWN, NULL,
			    0);
		}
		break;
	case TARGET_NODE_UP_FIRST:
	case TARGET_NODE_UP_SECOND:
		target_nodes++;
		if (target_nodes > node_max)
			target_nodes = node_max;
		break;
	case TARGET_NODE_DOWN_FIRST:
	case TARGET_NODE_DOWN_SECOND:
		target_nodes--;
		if (target_nodes == 0)
			power_unused();
		else if (target_nodes < 0)
			target_nodes = 0;
		break;
	case TARGET_LINK_FIRST:
	case TARGET_LINK_SECOND:
		target_connecting = 0;
		which = -1;
		if (transport_describe(handle, sizeof(which), &which) == 0)
			last = which;
		break;
	default:
		break;
	}
	count = 1;
	if (route_destinations(handle, 0, &count, &destination, NULL, NULL) == 0) {
		dcmp_send_word(destination, 0,
		    status->state << 8 | status->parameters[0] << 16 | status->kind |
		    last << 24, DCMP_STATUS, DCMP_STATUS_POWER);
	}
	return 0;
}

/* a packet of a protocol the CP does not take itself goes on to who does */
int
handlers_receive_all(int handle, u_int32_t protocol, int reserved,
    struct protocol_header *packet, void *body, size_t size)
{
	int nodes[NODES_MAX];
	unsigned int index;
	int count;
	int tries;
	int node;

	count = node_max;
	if (route_nodes(handle, protocol, &count, nodes) != 0)
		return 0;
	for (index = 0; index < (unsigned int)count; index++) {
		if (nodes[index] >= 0) {
			if (route_address < packet->nodes >> 16 &&
			    protocol_forward(nodes[index], packet, PROTOCOL_ALL, true) ==
			    PROTOCOL_FORWARD_NO_BYTES) {
				dcmp_send(handle, (u_int16_t)packet->nodes, DCMP_ERROR, 3,
				    packet, packet->size & PROTOCOL_SIZE_MASK);
			}
		} else if (route_address > packet->nodes >> 16) {
			tries = 0;
			do {
				node = nodes[index];
				if (node < 0)
					node = HANDLE_HOSTS;
				tries++;
				if (protocol_forward(node, packet, PROTOCOL_ALL, true) !=
				    PROTOCOL_FORWARD_NO_BYTES)
					break;
				usleep(10000);
			} while (tries != FORWARD_TRIES);
		}
	}
	return 0;
}

/*
 * The CP's own console: a request replays what was kept of it, anything else is the
 * console's input, given to main line by line.
 */
int
handle_ttyp(int handle, struct ttyp_message *message)
{
	char line[TTY_LINE_ROOM + 2];
	char raw[TTY_CHUNK + 1];
	struct text_lines out;
	struct text_lines in;
	size_t taken;
	size_t chunk;
	int length;

	if (message->channel != TTYP_CP_CHANNEL)
		return PROTOCOL_PASSED;
	if (message->type == TTYP_TYPE_REPLAY) {
		char end[] = "[End of dmesg]\n";
		void *packet = NULL;
		int index;

		index = store_lock();
		while (index != -1) {
			index = store_get(index, &packet);
			if (packet != NULL) {
				protocol_forward(handle < 0 ? HANDLE_HOSTS : handle,
				    (struct protocol_header *)packet, PROTOCOL_ALL, false);
			}
		}
		ttyp_send(handle, 0, TTYP_CHANNEL_CP, end, sizeof(end), 0, 0, 0, 0, 0,
		    TTYP_TYPE_REPLAY);
		store_unlock();
		return 0;
	}
	while (message->size != 0) {
		chunk = message->size;
		if (chunk > TTY_CHUNK)
			chunk = TTY_CHUNK;
		memcpy(raw, message->bytes, chunk);
		raw[chunk] = '\0';
		out.size = TTY_LINE_ROOM;
		out.bytes = (u_int8_t *)line;
		in.line_end = '\r' << 8 | '\n';
		in.bytes = (u_int8_t *)raw;
		out.line_end = '\n';
		in.size = chunk;
		length = text_convert_lines(&in, &out, &taken);
		if (length == 0) {
			main_put_tty_line((const char *)in.bytes);
			message->bytes = (char *)message->bytes + chunk;
			message->size -= chunk;
		} else if (length > 0) {
			out.bytes[length] = '\0';
			main_put_tty_line((const char *)out.bytes);
			message->bytes = (char *)message->bytes + taken;
			message->size -= taken;
		}
	}
	return 0;
}

/* the updated software is made the one the CP starts, and the CP restarts */
int
handle_cpup_start_update(int handle, struct cpup_word *request)
{
	u_int8_t bootparam[BOOTPARAM_SIZE];
	char text[LOG_LINE_SIZE];

	pthread_mutex_lock(&update_mutex);
	if (update_phase != UPDATE_DONE) {
		cpup_send_word(handle, answer_node(handle), ERROR_UPDATE_PHASE,
		    CPUP_START_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else if (!update_is_of(handle, request->word, request->id[0])) {
		cpup_send_word(handle, answer_node(handle), ERROR_NOT_FOUND,
		    CPUP_START_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else if (cpupdate_switch_active_bank(BANK_INACTIVE) != 0) {
		cpup_send_word(handle, answer_node(handle), ERROR_FAILED,
		    CPUP_START_UPDATE + CPUP_ANSWER, request->id[0], request->id[1]);
	} else {
		update_phase = UPDATE_SWITCHED;
		cpup_send_word(handle, answer_node(handle), 0, CPUP_START_UPDATE + CPUP_ANSWER,
		    request->id[0], request->id[1]);
		log_code(text, LOG_FILE_HANDLERS, 2975);
		main_copy_bootparam(bootparam);
		bootparam[BOOTPARAM_DEVELOPMENT_MODE / 8] |=
		    1 << BOOTPARAM_DEVELOPMENT_MODE % 8;
		bootparam[BOOTPARAM_MEMORY_SIZE_SWITCH / 8] |=
		    1 << BOOTPARAM_MEMORY_SIZE_SWITCH % 8;
		deci_settings_write_bootparam(bootparam);
		if (update_options & UPDATE_OPTION_POWER_ON) {
			log_code(text, LOG_FILE_HANDLERS, 2993);
			main_set_auto_power_on(1);
		}
		main_before_restart();
		restart_argument = 0;
		main_save_settings_info();
		restart_begin(CONTROL_POWER_OFF);
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

int
handle_cpup_exec_command(int handle, struct cpup_word *request)
{
	int error;

	pthread_mutex_lock(&update_mutex);
	if (handle >= 0) {
		switch (request->word) {
		case COMMAND_LOCK_CONTROLS:
			error = 0;
			controls_locked = 1;
			break;
		case COMMAND_UNLOCK_CONTROLS:
			error = 0;
			controls_locked = 0;
			break;
		case COMMAND_RESTART:
			if (update_phase != UPDATE_NONE) {
				error = ERROR_UPDATE_PHASE;
				break;
			}
			restart_argument = 0;
			main_save_settings_info();
			restart_begin(CONTROL_POWER_OFF);
			error = 0;
			break;
		case COMMAND_REBOOT_TARGET:
			if (handlers_ask_target(handle, CONTROL_REBOOT) == ERROR_NO_NODE) {
				restart_wanted = 1;
				handlers_stop_target(1, STOP_POWER);
			}
			pthread_mutex_unlock(&update_mutex);
			return 0;
		case COMMAND_RESTART_POWER_ON:
			main_set_auto_power_on(1);
			restart_argument = 0;
			main_save_settings_info();
			restart_begin(CONTROL_POWER_OFF);
			error = 0;
			break;
		case COMMAND_OPTION_POWER_ON:
			if (update_phase == UPDATE_DONE) {
				error = 0;
				update_options |= UPDATE_OPTION_POWER_ON;
			} else {
				error = ERROR_UPDATE_PHASE;
			}
			break;
		case COMMAND_OPTION_TARGET_OFF:
			error = 0;
			update_options |= UPDATE_OPTION_TARGET_OFF;
			break;
		default:
			error = ERROR_BAD_REQUEST;
			break;
		}
		cpup_send_word(handle, NODE_CP, error, CPUP_EXEC_COMMAND + CPUP_ANSWER,
		    request->id[0], request->id[1]);
	}
	pthread_mutex_unlock(&update_mutex);
	return 0;
}

/* a host wants a protocol's packets */
int
handle_dcmp_connect_start(int handle, u_int32_t *protocol)
{
	int count;

	if (*protocol == TTYP_CP_PROTOCOL) {
		tty_to_hosts = 1;
		return 0;
	}
	if (*protocol == LOGP_HOST_PROTOCOL) {
		log_to_hosts = 1;
		if (main_get_log_via_nttyp()) {
			while ((count = logbuf_get(log_entries, LOG_ENTRIES)) != 0) {
				logp_send(HANDLE_HOSTS, 0, 1, log_entries,
				    count * sizeof(log_entries[0]), 0, 0, 0, 0, 0);
			}
		}
		return 0;
	}
	return PROTOCOL_PASSED;
}

int
handlers_settings_error(int result)
{
	int error;

	switch (result) {
	case SETTINGS_OK:
		error = 0;
		break;
	case SETTINGS_NONE:
		error = ERROR_NOT_FOUND;
		break;
	case SETTINGS_NO_ROOM:
		error = ERROR_NO_MEMORY;
		break;
	case SETTINGS_UNREADY:
		error = ERROR_NOT_READY;
		break;
	default:
		error = ERROR_BAD_REQUEST;
		break;
	}
	return error;
}

/* the kit's information from the target is kept */
static inline void
put_keys(int handle, struct tsmp_keys *keys, int kind)
{
	u_int32_t *translated;
	struct tsmp_key *parsed;

	if (handle < 0)
		return;
	translated = NULL;
	parsed = tsmp_keys_parse(keys->count, keys->keys, keys->size, 2, &translated, true,
	    NULL, NULL, NULL);
	if (parsed == NULL)
		return;
	settings_cache_put(0, kind, keys->count, parsed, NULL);
	if (!registry_loading)
		main_set_settings_dirty(1);
	tsmp_keys_free(parsed, translated);
}

int
handle_tsmp_notify_info(int handle, struct tsmp_keys *keys)
{
	put_keys(handle, keys, SETTINGS_INFO);
	return 0;
}

/* the settings that wait for the target, for the target */
int
handlers_send_waiting(int handle, struct tsmp_setting_names *request, bool alternate)
{
	unsigned int count = request->count;
	size_t size = WAITING_ROOM;
	void *keys = NULL;
	int result;

	result = settings_cache_take(0, SETTINGS_WAITING, &count, &keys, &size, true);
	if (result != 0) {
		tsmp_send_setting_keys(handle, request->id[0], request->id[1],
		    handlers_settings_error(result), 0, 0, NULL, alternate);
	} else {
		tsmp_send_setting_keys(handle, request->id[0], request->id[1], 0, count, size,
		    keys, alternate);
	}
	if (keys != NULL)
		free(keys);
	return 0;
}

int
handlers_send_setting_keys(int handle, u_int32_t id_first, u_int32_t id_second,
    u_int32_t count, size_t size, const char *keys, bool alternate)
{
	return tsmp_send_setting_keys_chunks(handle, id_first, id_second, 0, count, size, keys,
	    0, alternate);
}

/* a key of the CP's own put with the kit's information */
void
handlers_put_cp_key(const char *name, u_int32_t *key, const void *bytes, size_t size)
{
	struct tsmp_key parsed;

	tsmp_key_put_bytes(key, name, bytes, size);
	parsed.name_size = key[KEY_NAME_SIZE];
	parsed.size = key[KEY_SIZE];
	parsed.name = &key[KEY_NAME_SIZE];
	parsed.key = key;
	parsed.domain = 2;
	parsed.result = 0;
	settings_cache_put(0, SETTINGS_INFO, 1, &parsed, NULL);
	if (!registry_loading)
		main_set_settings_dirty(1);
}

void
handlers_put_activation_key(void)
{
	u_int32_t key[CP_KEY_ROOM / sizeof(u_int32_t)];

	handlers_put_cp_key("ActivationKey", key, main_get_activation_key(), 20);
}

void
handlers_put_serial_id(void)
{
	u_int32_t key[CP_KEY_ROOM / sizeof(u_int32_t)];

	handlers_put_cp_key("CP_SERIAL_ID", key, main_get_serial_id(), SERIAL_ID_SIZE);
}

void
handlers_put_cpid(void)
{
	u_int32_t key[CP_KEY_ROOM / sizeof(u_int32_t)];

	handlers_put_cp_key("CPID", key, main_get_cpid(), 16);
}

int
handle_tsmp_notify_sw_info(int handle, struct tsmp_keys *keys)
{
	put_keys(handle, keys, SETTINGS_SW_INFO);
	return 0;
}

int
handle_tsmp_cp_set_info(int handle, struct tsmp_sized *block)
{
	int error;

	error = handlers_settings_error(settings_cache_set_block(0,
	    SETTINGS_INFO_SECOND_BLOCK, block->bytes, block->size));
	tsmp_send_word(handle, 0, error, TSMP_CP, TSMP_CP_SET_INFO_RESULT, block->id[0],
	    block->id[1]);
	return 0;
}

/* the target's event log records get the CP's time and go to the hosts */
int
handle_tsmp_notify_list(int handle, struct tsmp_notify_list *list)
{
	u_int32_t *record;
	char *end;

	if (handle < 0)
		return 0;
	record = list->entries;
	do {
		if (record[0] < EVENT_LOG_RECORD_MIN)
			break;
		end = (char *)list->entries + list->size;
		if ((char *)record + ((record[0] + 3) & ~3) > end)
			break;
		event_log_stamp((struct event_log_record *)record);
		record = tsmp_word_at(record, (record[0] + 3) & ~3);
	} while ((char *)record != (char *)list->entries + list->size);
	tsmp_send_notify_list(handlers_hosts(), handle, list->id[1], list->count, list->size,
	    list->entries);
	return 0;
}

int
handle_tsmp_setting_get_file(int handle, struct tsmp_request *request)
{
	void *bytes = NULL;
	size_t size = 0;
	int result;

	result = settings_cache_get(0, SETTINGS_UI_FILE, 0, NULL, &bytes, &size, NULL);
	if (result == SETTINGS_NO_ROOM || result == SETTINGS_UNREADY) {
		tsmp_send_setting_file(handle, request->id[0], request->id[1],
		    result == SETTINGS_NO_ROOM ? ERROR_NO_MEMORY : ERROR_NOT_READY, 0, NULL);
	} else if (result == SETTINGS_OK) {
		tsmp_send_setting_file_chunks(handle, request->id[0], request->id[1], 0, size,
		    (const char *)bytes);
		free(bytes);
	}
	return 0;
}

int
handle_tsmp_cp_get_info(int handle, struct tsmp_names *names)
{
	unsigned int found = 0;
	void *keys = NULL;
	size_t size = 0;
	int result;

	result = settings_cache_get(0, SETTINGS_INFO, names->count, names->names, &keys,
	    &size, &found);
	if (names->count != 0 && names->count != found) {
		tsmp_send_cp_info(handle, names->id[0], names->id[1], ERROR_NOT_FOUND, 0, NULL,
		    0);
	} else {
		tsmp_send_cp_info(handle, names->id[0], names->id[1],
		    handlers_settings_error(result), found, keys, size);
	}
	if (keys != NULL)
		free(keys);
	return 0;
}

int
handle_tsmp_cp_get_sw_info(int handle, struct tsmp_names *names)
{
	unsigned int found = 0;
	void *keys = NULL;
	size_t size = 0;
	int result;

	result = settings_cache_get(0, SETTINGS_SW_INFO, names->count, names->names, &keys,
	    &size, &found);
	if (names->count != 0 && names->count != found) {
		tsmp_send_cp_sw_info(handle, names->id[0], names->id[1], ERROR_NOT_FOUND, 0,
		    NULL, 0);
	} else {
		tsmp_send_cp_sw_info(handle, names->id[0], names->id[1],
		    handlers_settings_error(result), found, keys, size);
	}
	if (keys != NULL)
		free(keys);
	return 0;
}

/* an event log main keeps, by its name or the one of no name */
int
handle_tsmp_event_log_get(int handle, struct tsmp_event_log_request *request)
{
	const char *name;
	u_int32_t more;
	void *bytes;
	size_t size;
	int error;

	if (settings_cache_is_unready(0)) {
		tsmp_send_event_log(handle, request->id[0], request->id[1], ERROR_NOT_READY, 0,
		    NULL, 0);
		return 0;
	}
	name = (const char *)request->body + sizeof(u_int32_t);
	more = 0;
	bytes = NULL;
	size = 0;
	if (name[0] != '\0') {
		if (main_load_event_log(name, &bytes, &size) != 0) {
			error = ERROR_NOT_FOUND;
		} else {
			more = 1;
			error = 0;
		}
	} else if (main_load_event_log_default(&bytes, &size, &more) != 0) {
		error = ERROR_NOT_FOUND;
	} else {
		error = 0;
	}
	tsmp_send_event_log(handle, request->id[0], request->id[1], error, more, bytes, size);
	if (bytes != NULL)
		free(bytes);
	return 0;
}

/* the target sets boot parameters: the CP takes them, the hosts are told */
int
handle_stsmp_boot_param_set(int handle, struct stsmp_parameters *parameters)
{
	unsigned int rejected_count;
	size_t rejected_size;
	u_int32_t *translated;
	struct tsmp_key *keys;
	void *rejected;
	size_t told_size;
	void *told;
	int taken;

	if (handle < 0)
		return 0;
	rejected_size = REJECTED_ROOM;
	rejected_count = 0;
	rejected = malloc(REJECTED_ROOM);
	translated = NULL;
	keys = tsmp_keys_parse(parameters->count, parameters->parameters, parameters->size,
	    TSMP_DOMAIN_NONE, &translated, false, &rejected_count, rejected, &rejected_size);
	if (keys == NULL) {
		free(rejected);
		return 0;
	}
	if (deci_settings_check(keys, parameters->count) == 0) {
		taken = deci_settings_set(keys, parameters->count);
		if ((u_int32_t)taken != parameters->count)
			return 0;	/* sic: nothing is freed */
		told_size = 0;
		told = NULL;
		tsmp_keys_with_result(parameters->parameters, taken, &told, &told_size, 0);
		if (told != NULL) {
			tsmp_send_word_bytes(handlers_hosts(), parameters->id[0], 0, taken,
			    told_size, told, TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY);
			free(told);
		}
	}
	tsmp_keys_free(keys, translated);
	return 0;
}

int
handle_tsmp_event_log_get_list(int handle, struct tsmp_request *request)
{
	struct settings_event_log *logs;
	unsigned int count = 0;
	int error;
	int result;

	logs = (struct settings_event_log *)malloc(EVENT_LOGS_ROOM);
	if (logs == NULL) {
		tsmp_send_event_logs(handle, request->id[0], request->id[1], ERROR_NO_MEMORY,
		    count, NULL);
		return 0;
	}
	result = settings_cache_list_event_logs(0, &count, logs, EVENT_LOGS_ROOM);
	if (result == SETTINGS_NO_ROOM)
		error = ERROR_NOT_FOUND;
	else if (result == SETTINGS_UNREADY)
		error = ERROR_NOT_READY;
	else
		error = 0;
	tsmp_send_event_logs(handle, request->id[0], request->id[1], error, count, logs);
	free(logs);
	return 0;
}

/* a piece of the setting UI file from the target, gathered until the registry is told */
int
handle_tsmp_notify_ui_file(int handle, struct tsmp_chunk *chunk)
{
	if (ui_file_size == 0 && ui_file == NULL) {
		ui_file = (char *)protocol_malloc(chunk->total);
		if (ui_file == NULL) {
			ui_file_size = 0;
			return 0;
		}
		memset(ui_file, 0, chunk->total);
		ui_file_size = chunk->total;
	}
	if (chunk->total == ui_file_size && chunk->total >= chunk->offset + chunk->size) {
		memcpy(ui_file + chunk->offset, chunk->bytes, chunk->size);
		return 0;
	}
	if (ui_file != NULL) {
		free(ui_file);
		ui_file = NULL;
	}
	ui_file_size = 0;
	return 0;
}

/*
 * A piece of an event log from the target; the whole log is saved by main, listed in
 * the cache and sent on to the hosts.
 */
int
handle_tsmp_notify_event_log(int handle, struct tsmp_chunk *chunk)
{
	size_t total;
	char *bytes;
	size_t end;
	int count;
	int node;

	if (handle < 0)
		return 0;
	if (event_log_size == 0 && event_log == NULL) {
		total = (chunk->total + 3) & ~3;
		event_log = (u_int32_t *)protocol_malloc(total);
		if (event_log == NULL) {
			event_log_size = 0;
			return 0;
		}
		memset(event_log, 0, total);
		event_log_size = total;
	}
	total = (chunk->total + 3) & ~3;
	if (total != event_log_size || total < chunk->offset + chunk->size) {
		if (event_log != NULL) {
			free(event_log);
			event_log = NULL;
		}
		event_log_size = 0;
		return 0;
	}
	bytes = (char *)event_log;
	memcpy(bytes + chunk->offset, chunk->bytes, chunk->size);
	end = (chunk->offset + 3 + chunk->size) & ~3;
	if (end == event_log_size) {
		event_log[0] = end;
		main_save_event_log((const char *)&event_log[2], event_log, end);
		settings_cache_add_event_log(0, (struct settings_event_log *)&event_log[1]);
		node = -1;
		count = 1;
		if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
			tsmp_send_notify_bytes_chunks(node, chunk->id[0], 0,
			    bytes, event_log_size);
		}
		free(event_log);
		event_log_size = 0;
		event_log = NULL;
	}
	return 0;
}

/* the target starts or ends telling the whole registry */
int
handle_tsmp_notify_sync_registry(int handle, struct tsmp_word *sync)
{
	int count;
	int node;

	if (sync->word != 0) {
		settings_cache_set_loading(0, 0);
		main_enable_settings_save();
		registry_loading = 0;
		if (ui_file_size != 0 && ui_file != NULL) {
			settings_cache_set_ui_file(0, ui_file, ui_file_size);
			free(ui_file);
			ui_file = NULL;
			ui_file_size = 0;
		}
		main_save_settings();
	} else {
		settings_cache_set_loading(0, 1);
		registry_loading = 1;
	}
	count = 1;
	node = -1;
	if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
		tsmp_send_word(node, 0, sync->word, TSMP_NOTIFY, TSMP_NOTIFY_SYNC_REGISTRY,
		    sync->id[0], 0);
	}
	return 0;
}

int
handle_tsmp_ui_file_result(int handle, struct tsmp_word *result)
{
	int count;
	int node;

	node = -1;
	count = 1;
	if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
		tsmp_send_word(node, cp_node(), result->word, TSMP_SETTING,
		    TSMP_SETTING_UI_FILE_RESULT, result->id[0], result->id[1]);
	}
	return 0;
}

/* a host's setting UI file goes to the target, in development mode */
int
handle_tsmp_ui_file(int handle, struct tsmp_sized *file)
{
	int error;
	int count;
	int node;

	if (!main_is_development_mode()) {
		error = ERROR_NOT_DEVELOPMENT;
	} else {
		node = -1;
		count = 1;
		error = ERROR_NO_TARGET;
		if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) == 0) {
			tsmp_send_ui_file(node, file->id[0], file->id[1], file->size,
			    file->bytes);
			return 0;
		}
	}
	tsmp_send_word(handle, cp_node(), error, TSMP_SETTING, TSMP_SETTING_UI_FILE_RESULT,
	    file->id[0], file->id[1]);
	return 0;
}

/* registry keys from the target are kept and told to the hosts */
int
handle_tsmp_notify_registry(int handle, struct tsmp_keys *keys)
{
	u_int32_t *translated;
	struct tsmp_key *parsed;
	unsigned int waiting;
	unsigned int index;
	size_t told_size;
	u_int32_t *told;
	int result;
	int count;
	int node;

	if (handle < 0)
		return 0;
	translated = NULL;
	parsed = tsmp_keys_parse(keys->count, keys->keys, keys->size, 2, &translated, true,
	    NULL, NULL, NULL);
	if (parsed == NULL)
		return 0;
	for (index = 0; index != keys->count; index++) {
		if (parsed[index].result != 0) {
			waiting = settings_cache_waiting_count(0);
			if (waiting != 0) {
				tsmp_send_word(handle, NODE_TARGET, waiting, TSMP_NOTIFY,
				    TSMP_NOTIFY_RECEIVED, keys->id[0], keys->id[1]);
			}
			break;
		}
	}
	result = settings_cache_put(0, SETTINGS_REGISTRY, keys->count, parsed, NULL);
	if (!registry_loading)
		main_set_settings_dirty(1);
	tsmp_keys_free(parsed, translated);
	if (result != SETTINGS_OK && result != SETTINGS_REJECTED)
		return 0;
	node = -1;
	count = 1;
	if (route_nodes(handle, TSMP_PROTOCOL, &count, &node) != 0)
		return 0;
	if (result == SETTINGS_REJECTED) {
		event_log_send(node, keys->id[0]);
	} else {
		told_size = 0;
		told = tsmp_keys_with_prefix(keys->count, keys->keys, keys->size, 2, &told_size,
		    true);
		if (told != NULL) {
			tsmp_send_word_bytes(node, keys->id[0], 0, keys->count, told_size, told,
			    TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY);
			free(told);
		}
	}
	return 0;
}

/*
 * A host sets keys: the CP's own are applied here, the others wait for the running
 * target, in development mode.
 */
int
handle_tsmp_setting_set(int handle, struct tsmp_keys *keys)
{
	unsigned int rejected_count;
	size_t rejected_size;
	u_int32_t *translated;
	struct tsmp_key *parsed;
	void *rejected;
	size_t told_size;
	void *told;
	int waiting;
	int result;
	int count;
	int taken;
	int error;
	int node;

	rejected_size = REJECTED_ROOM;
	rejected_count = 0;
	rejected = malloc(REJECTED_ROOM);
	translated = NULL;
	parsed = tsmp_keys_parse(keys->count, keys->keys, keys->size, TSMP_DOMAIN_NONE,
	    &translated, false, &rejected_count, rejected, &rejected_size);
	if (parsed != NULL) {
		if (deci_settings_check(parsed, keys->count) != 0) {
			error = ERROR_NOT_FOUND;
		} else {
			taken = deci_settings_set(parsed, keys->count);
			if ((u_int32_t)taken == keys->count) {
				tsmp_send_word(handle, 0, 0, TSMP_SETTING,
				    TSMP_SETTING_SET_RESULT, keys->id[0], keys->id[1]);
				told = NULL;
				told_size = 0;
				tsmp_keys_with_result(keys->keys, keys->count, &told,
				    &told_size, 0);
				if (told != NULL) {
					tsmp_send_word_bytes(handle, keys->id[0], 0, taken,
					    told_size, told, TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY);
					free(told);
				}
				tsmp_keys_free(parsed, translated);
				return 0;
			}
			if (!main_is_development_mode()) {
				error = ERROR_NOT_DEVELOPMENT;
			} else if (power_get_status() != POWER_STATUS_ON) {
				error = ERROR_NO_TARGET;
			} else {
				waiting = 0;
				result = settings_cache_put(0, SETTINGS_WAITING, keys->count,
				    parsed, &waiting);
				if (!registry_loading)
					main_set_settings_dirty(1);
				tsmp_keys_free(parsed, translated);
				if (waiting != 0) {
					node = -1;
					count = 1;
					if (route_nodes(handle, TSMP_PROTOCOL, &count,
					    &node) == 0) {
						tsmp_send_word(node, NODE_TARGET, waiting,
						    TSMP_NOTIFY, TSMP_NOTIFY_RECEIVED,
						    keys->id[0], keys->id[1]);
					}
				}
				tsmp_send_word(handle, 0, handlers_settings_error(result),
				    TSMP_SETTING, TSMP_SETTING_SET_RESULT, keys->id[0],
				    keys->id[1]);
				if (rejected_count != 0) {
					tsmp_send_word_bytes(handle, keys->id[0], 0,
					    rejected_count, rejected_size, rejected,
					    TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY);
				}
				free(rejected);
				return 0;
			}
		}
		tsmp_send_word(handle, 0, error, TSMP_SETTING, TSMP_SETTING_SET_RESULT,
		    keys->id[0], keys->id[1]);
		tsmp_keys_free(parsed, translated);
		return 0;	/* sic: the rejected keys' room is not freed */
	}
	tsmp_send_word(handle, 0, 0, TSMP_SETTING, TSMP_SETTING_SET_RESULT, keys->id[0],
	    keys->id[1]);
	if (rejected_count != 0) {
		tsmp_send_word_bytes(handle, keys->id[0], 0, rejected_count, rejected_size,
		    rejected, TSMP_NOTIFY, TSMP_NOTIFY_REGISTRY);
	}
	free(rejected);
	return 0;
}

/*
 * The keys a host asks for by their names: the CP's own, or the registry's as the
 * target told them; 0xffff names: the boot parameters' bits.
 */
int
handlers_send_host_keys(int handle, struct tsmp_setting_names *request, bool alternate)
{
	unsigned int count = request->count;
	u_int32_t *prefixed = NULL;
	u_int32_t *own = NULL;
	void *keys = NULL;
	size_t size = 0;
	size_t prefixed_size = 0;
	size_t names_size = 0;
	unsigned int cached = 0;
	u_int32_t *names = NULL;
	int result;
	int found;

	if (count == TSMP_NAMES_BOOTPARAM) {
		found = deci_settings_bootparam_keys(&own, &size);
		keys = own;
		if (found != 0) {
			tsmp_send_setting_keys(handle, request->id[0], request->id[1], 0, found,
			    size, keys, alternate);
		}
	} else if (count != 0 && (names = tsmp_names_without_prefix(count, request->names,
	    request->size, &names_size)) == NULL) {
		tsmp_send_setting_keys(handle, request->id[0], request->id[1], ERROR_NO_MEMORY,
		    0, 0, NULL, alternate);
	} else if (count != 0 && (found = deci_settings_get(names, names_size, request->count,
	    &own, &size), keys = own, found) != 0) {
		tsmp_send_setting_keys(handle, request->id[0], request->id[1], 0, found, size,
		    keys, alternate);
	} else {
		result = settings_cache_get(0,
		    alternate ? SETTINGS_REGISTRY : SETTINGS_OVERRIDES, count, names, &keys,
		    &size, &cached);
		if (result != 0) {
			tsmp_send_setting_keys(handle, request->id[0], request->id[1],
			    handlers_settings_error(result), 0, 0, NULL, alternate);
		} else {
			prefixed = tsmp_keys_with_prefix(cached, (u_int32_t *)keys, size, 2,
			    &prefixed_size, false);
			tsmp_send_setting_keys_chunks(handle, request->id[0], request->id[1], 0,
			    cached, prefixed_size, (const char *)prefixed, 0, alternate);
		}
	}
	if (keys != NULL)
		free(keys);
	if (prefixed != NULL)
		free(prefixed);
	if (names != NULL)
		free(names);
	return 0;
}

int
handlers_send_keys(int handle, struct tsmp_setting_names *request, bool alternate)
{
	if (request->size > WAITING_ROOM) {
		tsmp_send_setting_keys(handle, request->id[0], request->id[1], ERROR_NO_MEMORY,
		    0, 0, NULL, alternate);
		return 0;
	}
	if (handle < 0)
		return handlers_send_host_keys(handle, request, alternate);
	return handlers_send_waiting(handle, request, alternate);
}

/* what the CP knows of itself is put with the kit's information */
void
handlers_put_cp_keys(void)
{
	u_int32_t key[CP_KEY_ROOM / sizeof(u_int32_t)];

	handlers_put_cp_key("CPID", key, main_get_cpid(), 16);
	handlers_put_cp_key("CP_SERIAL_ID", key, main_get_serial_id(), SERIAL_ID_SIZE);
	handlers_put_cp_key("ActivationKey", key, main_get_activation_key(), 20);
}

int
handle_tsmp_setting_names(int handle, struct tsmp_setting_names *request)
{
	return handlers_send_keys(handle, request, false);
}

int
handle_tsmp_setting_names_alternate(int handle, struct tsmp_setting_names *request)
{
	return handlers_send_keys(handle, request, true);
}
