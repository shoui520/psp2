/*
 * dfcpm: the DECI bridge between the hosts and the target. /sbin/init runs it in a
 * loop. It is started with the transports to use ("-h" for the hosts, "-t" for the
 * target, "-k" for the serial console), keeps what must outlive it in the boot loader's
 * environment ("dfcpm_...") and in /work, gives the target its boot parameters through
 * the system controller's test area, and shows what it does on the board's lights.
 */

#include <sys/types.h>
#include <sys/time.h>
#include <sys/wait.h>

#include <fcntl.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "battery.h"
#include "bootparam.h"
#include "cpupdate.h"
#include "datetime.h"
#include "deci_settings.h"
#include "gpio.h"
#include "handlers.h"
#include "hw_info.h"
#include "log.h"
#include "logbuf.h"
#include "main.h"
#include "nblenv.h"
#include "os.h"
#include "power.h"
#include "print.h"
#include "protocol.h"
#include "route.h"
#include "rtc.h"
#include "settings_cache.h"
#include "spi0.h"
#include "syscon.h"
#include "text.h"
#include "transport.h"

#define LOG_FILE_MAIN		0x1009

typedef void *(*thread_entry)(void *);

#define HANDLE_HOSTS		((int)0x80000000)

/* the bits of "/bootparam" main itself reads and sets */
#define BOOTPARAM_MEMORY_SIZE_SWITCH	128
#define BOOTPARAM_EMULATION_DOLCE	152
#define BOOTPARAM_DEVELOPMENT_MODE	159

/* where the words main puts in the boot parameters are */
#define BOOTPARAM_TIME		0
#define BOOTPARAM_VERSION	4
#define BOOTPARAM_SECONDS	8

#define BOOTPARAM_ROOM		0x100

#define ENV_EXPIRY_REMAIN	"dfcpm_expiry_remain"
#define ENV_EXPIRY_BASE		"dfcpm_expiry_remain_base"
#define ENV_HW_INFO		"dfcpm_hw_info"
#define ENV_RTC_DIFF		"dfcpm_rtc_diff"
#define ENV_RTC_DIFF_NEGATIVE	"dfcpm_rtc_diff_negative"
#define ENV_DL_RECOVERY		"dfcpm_dl_recovery_mode"
#define ENV_SETTINGS_DIRTY	"dfcpm_settings_cache_dirty"
#define ENV_AUTO_POWER_ON	"dfcpm_auto_power_on_target"
#define ENV_UNSET_COUNT		"dfcpm_bootparam_unset_count"
#define ENV_MODE_CHANGED	"dfcpm_mode_changed"
#define ENV_ON			"on"

#define FILE_SETTINGS		"/work/settings.bin"
#define FILE_UI			"/work/settings.xml"
#define FILE_SETTINGS_INFO	"/work/settings_info.bin"
#define FILE_EVENT_LOG		"/work/eventlog_NPXS19999.xml"
#define EVENT_LOG_TITLE		"NPXS19999"
#define EVENT_LOG_TITLE_AT	15	/* where the title is in the file's path */
#define EVENT_LOG_TITLE_SIZE	9

#define LIGHT_HEARTBEAT		"/proc/sce_gpio/F0014"
#define LIGHT_HOST		"/proc/sce_gpio/F0015"
#define LIGHT_TARGET		"/proc/sce_gpio/F0016"
#define LIGHT_FOURTH		"/proc/sce_gpio/F0017"
#define BOARD_SWITCHES		"/proc/sce_gpio/F0029"
#define LEVEL_HIGH		"1\n"
#define LEVEL_LOW		"0\n"

/* the switches' bits */
#define SWITCH_NO_SDIO_NUMBER	8	/* and the status told every five seconds */
#define SWITCH_THIRD		4
#define SWITCH_SECOND		2

/* what the board's controller is told */
#define BOARD_STATUS		21
#define BOARD_UPDATE_LIGHT	22

#define STATUS_RUNNING		0x82
#define STATUS_TIMER		0x04	/* the controller's timer is to be used */
#define STATUS_USB_POWERED	0x20
#define STATUS_UPDATING		0x40
#define STATUS_RESTARTING	0x80

#define UPDATE_LIGHT_OFF	0x00
#define UPDATE_LIGHT_DIM	0x40
#define UPDATE_LIGHT_ON		0x60

#define CONTROLLER_TIMER_VERSION 98	/* the controller's versions above it have the timer */
#define BOARD_ID_SYSCON_DIRECT	2	/* boards up to it give the boot parameters at once */

#define HOST_PORT		8541
#define TARGET_PORT		8542
#define HOST_ID			0x100000
#define TARGET_ID		0x10000
#define TARGET_ID_DEVICE	0x110000

#define TTY_BUFFER_SIZE		0x800
#define TTY_FLUSH_AT		0x400
#define PRINT_PREFIX_SIZE	4
#define PRINT_LINE_MAX		0x400
#define COMMAND_ROOM		0x400

#define LIGHT_STEPS		16
#define LIGHT_STEP_MICROSECONDS	125000
#define POLL_MICROSECONDS	100000

#define CP_VERSION		0x03100000
#define CPUP_VERSION		0x01000700
#define BUILD_DIGITS_AT		5

const char *cpid_names[4] = {
	"dfcpm_cp_id_0", "dfcpm_cp_id_1", "dfcpm_cp_id_2", "dfcpm_cp_id_3"
};
const char *activation_key_names[5] = {
	"dfcpm_activation_key_0", "dfcpm_activation_key_1", "dfcpm_activation_key_2",
	"dfcpm_activation_key_3", "dfcpm_activation_key_4"
};
static const char *serial_path = "/dev/ttyS1";
static int status_seconds = 5;		/* the status is told again after them */
static char target_is_sdio = 1;
static char usbdirect = 1;
static char timer_en = 1;
static volatile int target_state = MAIN_TARGET_DOWN;
static int target_state_before = MAIN_TARGET_DOWN;
static int hw_info = -1;
static char print_line_start = 1;

static char settings_dirty;
static int host_port;
static int target_port;
static int serial_port;
static struct text_transport target;
static struct text_transport host;
static struct text_transport serial;
static char host_light;
static int target_links;
static char shell;
static char force_shell;
static char switch_third;
static char switch_second;
static char development_mode;
static char emulation_dolce;
static u_int32_t cpid[4];
static char serial_id[128];
static union {
	u_int32_t words[5];
	u_int8_t bytes[20];
} activation_key;
static char target_is_tcp;
static int status;
static char controller_has_timer;
static char settings_loaded;		/* the files in /work are the cache's */
static char log_via_cttyp;
static char log_via_nttyp;
static pthread_mutex_t print_mutex;
static char updating;
static char default_bootparam[BOOTPARAM_ROOM];
static u_int8_t bootparam[BOOTPARAM_SIZE];
static char bootparam_pending;		/* set while the controller cannot take them */
static char bootparam_given;
static char bootparam_wanted;
static pthread_mutex_t bootparam_mutex;
static unsigned int bootparam_time;
static unsigned int bootparam_seconds;
static int bootparam_unset_count;
static int test_area_words;		/* a bit for each word of the test area not 0 */
static pthread_t light_thread;
static pthread_t bootparam_thread;
static pthread_t versions_thread;
static u_int8_t tty_bytes[TTY_BUFFER_SIZE];	/* the serial console's, until a line end */
static unsigned int tty_start;
static unsigned int tty_end;
static u_int8_t status_told;
static struct timeval status_time;

/* the on and off of the heartbeat light, an eighth of a second each */
static const char light_pattern[LIGHT_STEPS] = {
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0
};

static inline u_int32_t
get_word(const u_int8_t *bytes)
{
	return bytes[0] | bytes[1] << 8 | bytes[2] << 16 | bytes[3] << 24;
}

/* what the board's controller is told dfcpm is doing */
static inline u_int8_t
status_byte(void)
{
	u_int8_t byte;

	if (timer_en && controller_has_timer)
		byte = STATUS_RUNNING | STATUS_TIMER;
	else
		byte = STATUS_RUNNING;
	if (usbdirect && power_is_on() == 1)
		byte |= STATUS_USB_POWERED;
	if (updating)
		byte |= STATUS_UPDATING;
	return byte;
}

/* the light of the hosts' connection */
static inline void
show_host(int on)
{
	if ((u_int8_t)host_light == on)
		return;
	gpio_write(LIGHT_HOST, on ? LEVEL_HIGH : LEVEL_LOW);
	host_light = on;
}

/* the settings' files are another mode's: they go */
static inline void
forget_settings(void)
{
	settings_loaded = 0;
	unlink(FILE_SETTINGS);
	unlink(FILE_UI);
	unlink(FILE_EVENT_LOG);
	nblenv_set(ENV_MODE_CHANGED, NULL);
}

void
main_bootparam_put_word(unsigned int offset, u_int32_t word)
{
	bootparam[offset] = word;
	bootparam[offset + 1] = word >> 8;
	bootparam[offset + 2] = word >> 16;
	bootparam[offset + 3] = word >> 24;
}

/* the CP's version as the boot parameters have it: a digit of it to each four bits */
u_int32_t
main_pack_version(int board_id, int board_class, unsigned int version)
{
	return (version >> 12 & 0xf000) | (version >> 8 & 0xf00) | (version & 0xf) |
	    (version >> 4 & 0xf0) | board_class << 24 | board_id << 16;
}

int
main_bootparam_bit(unsigned int bit)
{
	return bootparam[bit >> 3] >> (bit & 7) & 1;
}

void
main_nothing(void)
{
}

void
main_nothing_more(void)
{
}

int
main_zero(void)
{
	return 0;
}

const void *
main_get_bootparam(void)
{
	return default_bootparam;
}

void
main_set_usbdirect(int on)
{
	usbdirect = on;
}

int
main_set_log_via_cttyp(int on)
{
	log_via_cttyp = on;
	return 0;
}

int
main_set_log_via_nttyp(int on)
{
	log_via_nttyp = on;
	return 0;
}

int
main_get_log_via_nttyp(void)
{
	return log_via_nttyp;
}

int
main_is_development_mode(void)
{
	return development_mode;
}

const void *
main_get_cpid(void)
{
	return cpid;
}

const void *
main_get_serial_id(void)
{
	return serial_id;
}

const void *
main_get_activation_key(void)
{
	return &activation_key;
}

/* how often the boot parameters were found unset, and the test area's words not 0 */
u_int32_t
main_get_bootparam_status(void)
{
	return (bootparam_unset_count & 0xffff) | test_area_words << 16;
}

int
main_target_down(void)
{
	return target_state & MAIN_TARGET_DOWN;
}

int
main_get_status(void)
{
	return status;
}

int
main_zero_more(void)
{
	return 0;
}

void
main_before_restart(void)
{
}

int
main_set_timer_en(int on)
{
	timer_en = 1;		/* sic: whatever is asked */
	return 0;
}

int
main_put_tty_line(const char *line)
{
	return 0;
}

int
main_save_settings_info(void)
{
	char text[LOG_LINE_SIZE];
	void *bytes = NULL;
	size_t size = 0;
	int result;
	int file;

	result = settings_cache_save_info(0, &bytes, &size);
	if (result != 0)
		return -1;
	file = open(FILE_SETTINGS_INFO, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (file < 0) {
		log_code(text, LOG_FILE_MAIN, 2571);
		return -1;
	}
	write(file, bytes, size);
	close(file);
	free(bytes);
	sync();
	return result;
}

int
main_get_expiry(int *remain, int *base)
{
	*remain = nblenv_get_hex(ENV_EXPIRY_REMAIN);
	*base = nblenv_get_hex(ENV_EXPIRY_BASE);
	return *base;
}

/* what the kit is: its CPID, serial number and activation key, 0xff where not kept */
int
main_read_ids(void)
{
	memset(cpid, 0xff, sizeof(cpid));
	cpid[0] = nblenv_get_hex(cpid_names[0]);
	cpid[1] = nblenv_get_hex(cpid_names[1]);
	cpid[2] = nblenv_get_hex(cpid_names[2]);
	cpid[3] = nblenv_get_hex(cpid_names[3]);
	memset(serial_id, 0xff, sizeof(serial_id));
	nblenv_get("SERIAL_ID", serial_id, sizeof(serial_id));
	memset(&activation_key, 0xff, sizeof(activation_key));
	activation_key.words[0] = nblenv_get_hex(activation_key_names[0]);
	activation_key.words[1] = nblenv_get_hex(activation_key_names[1]);
	activation_key.words[2] = nblenv_get_hex(activation_key_names[2]);
	activation_key.words[3] = nblenv_get_hex(activation_key_names[3]);
	activation_key.words[4] = nblenv_get_hex(activation_key_names[4]);
	hw_info = nblenv_get_hex(ENV_HW_INFO);
	return 0;
}

bool
main_get_dl_recovery(void)
{
	return nblenv_get(ENV_DL_RECOVERY, NULL, 0) > 0;
}

bool
main_get_settings_dirty(void)
{
	return nblenv_get(ENV_SETTINGS_DIRTY, NULL, 0) > 0;
}

bool
main_get_auto_power_on(void)
{
	return nblenv_get(ENV_AUTO_POWER_ON, NULL, 0) > 0;
}

int
main_env_get(const char *name, char *text, int size)
{
	return nblenv_get(name, text, size);
}

bool
main_get_mode_changed(void)
{
	return nblenv_get(ENV_MODE_CHANGED, NULL, 0) > 0;
}

/* the seconds the kit stays activated, and when that was said */
int
main_set_expiry(int seconds)
{
	unsigned int now = 0;

	datetime_now(&now);
	nblenv_set_hex(ENV_EXPIRY_REMAIN, seconds);
	return nblenv_set_hex(ENV_EXPIRY_BASE, now);
}

int
main_set_hw_info(int info)
{
	hw_info = info;
	return nblenv_set_hex(ENV_HW_INFO, info);
}

int
main_save_rtc_difference(void)
{
	unsigned int difference = 0;
	int negative = 0;

	rtc_get_difference(&difference, &negative);
	nblenv_set_hex(ENV_RTC_DIFF, difference);
	return nblenv_set_hex(ENV_RTC_DIFF_NEGATIVE, negative);
}

int
main_set_dl_recovery(int on)
{
	return nblenv_set(ENV_DL_RECOVERY, on ? ENV_ON : NULL);
}

int
main_env_set(const char *name, const char *text)
{
	return nblenv_set(name, text);
}

int
main_set_mode_changed(int on)
{
	return nblenv_set(ENV_MODE_CHANGED, on ? ENV_ON : NULL);
}

int
main_clear_cache(int all)
{
	settings_loaded = 0;
	unlink(FILE_SETTINGS);
	unlink(FILE_UI);
	if (all)
		unlink(FILE_SETTINGS_INFO);
	unlink(FILE_EVENT_LOG);
	return 0;
}

/*
 * Before the target is started its test area is read: a bit is kept for each of its
 * words that is not 0, and boot parameters that were given and are all 0 again are
 * counted as unset.
 */
int
main_before_start(void)
{
	u_int16_t area[BOOTPARAM_SIZE / sizeof(u_int16_t)];
	bool clear = true;
	int words = 0;
	unsigned int index;

	if (syscon_read_test_area((u_int8_t *)area) != 0)
		return 0;
	for (index = 0; index < sizeof(area) / sizeof(area[0]); index++) {
		if (area[index] != 0) {
			words |= 0x8000 >> index;
			clear = false;
		}
	}
	if (clear && bootparam_given) {
		bootparam_unset_count++;
		bootparam_given = 0;
		nblenv_set_hex(ENV_UNSET_COUNT, bootparam_unset_count);
	}
	test_area_words = words;
	return 1;
}

/* the power is about to change: a stop is refused while the controller is stopped */
int
main_power_changing(int stopping)
{
	char text[LOG_LINE_SIZE];
	int result;

	if (stopping == 0) {
		log_code(text, LOG_FILE_MAIN, 2011);
		return 0;
	}
	result = -1;
	if (stopping == 1) {
		log_code(text, LOG_FILE_MAIN, 2016);
		result = hw_info_is_stopped();
		if (result != 0) {
			log_code(text, LOG_FILE_MAIN, 2023);
			return -1;
		}
	}
	return result;
}

int
main_serial_event(int handle, int event)
{
	handlers_transport_event(handle, event, 0x8000000);
	return 0;
}

/* the log ring has a new line: it is sent on unless the CP is about to restart */
void
main_log_notify(void)
{
	int phase = handlers_get_restart_phase(0);

	if (phase == RESTART_NONE || phase == RESTART_WAITING)
		handlers_send_log();
}

int
main_tty_term(void)
{
	return pthread_mutex_destroy(&print_mutex);
}

void
main_sleep_forever(void)
{
	for (;;)
		sleep(1);
}

int
main_update_target_down(void)
{
	int state = hw_info_target_down();

	target_state = state;
	return state;
}

/*
 * "-t" and "-h" give the target's and the hosts' transports (TCP on this machine when
 * not given), "-k" the serial console's device.
 */
bool
main_parse_arguments(int argc, char **argv)
{
	const char *argument;
	int left;

	host.kind = TRANSPORT_TCP;
	memcpy(host.name, "localhost", sizeof("localhost"));
	host.port = HOST_PORT;
	host.entry = tcp_entry;
	target.kind = TRANSPORT_TCP;
	memcpy(target.name, "localhost", sizeof("localhost"));
	target.port = TARGET_PORT;
	target.entry = tcp_entry;
	left = argc - 1;
	argv++;
	while (left > 0) {
		argument = argv[0];
		if (strcmp("-t", argument) == 0 && left != 1) {
			text_parse_transport(argv[1], &target);
			left--;
			argv++;
		} else if (strcmp("-h", argument) == 0 && left != 1) {
			text_parse_transport(argv[1], &host);
			left--;
			argv++;
		} else if (strcmp("-k", argument) == 0 && left != 1) {
			/* sic: the device is an argument next, and the last is not seen */
			argv++;
			serial_path = argv[0];
			left -= 2;
			continue;
		} else if (strcmp("--shell", argument) == 0) {
			shell = 1;
		} else if (strcmp("--force-shell", argument) == 0) {
			shell = 1;
			force_shell = 1;
		}
		argv++;
		left--;
	}
	target_is_tcp = target.kind == TRANSPORT_TCP;
	target_is_sdio = target.kind == TRANSPORT_SDIO;
	return target_is_sdio;
}

/* a byte from the serial console: its lines go on as the target's output */
void
main_serial_byte(u_int8_t *byte)
{
	unsigned int index = tty_end;

	tty_bytes[index] = *byte;
	tty_end = index + 1;
	if (tty_end >= TTY_FLUSH_AT) {
		handlers_put_tty(&tty_bytes[tty_start], tty_end - tty_start);
		tty_start = 0;
		tty_end = 0;
	} else if (tty_bytes[index] == '\n') {
		handlers_put_tty(&tty_bytes[tty_start], index - tty_start + 1);
		tty_start = tty_end;
	}
}

/* what dfcpm prints goes on as output too, each line marked as the CP's */
void
main_print_hook(const char *string, int length)
{
	char line[PRINT_LINE_MAX + 1];

	if (pthread_mutex_trylock(&print_mutex) != 0)
		return;
	if (print_line_start) {
		line[0] = '[';
		line[1] = 'C';
		line[2] = 'P';
		line[3] = ']';
		strncpy(&line[PRINT_PREFIX_SIZE], string, PRINT_LINE_MAX - PRINT_PREFIX_SIZE);
		handlers_put_tty(line, length <= PRINT_LINE_MAX - PRINT_PREFIX_SIZE ?
		    length + PRINT_PREFIX_SIZE : PRINT_LINE_MAX);
	} else {
		handlers_put_tty(string, length);
	}
	print_line_start = string[length - 1] == '\n';
	pthread_mutex_unlock(&print_mutex);
}

int
main_tty_init(void)
{
	print_set_hook(main_print_hook);
	pthread_mutex_init(&print_mutex, NULL);
	return 0;
}

/* the boot parameters dfcpm starts with: development mode, and what was kept */
int
main_bootparam_init(void)
{
	int result;
	int count;

	memset(default_bootparam, 0, BOOTPARAM_SIZE);
	default_bootparam[BOOTPARAM_DEVELOPMENT_MODE / 8] |=
	    1 << BOOTPARAM_DEVELOPMENT_MODE % 8;
	default_bootparam[BOOTPARAM_MEMORY_SIZE_SWITCH / 8] |=
	    1 << BOOTPARAM_MEMORY_SIZE_SWITCH % 8;
	memcpy(bootparam, default_bootparam, BOOTPARAM_SIZE);
	count = nblenv_get_hex(ENV_UNSET_COUNT);
	bootparam_unset_count = count == -1 ? 0 : count;
	result = deci_settings_read_bootparam(bootparam);
	emulation_dolce = bootparam[BOOTPARAM_EMULATION_DOLCE / 8] & 1;
	return result;
}

/* whether the span after the start has not passed yet */
bool
main_is_before(const struct timeval *start, const struct timeval *span)
{
	struct timeval now;
	long microseconds;
	long seconds;

	gettimeofday(&now, NULL);
	microseconds = start->tv_usec + span->tv_usec;
	seconds = start->tv_sec + span->tv_sec;
	if (microseconds > 1000000) {
		seconds++;
		microseconds -= 1000000;
	}
	if (seconds > now.tv_sec)
		return true;
	if (now.tv_sec == seconds)
		return microseconds >= now.tv_usec;
	return false;
}

int
main_update_hw_info(void)
{
	return hw_info_update();
}

/* started first: the board's controller and the target's are opened beside the rest */
void *
main_syscon_thread(void *argument)
{
	spi0_init();
	syscon_init();
	syscon_open(1);
	pthread_exit(NULL);
}

int
main_set_activation_key(const void *key)
{
	memcpy(&activation_key, key, sizeof(activation_key));
	nblenv_set_hex(activation_key_names[0], get_word(&activation_key.bytes[0]));
	nblenv_set_hex(activation_key_names[1], get_word(&activation_key.bytes[4]));
	nblenv_set_hex(activation_key_names[2], get_word(&activation_key.bytes[8]));
	nblenv_set_hex(activation_key_names[3], get_word(&activation_key.bytes[12]));
	return nblenv_set_hex(activation_key_names[4], get_word(&activation_key.bytes[16]));
}

/* the CP's versions are read once here, for cpupdate to have them */
void *
main_versions_thread(void *argument)
{
	cpupdate_get_versions(NULL, NULL, NULL, NULL, false);
	pthread_exit(NULL);
}

int
main_save_event_log(const char *name, const void *bytes, size_t size)
{
	char text[LOG_LINE_SIZE];
	char path[32] = { 0 };
	int file;

	memcpy(path, FILE_EVENT_LOG, sizeof(FILE_EVENT_LOG));
	memcpy(&path[EVENT_LOG_TITLE_AT], name, EVENT_LOG_TITLE_SIZE);
	log_code(text, LOG_FILE_MAIN, 2522);
	file = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (file < 0) {
		log_code(text, LOG_FILE_MAIN, 2528);
		return -1;
	}
	write(file, bytes, size);
	close(file);
	return 0;
}

int
main_copy_bootparam(void *bytes)
{
	pthread_mutex_lock(&bootparam_mutex);
	memcpy(bytes, bootparam, BOOTPARAM_SIZE);
	return pthread_mutex_unlock(&bootparam_mutex);
}

int
main_event_ignored(void)
{
	return 0;
}

int
main_start_bootparam_thread(void)
{
	pthread_create(&bootparam_thread, NULL, (thread_entry)main_bootparam_thread, NULL);
	return 0;
}

int
main_start_light_thread(void)
{
	pthread_create(&light_thread, NULL, main_light_thread, NULL);
	return 0;
}

/*
 * The boot parameters are given to the target's controller, which keeps them in its
 * test area: with the time, the CP's version and the clock's seconds in their first
 * words.
 */
int
main_send_bootparam(int fresh)
{
	char text[LOG_LINE_SIZE];
	unsigned int version;
	int board_class;
	int board_id;
	int result;

	log_code(text, LOG_FILE_MAIN, 326);
	if (fresh || bootparam_time == 0 || bootparam_seconds == 0) {
		rtc_get_time(&bootparam_time);
		rtc_get_seconds(&bootparam_seconds);
	}
	main_bootparam_put_word(BOOTPARAM_TIME, bootparam_time);
	main_bootparam_put_word(BOOTPARAM_SECONDS, bootparam_seconds);
	board_id = hw_info_board_id();
	board_class = hw_info_board_class();
	version = 0;
	cpupdate_get_versions(NULL, NULL, (int *)&version, NULL, false);
	main_bootparam_put_word(BOOTPARAM_VERSION,
	    main_pack_version(board_id, board_class, version));
	if (hw_info_is_stopped())
		return -1;
	result = syscon_write_test_area(bootparam);
	if (result != 0) {
		log_line(LOG_FILE_MAIN, 399, "%08x %08x\n", result);
	} else {
		bootparam_given = 1;
		log_code(text, LOG_FILE_MAIN, 406);
	}
	return result;
}

/* the target was reset: it gets its boot parameters again, with the time of now */
int
main_after_reset(void)
{
	pthread_mutex_lock(&bootparam_mutex);
	bootparam_given = 0;
	usleep(POLL_MICROSECONDS);
	if (main_send_bootparam(1) == 0)
		bootparam_pending = 0;
	return pthread_mutex_unlock(&bootparam_mutex);
}

/* boot parameters that could not be given are, once the target is there */
void
main_bootparam_thread(void *argument)
{
	for (;;) {
		if (!(target_state & MAIN_TARGET_DOWN)) {
			pthread_mutex_lock(&bootparam_mutex);
			if (bootparam_pending)
				bootparam_wanted = 1;
			if (bootparam_wanted && main_send_bootparam(0) == 0) {
				bootparam_pending = 0;
				bootparam_wanted = 0;
			}
			pthread_mutex_unlock(&bootparam_mutex);
		}
		usleep(POLL_MICROSECONDS);
	}
}

int
main_load_event_log(const char *name, void **bytes, size_t *size)
{
	char text[LOG_LINE_SIZE];
	char path[32] = { 0 };
	long length;
	ssize_t got;
	void *data;
	int file;

	memcpy(path, FILE_EVENT_LOG, sizeof(FILE_EVENT_LOG));
	memcpy(&path[EVENT_LOG_TITLE_AT], name, EVENT_LOG_TITLE_SIZE);
	log_code(text, LOG_FILE_MAIN, 2474);
	file = open(path, O_RDONLY, 0);
	if (file < 0) {
		log_code(text, LOG_FILE_MAIN, 2477);
		return -1;
	}
	length = lseek(file, 0, SEEK_END);
	lseek(file, 0, SEEK_SET);
	if (length == 0 || (data = malloc(length)) == NULL) {
		log_code(text, LOG_FILE_MAIN, 2485);
		close(file);
		return -1;
	}
	got = read(file, data, length);
	close(file);
	if (got != length) {
		free(data);
		return -1;
	}
	*bytes = data;
	*size = length;
	close(file);		/* sic: a second time */
	return 0;
}

int
main_load_event_log_default(void **bytes, size_t *size, u_int32_t *more)
{
	int result = main_load_event_log(EVENT_LOG_TITLE, bytes, size);

	if (result == 0)
		*more = 1;
	return result;
}

/* a whole file, in bytes the caller frees */
int
main_read_file(const char *path, void **bytes, size_t *size)
{
	long length;
	ssize_t got;
	void *data;
	int file;

	file = open(path, O_RDONLY, 0);
	if (file < 0)
		return -1;
	length = lseek(file, 0, SEEK_END);
	lseek(file, 0, SEEK_SET);
	if (length == 0 || (data = malloc(length)) == NULL) {
		close(file);
		return -1;
	}
	got = read(file, data, length);
	close(file);
	if (got == length) {
		*bytes = data;
		*size = length;
		return 0;
	}
	free(data);
	return -1;
}

int
main_load_settings_info(void)
{
	void *bytes = NULL;
	size_t size = 0;
	int result;

	if (main_read_file(FILE_SETTINGS_INFO, &bytes, &size) != 0)
		return -1;
	result = settings_cache_load_info(0, (char *)bytes, size);
	free(bytes);
	return result != 0 ? -1 : 0;
}

/* whether the target is started by itself the next time dfcpm starts */
int
main_set_auto_power_on(int on)
{
	log_line(LOG_FILE_MAIN, 2174, "%08x %08x\n", on);
	return nblenv_set(ENV_AUTO_POWER_ON, on ? ENV_ON : NULL);
}

/* the clock: the difference kept is given to it, and the system's time set from it */
int
main_rtc_init(void)
{
	unsigned int now;
	int difference;
	int negative;

	difference = nblenv_get_hex(ENV_RTC_DIFF);
	negative = nblenv_get_hex(ENV_RTC_DIFF_NEGATIVE);
	if (difference == -1 || negative == -1) {
		negative = 0;
		difference = 0;
	}
	rtc_init(difference, negative);
	now = 0;
	rtc_get_time(&now);
	rtc_set_system_time(now);
	log_line(LOG_FILE_MAIN, 767, "%08x %08x %08x\n", difference, negative);

	struct datetime datetime;
	unsigned int seconds = 0;

	rtc_read(&datetime);
	rtc_get_seconds(&seconds);
	rtc_get_datetime(&datetime);
	return rtc_get_time(&seconds);
}

void *
main_rtc_thread(void *argument)
{
	main_rtc_init();
	pthread_exit(NULL);
}

/* whether the cache has what its files do not: kept, for a run that ends before saving */
void
main_set_settings_dirty(int dirty)
{
	if ((u_int8_t)settings_dirty == dirty)
		return;
	log_line(LOG_FILE_MAIN, 2193, "%08x %08x\n", dirty);
	nblenv_set(ENV_SETTINGS_DIRTY, dirty ? ENV_ON : NULL);
	settings_dirty = dirty;
}

/* the cache is written to its files in /work, when it differs from them */
int
main_save_settings(void)
{
	char text[LOG_LINE_SIZE];
	void *bytes;
	size_t size;
	int file;

	if (!settings_loaded || !settings_cache_is_dirty(0))
		return 0;
	log_code(text, LOG_FILE_MAIN, 2392);
	main_save_settings_info();
	bytes = NULL;
	size = 0;
	if (settings_cache_save(0, &bytes, &size) != 0)
		return -1;
	file = open(FILE_SETTINGS, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (file < 0) {
		log_code(text, LOG_FILE_MAIN, 2406);
		return -1;
	}
	write(file, bytes, size);
	close(file);
	free(bytes);
	bytes = NULL;
	size = 0;
	if (settings_cache_get_ui_file(0, &bytes, &size) != 0)
		return -1;
	file = open(FILE_UI, O_WRONLY | O_CREAT | O_TRUNC, 0644);
	if (file < 0) {
		log_code(text, LOG_FILE_MAIN, 2426);
		return -1;
	}
	write(file, bytes, size);
	close(file);
	free(bytes);
	main_set_settings_dirty(0);
	sync();
	return 0;
}

int
main_enable_settings_save(void)
{
	settings_loaded = 1;
	return main_save_settings();
}

/*
 * A connection of the hosts' or the target's transport opened or closed: the board's
 * lights show it, and the settings are saved when a host leaves.
 */
int
main_link_event(int handle, int event)
{
	int before;

	if (event != TRANSPORT_EVENT_CLOSED && event != TRANSPORT_EVENT_OPENED) {
		handlers_transport_event(handle, event, 0);
		return 0;
	}
	log_line(LOG_FILE_MAIN, 1751, "%08x %08x %08x\n", handle, event);
	if (handle < 0) {
		if (event == TRANSPORT_EVENT_CLOSED)
			main_save_settings();
		show_host(event);
	} else {
		before = target_links;
		target_links += event ? 1 : -1;
		if (before == 0 || target_links == 0)
			gpio_write(LIGHT_TARGET, before == 0 ? LEVEL_HIGH : LEVEL_LOW);
	}
	handlers_transport_event(handle, event, 1);
	return 0;
}

/* the versions of what runs here, in the log */
int
main_log_versions(void)
{
	char text[LOG_LINE_SIZE];
	char build[14];
	int board_id;
	int firmware;
	int recovery;
	int boot_bank;
	int active_bank;

	cpupdate_get_versions(NULL, &board_id, &firmware, &recovery, false);
	boot_bank = 0;
	active_bank = 0;
	cpupdate_get_banks(&boot_bank, &active_bank);
	strcpy(build, "0000000087936");
	log_line(LOG_FILE_MAIN, 1929, "%08x %08x %s %08x %08x %08x %08x %08x\n", CP_VERSION,
	    &build[BUILD_DIGITS_AT], firmware, board_id, CPUP_VERSION, boot_bank, active_bank);
	log_code(text, LOG_FILE_MAIN, 1930);
	return 0;
}

/* the cache is filled from its files, unless it was left with more than they have */
int
main_load_settings(void)
{
	void *bytes;
	size_t size;
	int result;

	if (main_get_settings_dirty())
		return -1;
	settings_cache_set_loading(0, 1);
	size = 0;
	bytes = NULL;
	if (main_read_file(FILE_SETTINGS, &bytes, &size) != 0)
		return -1;
	result = settings_cache_load(0, (char *)bytes, size);
	free(bytes);
	if (result != 0)
		return -1;
	size = 0;
	bytes = NULL;
	if (main_read_file(FILE_UI, &bytes, &size) != 0)
		return -1;
	result = settings_cache_set_ui_file(0, bytes, size);
	free(bytes);
	if (result != 0)
		return -1;
	settings_cache_set_loading(0, 0);
	main_set_settings_dirty(0);
	settings_loaded = 1;
	return 0;
}

u_int32_t
main_get_setting(int which)
{
	u_int32_t value;

	switch (which) {
	case MAIN_USBDIRECT:
		value = (u_int8_t)usbdirect;
		break;
	case MAIN_LOG_VIA_CTTYP:
		value = (u_int8_t)log_via_cttyp;
		break;
	case MAIN_LOG_VIA_NTTYP:
		value = (u_int8_t)log_via_nttyp;
		break;
	case MAIN_TIMER_EN:
		value = (u_int8_t)timer_en;
		break;
	case MAIN_DL_RECOVERY:
		value = main_get_dl_recovery();
		break;
	case MAIN_BOOTPARAM_STATUS:
		value = main_get_bootparam_status();
		break;
	default:
		value = 0;
		break;
	}
	return value;
}

/*
 * Whether the target is there and whether the CP is being updated, looked at eight
 * times a second: the board's controller is told when an update starts and ends and
 * shown its light, and the target's controller is let go of while the target is away.
 */
void
main_update_state(int light)
{
	char text[LOG_LINE_SIZE];
	u_int8_t update_light;
	u_int8_t status_now;
	int state;

	state = hw_info_target_down();
	switch (handlers_get_update_phase()) {
	case UPDATE_TRANSFERRING:
	case UPDATE_TRANSFERRED:
	case UPDATE_UPDATING:
	case UPDATE_DONE:
	case UPDATE_FAILED:
		state |= MAIN_TARGET_UPDATING;
		break;
	}
	target_state = state;
	update_light = UPDATE_LIGHT_OFF;
	switch (target_state) {
	case MAIN_TARGET_UPDATING:
		update_light = light ? UPDATE_LIGHT_ON : UPDATE_LIGHT_DIM;
		break;
	case MAIN_TARGET_UPDATING | MAIN_TARGET_DOWN:
		update_light = light ? UPDATE_LIGHT_ON : UPDATE_LIGHT_OFF;
		break;
	}
	if (target_state != target_state_before && (target_state & MAIN_TARGET_UPDATING)) {
		updating = 1;
		status_now = status_byte();
		spi0_tell(&status_now, 1, BOARD_STATUS);
	}
	if (target_state & MAIN_TARGET_UPDATING)
		spi0_tell(&update_light, 1, BOARD_UPDATE_LIGHT);
	if (target_state != target_state_before &&
	    (target_state_before & MAIN_TARGET_UPDATING)) {
		updating = 0;
		status_now = status_byte();
		spi0_tell(&status_now, 1, BOARD_STATUS);
	}
	if (!(target_state & MAIN_TARGET_DOWN) && (target_state_before & MAIN_TARGET_DOWN)) {
		log_code(text, LOG_FILE_MAIN, 712);
		syscon_set_enabled(true);
		if ((unsigned int)hw_info_board_id() > BOARD_ID_SYSCON_DIRECT) {
			log_code(text, LOG_FILE_MAIN, 725);
			sleep(1);
			bootparam_wanted = 1;
		}
	} else if ((target_state & MAIN_TARGET_DOWN) &&
	    !(target_state_before & MAIN_TARGET_DOWN)) {
		log_code(text, LOG_FILE_MAIN, 732);
		syscon_set_enabled(false);
	}
	target_state_before = target_state;
}

/*
 * The status is told when it changed, or when it was last told long enough ago: 0 then,
 * and the count and one otherwise.
 */
int
main_tell_status(int count)
{
	u_int8_t byte = status_byte();
	struct timeval now = { 0, 0 };

	gettimeofday(&now, NULL);
	if ((now.tv_sec < status_time.tv_sec ||
	    now.tv_sec < status_time.tv_sec + status_seconds) && status_told == byte)
		return count + 1;
	spi0_tell(&byte, 1, BOARD_STATUS);
	status_told = byte;
	status_time.tv_sec = now.tv_sec;
	status_time.tv_usec = now.tv_usec;
	return 0;
}

void
main_print_uptime(void)
{
	char line[COMMAND_ROOM];
	int count;
	char **arguments;
	pid_t child;

	child = fork();
	if (child != 0) {
		waitpid(child, &count, 0);
		return;
	}
	strncpy(line, "/bin/cat /proc/uptime", sizeof(line));
	os_split_arguments(&count, &arguments, line, NULL);
	execvp(arguments[0], arguments);
	print(0, "N/A\n");
}

/*
 * The power's state changed. When the target leaves the running state the settings are
 * saved, and when it is off and its mode was changed meanwhile, their files go.
 */
void
main_state_changed(unsigned int state, unsigned int before)
{
	int status_now = power_state_status(state);
	int status_before = power_state_status(before);

	if (!((before == POWER_STATE_RESUMING || before == POWER_STATE_STARTING) &&
	    state == POWER_STATE_OFF) && status_now == status_before)
		return;
	if (status_before == POWER_STATUS_ON) {
		if (status_now == POWER_STATUS_OFF || status_now == POWER_STATUS_SUSPENDED)
			main_save_settings();
		if (status_now == POWER_STATUS_OFF && main_get_mode_changed())
			forget_settings();
	}
	handlers_power_changed(state, before);
}

/*
 * New boot parameters. A change of the emulated platform changes the battery the target
 * is shown and makes the settings' files those of another mode; the controller is given
 * the parameters at once where the board lets it, and by the thread otherwise.
 */
int
main_set_bootparam(const void *bytes)
{
	unsigned int board_id = hw_info_board_id();

	pthread_mutex_lock(&bootparam_mutex);
	memcpy(bootparam, bytes, BOOTPARAM_SIZE);
	development_mode = bootparam[BOOTPARAM_DEVELOPMENT_MODE / 8] >> 7;
	log_line(LOG_FILE_MAIN, 1964, "%08x %08x\n", (u_int8_t)development_mode);
	if (emulation_dolce != (bootparam[BOOTPARAM_EMULATION_DOLCE / 8] & 1)) {
		emulation_dolce = bootparam[BOOTPARAM_EMULATION_DOLCE / 8] & 1;
		if (emulation_dolce)
			battery_force(true, 0);
		else
			battery_unlock();
		if (power_get_status() == POWER_STATUS_OFF)
			forget_settings();
		else
			nblenv_set(ENV_MODE_CHANGED, ENV_ON);
	}
	if (board_id > BOARD_ID_SYSCON_DIRECT) {
		bootparam_pending = 1;
	} else {
		main_send_bootparam(0);
		bootparam_pending = 0;
	}
	return pthread_mutex_unlock(&bootparam_mutex);
}

int
main_run(int argc, char **argv)
{
	char text[LOG_LINE_SIZE];
	pthread_t rtc_thread;
	unsigned int nodes;
	size_t length;
	int file;

	os_init(1);
	print_init("dfcpm", 0x200000);
	logbuf_init(2048, main_log_notify);
	pthread_mutex_init(&bootparam_mutex, NULL);
	{
		pthread_t syscon_thread;

		pthread_create(&syscon_thread, NULL, main_syscon_thread, NULL);
		main_parse_arguments(argc, argv);
		main_read_ids();
		pthread_join(syscon_thread, NULL);
	}
	pthread_create(&rtc_thread, NULL, main_rtc_thread, NULL);
	main_bootparam_init();
	hw_info_init(hw_info);
	main_update_target_down();
	pthread_create(&versions_thread, NULL, main_versions_thread, NULL);
	power_init(hw_info_board_id(), target_is_tcp, target_is_sdio, 1);
	pthread_join(rtc_thread, NULL);
	main_start_bootparam_thread();
	main_start_light_thread();
	route_init(NODE_CP, false, true, false);
	protocol_init();
	{
		int second = 0;
		int third = 0;

		spi0_get_version(NULL, &second, &third);
		if (second != 0 || (unsigned int)third > CONTROLLER_TIMER_VERSION)
			controller_has_timer = 1;
	}
	log_line(LOG_FILE_MAIN, 1316, "%08x %08x\n", (controller_has_timer & timer_en) != 0);
	usbdirect = (unsigned int)hw_info_board_id() > BOARD_ID_SYSCON_DIRECT;
	if (main_get_dl_recovery())
		hw_info_stop();
	if (hw_info_is_stopped()) {
		log_code(text, LOG_FILE_MAIN, 1344);
		nblenv_set(ENV_DL_RECOVERY, NULL);
	}
	pthread_join(versions_thread, NULL);
	main_log_versions();

	transport_init();
	transport_register(target.entry);
	transport_register(host.entry);
	serial.kind = TRANSPORT_SERIAL;
	if (serial_path[0] != '\0') {
		length = 0;
		do {
			length++;
		} while (serial_path[length] != '\0' && length < TEXT_NAME_ROOM - 1);
		length++;
	} else {
		length = 1;
	}
	memcpy(serial.name, serial_path, length);
	serial.port = HOST_PORT;
	serial.entry = serial_entry;
	serial.name[length] = '\0';
	serial.name[TEXT_NAME_ROOM - 1] = '\0';
	transport_register(serial_entry);
	power_enable_sensors();

	host_port = transport_create(host.kind, HOST_ID, 0, NULL,
	    (transport_event_t)main_link_event);
	if (!target_is_tcp)
		transport_set_handle(host_port, HANDLE_HOSTS);
	if (target.kind == TRANSPORT_USB) {
		target_port = transport_create(TRANSPORT_USB, TARGET_ID_DEVICE, NODE_CP, NULL,
		    (transport_event_t)main_link_event);
	} else if (target.kind < TRANSPORT_USB || target.kind > TRANSPORT_SERIAL) {
		target_port = transport_create(target.kind, TARGET_ID, NODE_CP, NULL,
		    (transport_event_t)main_link_event);
	} else {
		char level[2];

		/* the board's switches say which of the target's devices is used */
		target_port = transport_create(target.kind, TARGET_ID_DEVICE, NODE_CP, NULL,
		    (transport_event_t)main_link_event);
		target.port = 1;
		memcpy(level, "\0", sizeof(level));
		file = open(BOARD_SWITCHES, O_RDONLY, 0);
		if (file < 0) {
			target.port = 0;
		} else {
			if (read(file, level, sizeof(level)) > 0) {
				if ((u_int8_t)(level[0] - '0') <= 9)
					level[0] -= '0';
				else if ((unsigned int)level[0] - 'a' <= 5)
					level[0] -= 'a' - 10;
				if (level[0] & SWITCH_NO_SDIO_NUMBER) {
					status_seconds = 5;
					target.port = 0;
				}
				if (level[0] & SWITCH_THIRD)
					switch_third = 1;
				if (level[0] & SWITCH_SECOND)
					switch_second = 1;
			}
			close(file);
		}
	}
	serial_port = transport_create(serial.kind, TARGET_ID, NODE_CP, NULL,
	    (transport_event_t)main_serial_event);
	{
		u_int8_t status_now = status_byte();

		spi0_tell(&status_now, 1, BOARD_STATUS);
	}
	if (target.kind >= TRANSPORT_USB) {
		if (target.kind <= TRANSPORT_SDIO) {
			transport_start(target_port, target.name, target.port);
		} else if (target.kind == TRANSPORT_SERIAL) {
			syscon_open(0);
			transport_start(target_port, target.name, target.port);
		}
	}
	transport_set_byte(serial_port, main_serial_byte);
	transport_start(serial_port, serial.name, serial.port);

	handlers_init();
	if (main_get_mode_changed())
		forget_settings();
	main_load_settings_info();
	main_load_settings();
	nodes = 5;
	handlers_start(&nodes);
	transport_start(host_port, host.name, host.port);

	if (!main_get_auto_power_on()) {
		log_code(text, LOG_FILE_MAIN, 1627);
	} else {
		/* a restart that was to start the target again */
		if (!hw_info_is_stopped())
			hw_info_update();
		log_code(text, LOG_FILE_MAIN, 1613);
		while (bootparam_pending)
			usleep(1000);
		main_set_auto_power_on(0);
		power_event(POWER_EVENT_START);
	}
	print(0, "BootingTime, ");
	{
		char line[COMMAND_ROOM];
		int count;
		char **arguments;
		pid_t child;

		child = fork();
		if (child != 0) {
			waitpid(child, &count, 0);
		} else {
			strncpy(line, "/bin/cat /proc/uptime", sizeof(line));
			os_split_arguments(&count, &arguments, line, NULL);
			execvp(arguments[0], arguments);
			print(0, "N/A\n");
		}
	}
	if (target_is_tcp)
		main_sleep_forever();
	for (;;) {
		int progress;

		if (handlers_get_update_phase() == UPDATE_UPDATING &&
		    cpupdate_get_last_update_status(&progress) == 0)
			handlers_set_update_progress(progress);
		usleep(POLL_MICROSECONDS);
	}
}

int
main(int argc, char **argv)
{
	return main_run(argc, argv);
}

/*
 * The heartbeat light, and what is looked at with it. When the CP is to restart, the
 * board's controller is told, /sbin/reboot run and all four lights blinked until it
 * ends dfcpm.
 */
void *
main_light_thread(void *argument)
{
	int fourth_light;
	int target_light;
	int host_light_file;
	int heartbeat;
	int step;

	heartbeat = open(LIGHT_HEARTBEAT, O_WRONLY, 0);
	if (heartbeat < 0)
		main_sleep_forever();
	step = 0;
	for (;;) {
		if (step == 0 || step == LIGHT_STEPS / 2)
			main_tell_status(0);
		if (light_pattern[step]) {
			write(heartbeat, LEVEL_HIGH, 2);
			main_update_state(1);
		} else {
			write(heartbeat, LEVEL_LOW, 2);
			main_update_state(0);
		}
		if (handlers_get_restart_phase(0) == RESTART_NOW)
			break;
		usleep(LIGHT_STEP_MICROSECONDS);
		if (++step == LIGHT_STEPS)
			step = 0;
	}
	{
		u_int8_t restarting = STATUS_RESTARTING;

		spi0_tell(&restarting, 1, BOARD_STATUS);
	}
	if (fork() == 0) {
		char line[COMMAND_ROOM];
		int count;
		char **arguments;

		strncpy(line, "/sbin/reboot", sizeof(line));
		os_split_arguments(&count, &arguments, line, NULL);
		execv(arguments[0], arguments);
	}
	host_light_file = open(LIGHT_HOST, O_WRONLY, 0);
	target_light = open(LIGHT_TARGET, O_WRONLY, 0);
	fourth_light = open(LIGHT_FOURTH, O_WRONLY, 0);
	if ((host_light_file | target_light) < 0 || fourth_light < 0) {
		close(fourth_light);
		close(target_light);
		close(host_light_file);
		close(heartbeat);
		for (;;) {
			main_tell_status(0);
			sleep(1);
		}
	}
	for (;;) {
		main_tell_status(0);
		write(heartbeat, LEVEL_HIGH, 2);
		write(host_light_file, LEVEL_HIGH, 2);
		write(target_light, LEVEL_HIGH, 2);
		write(fourth_light, LEVEL_HIGH, 2);
		sleep(1);
		main_tell_status(0);
		write(heartbeat, LEVEL_LOW, 2);
		write(host_light_file, LEVEL_LOW, 2);
		write(target_light, LEVEL_LOW, 2);
		write(fourth_light, LEVEL_LOW, 2);
		sleep(1);
	}
}
