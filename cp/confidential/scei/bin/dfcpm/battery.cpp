/*
 * The battery the target is shown.
 */

#include <fcntl.h>
#include <math.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "battery.h"
#include "os.h"

#define BATTERY_PROGRAM		"/confidential/scei/bin/battery_command"
#define I2C_SLAVE		"/proc/sce_i2c_slave_w"

/* who may set a register */
#define ACCESS_NONE		0
#define ACCESS_ANYONE		1
#define ACCESS_PRIVILEGED	2

/* the gauge's two words of status, after its registers */
#define GAUGE_STATUS		0xa1
#define GAUGE_MODE		0xa2
#define STATUS_MODELLED		0x0002
#define STATUS_HELD		0x2083
#define STATUS_MODE		0x0004
#define STATUS_FIRST_MODE	0x8084
#define STATUS_FIRST_MODE_VARIANT 0x4084

#define MILLIVOLTS_DEFAULT	4021
#define SECONDS_PER_HOUR	3600

struct gauge_register {
	unsigned int address;
	unsigned int min;
	unsigned int max;
	unsigned int access;
};

/* the registers' values */
struct gauge_values {
	unsigned int value[BATTERY_REGISTERS];
};

/* a register set in the I2C slave: 1, its address, 2 and its value's two bytes */
#define GAUGE_WRITE_SIZE	5

static const struct battery_curve_point default_curve[] = {
	{ 8100000, 4095 }, { 8064000, 4071 }, { 8013600, 4046 }, { 7963200, 4021 },
	{ 7920000, 3998 }, { 7740000, 3954 }, { 7560000, 3925 }, { 7380000, 3902 },
	{ 7200000, 3881 }, { 7020000, 3860 }, { 6840000, 3841 }, { 6660000, 3823 },
	{ 6480000, 3805 }, { 6300000, 3788 }, { 6120000, 3772 }, { 5940000, 3756 },
	{ 5760000, 3741 }, { 5580000, 3727 }, { 5400000, 3713 }, { 5220000, 3700 },
	{ 5040000, 3688 }, { 4860000, 3677 }, { 4680000, 3666 }, { 4500000, 3655 },
	{ 4320000, 3646 }, { 4140000, 3637 }, { 3960000, 3628 }, { 3780000, 3620 },
	{ 3600000, 3612 }, { 3420000, 3605 }, { 3240000, 3598 }, { 3060000, 3592 },
	{ 2880000, 3586 }, { 2700000, 3581 }, { 2520000, 3575 }, { 2340000, 3570 },
	{ 2160000, 3563 }, { 1980000, 3557 }, { 1800000, 3549 }, { 1620000, 3541 },
	{ 1440000, 3531 }, { 1260000, 3520 }, { 1080000, 3507 }, { 900000, 3491 },
	{ 720000, 3473 }, { 540000, 3445 }, { 360000, 3398 }, { 180000, 3285 },
	{ 0, 3027 }
};

static const struct battery_profile default_profile = {
	2212, default_curve, sizeof(default_curve) / sizeof(default_curve[0])
};

static struct gauge_register registers[BATTERY_REGISTERS] = {
	{ 0x06, 0, 0xffff, ACCESS_PRIVILEGED },
	{ 0x08, 0, 6000, ACCESS_PRIVILEGED },
	{ 0x10, 0, 0, ACCESS_ANYONE },
	{ 0x12, 0, 0, ACCESS_PRIVILEGED },
	{ 0x14, 0, 0xffff, ACCESS_NONE },
	{ 0x16, 0, 0xffff, ACCESS_NONE },
	{ 0x20, 0, 0xffff, ACCESS_PRIVILEGED },
	{ 0x28, 0, 100, ACCESS_NONE },
	{ 0x2c, 0, 100, ACCESS_ANYONE }
};

static struct gauge_values defaults = {
	{ 2995, 4169, 0, 0, 0, 0xffff, 2991, 100, 100 }
};

static bool held = true;	/* fed from outside: the registers stay at their defaults */
static unsigned int millivolts = MILLIVOLTS_DEFAULT;

static struct gauge_values committed;
static struct gauge_values pending;
static int mode;
static bool mode_variant;
static volatile bool locked;
static bool changed;
static pthread_mutex_t registers_mutex;
static pthread_mutex_t charge_mutex;
static unsigned int full_charge;	/* milliampere seconds */
static unsigned int charge_left = full_charge;
static const struct battery_profile *profile;
static unsigned int last_scale;
static unsigned int last_reading;

int
battery_curve_index(const struct battery_profile *profile, unsigned int charge)
{
	int points = profile->points;
	int i;

	if (profile->curve[0].charge < charge)
		return -1;
	for (i = 0; i < points - 1; i++) {
		if (profile->curve[i].charge >= charge && profile->curve[i + 1].charge < charge)
			return i;
	}
	return -1;
}

/* the voltage at a charge, on the line between the two points around it */
unsigned int
battery_curve_millivolts(const struct battery_profile *profile, unsigned int charge)
{
	int i = battery_curve_index(profile, charge);
	const struct battery_curve_point *point;
	unsigned int above;

	if (i < 0)
		return 0;
	point = &profile->curve[i];
	above = point[0].charge - charge;
	if (above == 0)
		return point[0].millivolts;
	return point[0].millivolts - (int)((point[0].millivolts - point[1].millivolts) * above)
	    / (int)(point[0].charge - point[1].charge);
}

static inline void
set_profile(const struct battery_profile *new_profile)
{
	unsigned int capacity = new_profile->capacity;

	profile = new_profile;
	charge_left = capacity * SECONDS_PER_HOUR;
	defaults.value[BATTERY_FULL_CAPACITY] = capacity;
	registers[BATTERY_FULL_CAPACITY].max = capacity;
	defaults.value[BATTERY_REMAINING_CAPACITY] = capacity;
	full_charge = capacity * SECONDS_PER_HOUR;
	registers[BATTERY_REMAINING_CAPACITY].max = capacity;
	registers[BATTERY_FULL_CAPACITY].min = capacity;
}

/* the charge left, from a remaining capacity */
static inline void
set_remaining_capacity(unsigned int capacity)
{
	pthread_mutex_lock(&charge_mutex);
	if (capacity * SECONDS_PER_HOUR > full_charge)
		charge_left = full_charge;
	else
		charge_left = capacity * SECONDS_PER_HOUR;
	pthread_mutex_unlock(&charge_mutex);
}

static inline int
slave_write(const void *bytes, size_t size)
{
	int fd = open(I2C_SLAVE, O_RDWR, 0);

	if (fd < 0)
		return -1;
	write(fd, bytes, size);
	close(fd);
	return 0;
}

static inline u_int8_t *
gauge_write_put(u_int8_t *out, unsigned int address, unsigned int value)
{
	*out++ = 1;
	*out++ = address;
	*out++ = sizeof(u_int16_t);
	*out++ = value;
	*out++ = value >> 8;
	return out;
}

/*
 * The voltage of the battery at a charge and a current: the voltage of the curve, less
 * as the current is more of what the battery gives in an hour at 4 V. 0 when it cannot
 * be told.
 */
static inline unsigned int
loaded_millivolts(unsigned int charge, unsigned int current)
{
	unsigned int open = battery_curve_millivolts(&default_profile, charge);
	unsigned int rate;
	double ratio;

	if (open == 0)
		return 0;
	rate = 4000000 / open;
	if (rate == 0)
		return 0;
	ratio = (double)current * 1000.0 / (double)rate / 1000.0;
	if (ratio == 0.0)
		return 0;
	return (unsigned int)(ratio * (pow(ratio, -1.0397) * 0.9995) * (double)open);
}

void
battery_set_profile(const struct battery_profile *profile)
{
	set_profile(profile);
}

int
battery_get_register(unsigned int index, unsigned int *value)
{
	if (index > BATTERY_REGISTERS - 1)
		return BATTERY_BAD_REGISTER;
	*value = committed.value[index];
	return BATTERY_OK;
}

int
battery_is_held(void)
{
	return held;
}

int
battery_get_mode(void)
{
	return mode;
}

void
battery_unlock(void)
{
	locked = false;
}

float
battery_get_volts(void)
{
	return (float)committed.value[BATTERY_VOLTAGE] / 1000.0f;
}

/* registers are set between this and battery_end() */
int
battery_begin(void)
{
	return pthread_mutex_lock(&registers_mutex);
}

int
battery_set_charge(unsigned int charge)
{
	pthread_mutex_lock(&charge_mutex);
	if (full_charge > charge)
		charge_left = charge;
	else
		charge_left = full_charge;
	pthread_mutex_unlock(&charge_mutex);
	return 0;
}

int
battery_write(const void *bytes, size_t size)
{
	return slave_write(bytes, size);
}

int
battery_term(void)
{
	pthread_mutex_destroy(&charge_mutex);
	return pthread_mutex_destroy(&registers_mutex);
}

/* a register set: the remaining capacity and the percentage follow each other */
int
battery_set_register(unsigned int index, unsigned int value, int privileged)
{
	bool allowed;

	if (locked)
		return BATTERY_LOCKED;
	if (index > BATTERY_REGISTERS - 1)
		return BATTERY_BAD_REGISTER;
	if (!privileged)
		allowed = registers[index].access == ACCESS_ANYONE;
	else
		allowed = registers[index].access - ACCESS_ANYONE <= 1;
	if (!allowed)
		return BATTERY_READ_ONLY;
	if (value < registers[index].min || value > registers[index].max)
		return BATTERY_OUT_OF_RANGE;
	pending.value[index] = value;
	if (index == BATTERY_REMAINING_CAPACITY) {
		pending.value[BATTERY_PERCENT] = value * 100
		    / pending.value[BATTERY_FULL_CAPACITY];
		set_remaining_capacity(pending.value[BATTERY_REMAINING_CAPACITY]);
	} else if (index == BATTERY_PERCENT) {
		pending.value[BATTERY_REMAINING_CAPACITY] =
		    pending.value[BATTERY_FULL_CAPACITY] * value / 100;
		set_remaining_capacity(pending.value[BATTERY_REMAINING_CAPACITY]);
	}
	changed = true;
	return BATTERY_OK;
}

/* what was set is given to the gauge, or dropped */
int
battery_end(int apply)
{
	if (changed) {
		int i;

		if (apply) {
			u_int8_t messages[BATTERY_REGISTERS * GAUGE_WRITE_SIZE];
			u_int8_t *out = messages;

			committed = pending;
			for (i = 0; i < BATTERY_REGISTERS; i++) {
				out = gauge_write_put(out, registers[i].address,
				    committed.value[i]);
			}
			slave_write(messages, out - messages);
		} else {
			pending = committed;
		}
	}
	changed = false;
	return pthread_mutex_unlock(&registers_mutex);
}

/*
 * A second of the target drawing from the battery: `reading' is the supply voltage
 * channel as it was read and `scale' a millionth of what a step of it is; without them,
 * the last ones. The current comes out of the charge and the registers follow.
 */
int
battery_update(unsigned int reading, unsigned int scale)
{
	bool known = true;
	int result;

	pthread_mutex_lock(&charge_mutex);
	if (reading != 0 || scale != 0) {
		last_reading = reading;
		last_scale = scale;
	} else {
		reading = last_reading;
		scale = last_scale;
		known = scale != 0;
	}
	if (!known) {
		result = -1;
	} else if (held || mode != 0) {
		result = 0;
	} else {
		unsigned int full = full_charge;

		if (full == 0) {
			result = -1;
		} else {
			unsigned int current;
			unsigned int left;
			unsigned int hundredfold;
			unsigned int seconds;
			unsigned int minutes;

			if (millivolts != 0) {
				unsigned long long factor;

				if (reading > 0x95)
					factor = (38932000 - 51 * reading) / 10000;
				else
					factor = 3893;
				current = factor * reading * scale / millivolts / 1000000;
			} else {
				current = 0;
			}
			if (charge_left < current) {
				hundredfold = 0;
				left = 0;
			} else {
				left = charge_left - current;
				hundredfold = left * 100;
			}
			charge_left = left;
			if (current != 0)
				seconds = left / current;
			else
				seconds = 0;
			millivolts = loaded_millivolts(left, current);
			if (millivolts == 0)
				millivolts = MILLIVOLTS_DEFAULT;
			pthread_mutex_lock(&registers_mutex);
			pending.value[BATTERY_REMAINING_CAPACITY] = left / SECONDS_PER_HOUR;
			if (seconds != 0)
				minutes = seconds / 60;
			else
				minutes = 0xffff;
			pending.value[BATTERY_VOLTAGE] = millivolts;
			pending.value[BATTERY_MINUTES_LEFT] = minutes;
			pending.value[BATTERY_CURRENT] = current;
			pending.value[BATTERY_PERCENT] = hundredfold / full;
			changed = true;
			result = 0;
			battery_end(1);
		}
	}
	pthread_mutex_unlock(&charge_mutex);
	return result;
}

/*
 * How the battery is shown: held full, or in one of the modes the gauge's status tells
 * of, or emptying. The status goes to the gauge.
 */
void
battery_apply(bool new_held, int new_mode, bool new_variant)
{
	u_int8_t messages[2 * GAUGE_WRITE_SIZE];
	u_int8_t *out;
	unsigned int status;
	unsigned int code;

	mode_variant = new_variant;
	held = new_held;
	mode = new_mode;
	if (new_held || new_mode != 0) {
		int i;

		pthread_mutex_lock(&registers_mutex);
		for (i = 0; i < BATTERY_REGISTERS; i++)
			pending.value[i] = defaults.value[i];
		changed = true;
		for (i = 0; i < BATTERY_REGISTERS; i++)
			committed.value[i] = defaults.value[i];
		battery_end(1);
	} else {
		battery_update(0, 0);
	}
	status = held ? STATUS_HELD : STATUS_MODELLED;
	switch (mode) {
	case 1:
		code = 0;
		status |= mode_variant ? STATUS_FIRST_MODE_VARIANT : STATUS_FIRST_MODE;
		break;
	case 2:
		status |= STATUS_MODE;
		code = 0x84;
		break;
	case 3:
	case 4:
		status |= STATUS_MODE;
		code = 0x88;
		break;
	default:
		code = 0;
		break;
	}
	out = gauge_write_put(messages, GAUGE_STATUS, status);
	out = gauge_write_put(out, GAUGE_MODE, code << 8);
	slave_write(messages, out - messages);
}

void
battery_change_mode(unsigned int new_mode)
{
	if (new_mode < BATTERY_MODES)
		battery_apply(held, new_mode, mode_variant);
}

void
battery_change_held(bool new_held)
{
	battery_apply(new_held, mode, mode_variant);
}

int
battery_set_held(bool new_held)
{
	if (locked)
		return BATTERY_LOCKED;
	battery_apply(new_held, mode, mode_variant);
	return BATTERY_OK;
}

int
battery_set_mode(unsigned int new_mode)
{
	int result = BATTERY_LOCKED;

	if (!locked) {
		result = BATTERY_OK;
		if (new_mode < BATTERY_MODES)
			battery_apply(held, new_mode, mode_variant);
	}
	return result;
}

/* set by the CP itself: nobody else sets anything until battery_unlock() */
void
battery_force(bool new_held, unsigned int new_mode)
{
	locked = true;
	battery_apply(new_held, mode, mode_variant);
	if (new_mode < BATTERY_MODES)
		battery_apply(held, new_mode, mode_variant);
}

int
battery_init(void)
{
	int i;

	pthread_mutex_init(&registers_mutex, NULL);
	pthread_mutex_init(&charge_mutex, NULL);
	set_profile(&default_profile);
	if (os_exec(BATTERY_PROGRAM, "w", NULL, 0, NULL) < 0)
		return -1;
	for (i = 0; i < BATTERY_REGISTERS; i++) {
		pending.value[i] = defaults.value[i];
		committed.value[i] = defaults.value[i];
	}
	locked = true;
	battery_apply(true, mode, mode_variant);
	battery_apply(held, 0, mode_variant);
	locked = false;
	return 0;
}
