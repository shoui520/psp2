/*
 * The target's power: it is started, stopped and reset through its system controller
 * and its reset line, as the host asks, and followed on its power line (pin F0006, high
 * while the target is on); its supplies are measured while it runs.
 */

#include <sys/types.h>
#include <sys/time.h>

#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "battery.h"
#include "gpio.h"
#include "hw_info.h"
#include "log.h"
#include "os.h"
#include "power.h"
#include "sensor.h"
#include "spi0.h"
#include "syscon.h"

#define LOG_FILE_POWER		0x1007

#define GPIO_DEVICE		"/dev/sce_gpio"		/* signals the edges of F0006 */
#define GPIO_LINE		"/proc/sce_gpio/F0006"
#define GPIO_SHOW_ON		"/proc/sce_gpio/F001b"	/* the three that show the power */
#define GPIO_SHOW_OFF		"/proc/sce_gpio/F001c"
#define GPIO_SHOW_OFF_TOO	"/proc/sce_gpio/F001d"
#define GPIO_RESET		"/proc/sce_gpio/F0021"	/* low resets the target */
#define GPIO_START		"/proc/sce_gpio/F0023"
#define GPIO_SENSORS		"/proc/sce_gpio/F0045"

/* what spi0 is told around a reset */
#define SPI0_RESET		20
#define SPI0_RESET_BEGIN	0x03
#define SPI0_RESET_END		0x43

#define TELL_PAUSE		100000	/* microseconds */
#define START_PULSE		100000
#define RESET_PULSE		700000
#define RESET_PULSE_SHORT	32000
#define RESET_RECOVERY		400000
#define SHUT_DOWN_PAUSE		700000
#define LINE_POLL		200000
#define POLL			10000
#define POLLS			100
#define SAMPLE_PERIOD		100000
#define SAMPLES			10
#define RATED_BATTERY		4	/* of the rated voltages: the input */

/* the thread that measures */
#define SENSORS_IDLE		0
#define SENSORS_RUNNING		1
#define SENSORS_STOPPING	2
#define SENSORS_STOPPED		3

#define IS_STARTING(state) \
	((state) == POWER_STATE_RESUMING || (state) == POWER_STATE_STARTING)
/* the target is neither off nor suspended */
#define IS_UP(target) \
	((target) != SYSCON_STATE_OFF_ALT && (target) > SYSCON_STATE_SUSPEND)

/* main's, until main is written */
int main_target_down(void);
int main_power_changing(int stopping);
int main_before_start(void);
void main_after_reset(void);
int main_event_ignored(void);
void main_state_changed(unsigned int state, unsigned int before);
int main_get_status(void);

static unsigned int state = POWER_STATE_OFF;
static char shows_power = 1;
static float rated[SENSOR_CHANNELS] = { 1.1f, 1.02f, 1.04f, 1.09f };

static int settle_pending;	/* the power fell: the timer thread waits a second */
static int retry_pending;	/* a start failed: the timer thread waits for the target */
static volatile bool reset_held;	/* asked with the power on, done when it falls */
static volatile bool shutdown_held;
static int powered;
static char sensors_enabled;
static char disabled;
static volatile int sensors;
static u_int16_t readings[SENSOR_CHANNELS];	/* the mean of the last ten samples */
static unsigned int suspending;
static unsigned int start_method;
static pthread_t line_thread;
static pthread_t timer_thread;
static pthread_t sensor_thread;
static pthread_mutex_t state_mutex;
static pthread_mutex_t readings_mutex;
static pthread_mutex_t request_mutex;
static volatile int line_edges;
static int sample_count;

typedef void *(*thread_entry)(void *);

static inline void
set_state(unsigned int next)
{
	log_line(LOG_FILE_POWER, 260, "%08x %08x %08x\n", state, next);
	state = next;
}

int
power_is_shutdown_held(void)
{
	return shutdown_held;
}

int
power_state_status(unsigned int state)
{
	switch (state) {
	case POWER_STATE_ON:
	case POWER_STATE_ON_STOPPING:
		return POWER_STATUS_ON;
	case POWER_STATE_OFF:
	case POWER_STATE_OFF_SETTLING:
	case POWER_STATE_OFF_SETTLING_START:
	case POWER_STATE_STARTING:
	case POWER_STATE_START_WAITING:
		return POWER_STATUS_OFF;
	case POWER_STATE_SUSPENDED:
	case POWER_STATE_RESUMING:
	case POWER_STATE_RESUME_WAITING:
		return POWER_STATUS_SUSPENDED;
	default:
		return POWER_STATUS_BAD;
	}
}

void
power_enable_sensors(void)
{
	sensors_enabled = 1;
}

int
power_is_on(void)
{
	return powered;
}

void
power_unused(void)
{
}

int
power_set_start_method(unsigned int method)
{
	if (method > POWER_START_PIN)
		return -1;
	start_method = method;
	return 0;
}

/* held by who asks for a start, a stop or a reset, and while an edge is handled */
int
power_lock(void)
{
	return pthread_mutex_lock(&request_mutex);
}

int
power_unlock(void)
{
	return pthread_mutex_unlock(&request_mutex);
}

int
power_reset_assert(void)
{
	return gpio_write(GPIO_RESET, GPIO_LOW);
}

int
power_reset_deassert(void)
{
	return gpio_write(GPIO_RESET, GPIO_HIGH);
}

void
power_show_off(void)
{
	if (shows_power) {
		gpio_write(GPIO_SHOW_OFF_TOO, GPIO_HIGH);
		gpio_write(GPIO_SHOW_OFF, GPIO_HIGH);
		gpio_write(GPIO_SHOW_ON, GPIO_LOW);
	}
}

void
power_show_on(void)
{
	if (shows_power) {
		gpio_write(GPIO_SHOW_ON, GPIO_HIGH);
		gpio_write(GPIO_SHOW_OFF, GPIO_LOW);
		gpio_write(GPIO_SHOW_OFF_TOO, GPIO_LOW);
	}
}

/* where the target's board has its supplies on the converter */
int
power_sensor_board(void)
{
	int hw_info;

	hw_info = hw_info_update();
	if (hw_info == -1)
		return SENSOR_BOARD_VDDP_FIRST;
	switch (hw_info & 0xffffff00) {
	case 0x102000:
	case 0x102400:
	case 0x102600:
	case 0x304100:
	case 0x314000:
		return SENSOR_BOARD_VIN_FIRST;
	case 0x315000:
		return SENSOR_BOARD_VDDP_FIRST;
	default:
		return SENSOR_BOARD_VDD;
	}
}

void
power_shut_down(void)
{
	char text[LOG_LINE_SIZE];

	log_code(text, LOG_FILE_POWER, 629);
	syscon_change_state(SYSCON_CHANGE_FROM_RESUME);
	usleep(SHUT_DOWN_PAUSE);
	log_code(text, LOG_FILE_POWER, 641);
}

void
power_reset_begin(void)
{
	u_int8_t byte = SPI0_RESET_BEGIN;

	spi0_tell(&byte, 1, SPI0_RESET);
	usleep(TELL_PAUSE);
}

void
power_reset_end(void)
{
	u_int8_t byte = SPI0_RESET_END;

	spi0_tell(&byte, 1, SPI0_RESET);
	usleep(TELL_PAUSE);
}

/* the voltages the supplies are meant to have, the battery's as it is shown now */
int
power_get_rated(float *volts, int count)
{
	pthread_mutex_lock(&readings_mutex);
	rated[RATED_BATTERY] = battery_get_volts();
	if (count > SENSOR_CHANNELS)
		count = SENSOR_CHANNELS;
	memcpy(volts, rated, count * sizeof(float));
	pthread_mutex_unlock(&readings_mutex);
	return 0;
}

void
power_term(void)
{
	sensors = SENSORS_STOPPING;
	while (sensors != SENSORS_STOPPED)
		sleep(1);
	battery_term();
	pthread_mutex_destroy(&request_mutex);
	pthread_mutex_destroy(&state_mutex);
}

void
power_get_readings(u_int16_t *values, int count)
{
	if (count > SENSOR_CHANNELS)
		count = SENSOR_CHANNELS;
	pthread_mutex_lock(&readings_mutex);
	memcpy(values, readings, count * sizeof(u_int16_t));
	pthread_mutex_unlock(&readings_mutex);
}

int
power_set_suspending(unsigned int value)
{
	int result = -1;

	pthread_mutex_lock(&state_mutex);
	if (value <= 1) {
		result = 0;
		suspending = value;
	}
	pthread_mutex_unlock(&state_mutex);
	return result;
}

int
power_get_status(void)
{
	if (disabled)
		return main_get_status();
	return power_state_status(state);
}

int
power_start(void)
{
	u_int16_t target;

	if (main_power_changing(0) != 0)
		return -1;
	target = SYSCON_STATE_OFF;
	if (syscon_read_state(&target) != 0 || target == SYSCON_STATE_RESUME ||
	    target == SYSCON_STATE_RESUME_ALT) {
		log_line(LOG_FILE_POWER, 208, "%08x %08x\n", target);
		return -1;
	}
	main_before_start();
	if (start_method == POWER_START_SYSCON) {
		syscon_change_state(SYSCON_CHANGE_FROM_OFF);
	} else if (start_method == POWER_START_PIN) {
		gpio_write(GPIO_START, GPIO_HIGH);
		usleep(START_PULSE);
		gpio_write(GPIO_START, GPIO_LOW);
	}
	start_method = POWER_START_SYSCON;
	return 0;
}

int
power_stop(void)
{
	int result = -1;

	if (main_power_changing(1) == 0) {
		result = syscon_change_state(SYSCON_CHANGE_FROM_RESUME);
		if (result != 0)
			log_line(LOG_FILE_POWER, 243, "%08x %08x\n", result);
	}
	return result;
}

/* these boards are reset whenever their power falls */
int
power_board_resets_when_off(void)
{
	int hw_info;

	hw_info = hw_info_update();
	if (hw_info == -1)
		return 0;
	switch (hw_info & 0xffffff00) {
	case 0x102000:
	case 0x314000:
	case 0x101000:
		log_line(LOG_FILE_POWER, 697, "%08x %08x\n", hw_info);
		return 1;
	default:
		return 0;
	}
}

int
power_reset_is_held(void)
{
	if (power_board_resets_when_off())
		return 1;
	return reset_held;
}

/*
 * Once the target runs, its supplies are measured ten times a second; what is given is
 * the mean of ten samples, and each ten samples the battery shown follows the input.
 */
void
power_sensor_thread(void *argument)
{
	u_int16_t samples[SAMPLES][SENSOR_CHANNELS];
	char text[LOG_LINE_SIZE];
	struct timeval next = { 0, 0 };
	struct timeval now = { 0, 0 };
	int sample = 0;
	int started = 0;

	sensors = SENSORS_RUNNING;
	memset(samples[0], 0, sizeof(samples[0]));
	while (sensors != SENSORS_STOPPING) {
		if (!started) {
			if (sensors_enabled) {
				usleep(TELL_PAUSE);
				if (!main_target_down()) {
					log_code(text, LOG_FILE_POWER, 854);
					gpio_write(GPIO_SENSORS, GPIO_HIGH);
					pthread_mutex_init(&readings_mutex, NULL);
					sensor_init(power_sensor_board());
					sensor_start();
					sensor_read(samples[sample], SENSOR_CHANNELS);
					sample = (sample + 1) % SAMPLES;
					gettimeofday(&next, NULL);
					next.tv_usec += SAMPLE_PERIOD;
					if (next.tv_usec > 999999) {
						next.tv_sec++;
						next.tv_usec -= 1000000;
					}
					started = 1;
				}
			}
		}
		if (started) {
			gettimeofday(&now, NULL);
			if (!timercmp(&now, &next, <)) {
				int channel;

				if (++sample_count == SAMPLES)
					sample_count = 0;
				pthread_mutex_lock(&readings_mutex);
				sensor_start();
				sensor_read(samples[sample], SENSOR_CHANNELS);
				if ((sample + 1) % SAMPLES == 0)
					started = 2;
				sample = (sample + 1) % SAMPLES;
				pthread_mutex_unlock(&readings_mutex);
				if (started == 2) {
					for (channel = 0; channel < SENSOR_CHANNELS;
					    channel++) {
						unsigned int sum = 0;
						int index;

						for (index = 0; index < SAMPLES; index++)
							sum += samples[index][channel];
						readings[channel] = sum / SAMPLES;
					}
				}
				if (sample == 0) {
					battery_update(readings[sensor_vin_channel()],
					    sensor_vin_scale());
				}
				next.tv_usec += SAMPLE_PERIOD;
				if (next.tv_usec > 999999) {
					next.tv_sec++;
					next.tv_usec -= 1000000;
				}
			}
		}
		usleep(POLL);
	}
	sensor_stop();
	sensor_term();
	pthread_mutex_destroy(&readings_mutex);
	sensors = SENSORS_STOPPED;
	for (;;)
		sleep(1);
}

/* the signal of an edge on the power line: the line thread does the rest */
void
power_line_changed(int signal)
{
	if ((++line_edges & 1) == 0)
		power_show_off();
	else
		power_show_on();
}

/* the first boards: a target found on is reset, shortly */
void
power_reset_if_on(unsigned int board_id)
{
	char text[LOG_LINE_SIZE];
	char level[] = "\0";

	if (board_id > 2)
		return;
	if (gpio_read(GPIO_LINE, level, sizeof(level)) <= 0 || level[0] != '1')
		return;
	log_code(text, LOG_FILE_POWER, 663);
	power_reset_begin();
	power_reset_assert();
	usleep(RESET_PULSE_SHORT);
	power_reset_end();
	power_reset_deassert();
	log_code(text, LOG_FILE_POWER, 678);
}

void
power_reset(void)
{
	char text[LOG_LINE_SIZE];

	log_code(text, LOG_FILE_POWER, 605);
	power_reset_begin();
	power_reset_assert();
	usleep(RESET_PULSE);
	power_reset_end();
	power_reset_deassert();
	usleep(RESET_RECOVERY);
	log_code(text, LOG_FILE_POWER, 618);
	main_after_reset();
	log_code(text, LOG_FILE_POWER, 623);
}

/* the target is let out of the reset this program started with */
void
power_boot(void)
{
	char text[LOG_LINE_SIZE];

	log_code(text, LOG_FILE_POWER, 1207);
	if ((unsigned int)hw_info_board_id() <= 2) {
		power_reset_end();
		power_reset_deassert();
		usleep(RESET_RECOVERY);
		log_code(text, LOG_FILE_POWER, 1221);
		main_after_reset();
	} else {
		power_reset_end();
		power_reset_deassert();
		usleep(TELL_PAUSE);
		syscon_open(1);
	}
	log_code(text, LOG_FILE_POWER, 1242);
}

int
power_init(unsigned int board_id, char is_disabled, char does_show_power, int boot)
{
	disabled = is_disabled;
	shows_power = does_show_power;
	state = POWER_STATE_OFF;
	settle_pending = 0;
	os_open_signalled(GPIO_DEVICE, power_line_changed);
	power_reset_if_on(board_id);
	pthread_mutex_init(&state_mutex, NULL);
	pthread_mutex_init(&request_mutex, NULL);
	battery_init();
	pthread_create(&line_thread, NULL, (thread_entry)power_line_thread, NULL);
	pthread_create(&timer_thread, NULL, (thread_entry)power_timer_thread, NULL);
	pthread_create(&sensor_thread, NULL, (thread_entry)power_sensor_thread, NULL);
	if (boot)
		power_boot();
	return 0;
}

int
power_handle_starting(unsigned int event)
{
	switch (event) {
	case POWER_EVENT_SHUT_DOWN:
		power_shut_down();
		break;
	case POWER_EVENT_START_TIMEOUT:
		break;
	case POWER_EVENT_RESET:
		power_reset();
		break;
	default:
		return -1;
	}
	set_state(POWER_STATE_OFF);
	return 0;
}

int
power_handle_off_settling_start(unsigned int event)
{
	if (event != POWER_EVENT_SETTLED)
		return -1;
	if (main_target_down()) {
		set_state(POWER_STATE_OFF);
	} else if (power_start() == 0) {
		set_state(POWER_STATE_STARTING);
	} else {
		retry_pending = 1;
		set_state(POWER_STATE_START_WAITING);
	}
	return 0;
}

int
power_handle_off_settling(unsigned int event)
{
	int result;

	if (event != POWER_EVENT_START) {
		result = -1;
		if (event == POWER_EVENT_SETTLED) {
			set_state(POWER_STATE_OFF);
			result = 0;
		}
	} else {
		set_state(POWER_STATE_OFF_SETTLING_START);
		result = 0;
	}
	return result;
}

int
power_handle_off(unsigned int event)
{
	if (event == POWER_EVENT_RESET) {
		power_reset();
		return 0;
	}
	if (event == POWER_EVENT_SHUT_DOWN) {
		power_shut_down();
		return 0;
	}
	if (event != POWER_EVENT_START)
		return -1;
	if (main_target_down())
		return -1;
	if (power_start() == 0) {
		set_state(POWER_STATE_STARTING);
	} else {
		retry_pending = 1;
		set_state(POWER_STATE_START_WAITING);
	}
	return 0;
}

int
power_handle_on_stopping(unsigned int event)
{
	if (event != POWER_EVENT_POWERED_OFF)
		return -1;
	settle_pending = 1;
	set_state(POWER_STATE_OFF_SETTLING);
	return 0;
}

int
power_handle_resuming(unsigned int event)
{
	return power_handle_start_ending(event);
}

int
power_handle_start_ending(unsigned int event)
{
	switch (event) {
	case POWER_EVENT_SHUT_DOWN:
		power_shut_down();
		break;
	case POWER_EVENT_START_TIMEOUT:
		break;
	case POWER_EVENT_RESET:
		power_reset();
		break;
	default:
		return -1;
	}
	set_state(POWER_STATE_OFF);
	return 0;
}

/* what is asked of a target that is on stops it, and is done when its power falls */
int
power_handle_on(unsigned int event)
{
	switch (event) {
	case POWER_EVENT_RESET:
		reset_held = 1;
		break;
	case POWER_EVENT_SHUT_DOWN:
		shutdown_held = 1;
		break;
	case POWER_EVENT_STOP:
		break;
	default:
		return -1;
	}
	set_state(POWER_STATE_ON_STOPPING);
	power_stop();
	return 0;
}

int
power_handle_resume_waiting(unsigned int event)
{
	if (event != POWER_EVENT_RETRY)
		return -1;
	set_state(POWER_STATE_RESUMING);
	power_start();
	return 0;
}

int
power_handle_start_waiting(unsigned int event)
{
	if (event != POWER_EVENT_RETRY)
		return -1;
	set_state(POWER_STATE_STARTING);
	power_start();
	return 0;
}

int
power_handle_suspended(unsigned int event)
{
	if (event == POWER_EVENT_RESET) {
		power_reset();
		set_state(POWER_STATE_OFF);
		return 0;
	}
	if (event == POWER_EVENT_SHUT_DOWN) {
		power_shut_down();
		set_state(POWER_STATE_OFF);
		return 0;
	}
	if (event != POWER_EVENT_START)
		return -1;
	if (main_target_down())
		return -1;
	if (power_start() == 0) {
		set_state(POWER_STATE_RESUMING);
	} else {
		retry_pending = 1;
		set_state(POWER_STATE_RESUME_WAITING);
	}
	return 0;
}

/*
 * An event goes to the state's handler; the power line's edges are taken in every
 * state: on, and off or suspended as the target said before.
 * main is told when the state changed.
 */
int
power_event(unsigned int event)
{
	unsigned int before;
	bool handled;
	int result;

	if (disabled)
		return main_event_ignored();
	before = state;
	pthread_mutex_lock(&state_mutex);
	switch (state) {
	case POWER_STATE_ON:
		result = power_handle_on(event);
		break;
	case POWER_STATE_OFF:
		result = power_handle_off(event);
		break;
	case POWER_STATE_OFF_SETTLING:
		result = power_handle_off_settling(event);
		break;
	case POWER_STATE_OFF_SETTLING_START:
		result = power_handle_off_settling_start(event);
		break;
	case POWER_STATE_SUSPENDED:
		result = power_handle_suspended(event);
		break;
	case POWER_STATE_STARTING:
		result = power_handle_starting(event);
		break;
	case POWER_STATE_ON_STOPPING:
		result = power_handle_on_stopping(event);
		break;
	case POWER_STATE_RESUMING:
		result = power_handle_resuming(event);
		break;
	case POWER_STATE_START_WAITING:
		result = power_handle_start_waiting(event);
		break;
	case POWER_STATE_RESUME_WAITING:
		result = power_handle_resume_waiting(event);
		break;
	default:
		result = -1;
		break;
	}
	handled = true;
	if (result != 0) {
		if (event == POWER_EVENT_POWERED_ON) {
			result = 0;
			set_state(POWER_STATE_ON);
		} else if (event == POWER_EVENT_POWERED_OFF) {
			result = 0;
			if (suspending == 0) {
				settle_pending = 1;
				set_state(POWER_STATE_OFF_SETTLING);
			} else if (suspending == 1) {
				set_state(POWER_STATE_SUSPENDED);
			}
		} else {
			handled = false;
		}
	}
	pthread_mutex_unlock(&state_mutex);
	if (before != state && handled)
		main_state_changed(state, before);
	return result;
}

/*
 * Each edge of the power line, in turn: when it falls, what was held is done and the
 * target's state settles; when it rises, the target is on.
 */
void
power_line_thread(void *argument)
{
	int seen = line_edges;

	for (;;) {
		int edges = line_edges;

		for (; seen != edges; seen++) {
			pthread_mutex_lock(&request_mutex);
			powered = powered != 1;
			log_line(LOG_FILE_POWER, 780, "%08x %08x %08x %08x\n", powered, seen,
			    edges);
			if (powered == 0) {
				if (power_board_resets_when_off() || reset_held) {
					power_reset();
					reset_held = 0;
				} else if (shutdown_held) {
					power_shut_down();
					shutdown_held = 0;
				}
				power_event(POWER_EVENT_POWERED_OFF);
			} else if (powered == 1) {
				power_event(POWER_EVENT_POWERED_ON);
			}
			pthread_mutex_unlock(&request_mutex);
		}
		usleep(LINE_POLL);
	}
}

/*
 * The waits of the states: a second after the power fell, a second after a start, and,
 * after a start that failed, until the target is down (a second at most).
 */
void
power_timer_thread(void *argument)
{
	char text[LOG_LINE_SIZE];
	unsigned int current;
	u_int16_t target;
	int polls;

	for (;;) {
		pthread_mutex_lock(&state_mutex);
		if (settle_pending) {
			log_code(text, LOG_FILE_POWER, 511);
			sleep(1);
			settle_pending = 0;
			log_code(text, LOG_FILE_POWER, 518);
			pthread_mutex_unlock(&state_mutex);
			power_event(POWER_EVENT_SETTLED);
		} else {
			pthread_mutex_unlock(&state_mutex);
		}

		pthread_mutex_lock(&state_mutex);
		current = state;
		pthread_mutex_unlock(&state_mutex);
		if (IS_STARTING(current)) {
			polls = 0;
			do {
				polls++;
				usleep(POLL);
				if (polls >= POLLS) {
					log_code(text, LOG_FILE_POWER, 540);
					power_event(POWER_EVENT_START_TIMEOUT);
				}
				pthread_mutex_lock(&state_mutex);
				current = state;
				pthread_mutex_unlock(&state_mutex);
			} while (IS_STARTING(current));
		}

		pthread_mutex_lock(&state_mutex);
		if (retry_pending) {
			log_code(text, LOG_FILE_POWER, 559);
			target = SYSCON_STATE_RESUME;
			if (syscon_read_state(&target) != 0) {
				retry_pending = 0;
				pthread_mutex_unlock(&state_mutex);
			} else {
				for (polls = 0; polls < POLLS && IS_UP(target); polls++) {
					usleep(POLL);
					syscon_read_state(&target);
				}
				retry_pending = 0;
				log_line(LOG_FILE_POWER, 589, "%08x %08x\n", target);
				pthread_mutex_unlock(&state_mutex);
				log_code(text, LOG_FILE_POWER, 594);
				power_event(POWER_EVENT_RETRY);
			}
		} else {
			pthread_mutex_unlock(&state_mutex);
		}
		usleep(POLL);
	}
}
