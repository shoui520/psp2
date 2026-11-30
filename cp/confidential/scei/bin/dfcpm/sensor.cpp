/*
 * The target's supply voltages and temperatures.
 */

#include <string.h>
#include <unistd.h>

#include "log.h"
#include "os.h"
#include "sensor.h"

#define I2C_PROGRAM		"/confidential/scei/bin/i2c"

#define SENSOR_OFF		0
#define SENSOR_STOPPED		1	/* the chips are not set up */
#define SENSOR_RUNNING		2

#define SENSOR_VIN_SCALE	1289063	/* a millionth of the scale below */
#define SENSOR_TEMPERATURE_TRIES 13

static const struct sensor_channel vdd_channels[SENSOR_CHANNELS] = {
	{ "VDD", SENSOR_VOLT, 1.171875f },
	{ "VDDA", SENSOR_VOLT, 1.171875f },
	{ "VDDC", SENSOR_VOLT, 1.171875f },
	{ "VDDG", SENSOR_VOLT, 1.171875f },
	{ "VIN", SENSOR_VOLT, 1.289063f },
	{ NULL, 0, 0 },
	{ "Thermal Local", SENSOR_CELSIUS, 1 },
	{ NULL, 0, 0 }
};

static const struct sensor_channel vin_first_channels[SENSOR_CHANNELS] = {
	{ "VIN", SENSOR_VOLT, 1.289063f },
	{ "VDDA", SENSOR_VOLT, 1.289063f },
	{ "VDDC", SENSOR_VOLT, 1.289063f },
	{ "VDDG", SENSOR_VOLT, 1.289063f },
	{ "VDDP", SENSOR_VOLT, 1.289063f },
	{ NULL, 0, 0 },
	{ "Thermal Local", SENSOR_CELSIUS, 1 },
	{ "Thermal Remote", SENSOR_CELSIUS, 1 }
};

static const struct sensor_channel vddp_first_channels[SENSOR_CHANNELS] = {
	{ "VDDP", SENSOR_VOLT, 1.289063f },
	{ "VDDA", SENSOR_VOLT, 1.289063f },
	{ "VDDC", SENSOR_VOLT, 1.289063f },
	{ "VDDG", SENSOR_VOLT, 1.289063f },
	{ "VIN", SENSOR_VOLT, 1.289063f },
	{ NULL, 0, 0 },
	{ "Thermal Local", SENSOR_CELSIUS, 1 },
	{ "Thermal Remote", SENSOR_CELSIUS, 1 }
};

static int board = SENSOR_BOARD_VDD;
static const struct sensor_channel *channels = vdd_channels;
static int state;

static inline int
vin_channel(void)
{
	return board != SENSOR_BOARD_VIN_FIRST ? 4 : 0;
}

/* a hexadecimal digit, all ones for what is none */
static inline u_int16_t
hex_digit(int character)
{
	if ((u_int8_t)(character - '0') <= 9)
		return character - '0';
	if ((unsigned int)character - 'a' <= 5)
		return character - 'a' + 10;
	return 0xffff;
}

bool
sensor_is_vin(int channel)
{
	return vin_channel() == channel;
}

u_int16_t
sensor_hex_digit(int character)
{
	return hex_digit(character);
}

void
sensor_term(void)
{
	if (state != SENSOR_OFF)
		state = SENSOR_OFF;
}

int
sensor_stop(void)
{
	if (state != SENSOR_RUNNING)
		return -1;
	state = SENSOR_STOPPED;
	return 0;
}

int
sensor_is_present(void)
{
	return 1;
}

/* what a channel measures; a channel past the last is not turned down */
int
sensor_get_channel(unsigned int channel, const char **name, int *unit, float *scale)
{
	const char *channel_name;
	int channel_unit;

	if (state == SENSOR_OFF)
		return -1;
	if (channel > SENSOR_CHANNELS)
		return -1;
	channel_name = channels[channel].name;
	channel_unit = channels[channel].unit;
	*name = channel_name;
	*unit = channel_unit;
	*scale = channels[channel].scale;
	return 0;
}

int
sensor_vin_channel(void)
{
	return vin_channel();
}

int
sensor_vin_scale(void)
{
	return SENSOR_VIN_SCALE;
}

/* the converter and the thermometer set up */
int
sensor_start(void)
{
	if (state != SENSOR_STOPPED)
		return -1;
	if (os_exec(I2C_PROGRAM, "w 33 8809", NULL, 0, NULL) != 0)
		return -1;
	if (os_exec(I2C_PROGRAM, "w 33 8a", NULL, 0, NULL) != 0)
		return -1;
	if (os_exec(I2C_PROGRAM, "w 48 0900", NULL, 0, NULL) != 0)
		return -1;
	state = SENSOR_RUNNING;
	return 0;
}

/* the thermometer's local temperature, and its remote one */
int
sensor_read_temperatures(u_int16_t *values, int count)
{
	int length;
	char line[512];

	if (count <= 0)
		return 0;
	length = 0;
	if (os_exec(I2C_PROGRAM, "p 48 02", line, sizeof(line), &length) < 0)
		return -1;
	if (os_exec(I2C_PROGRAM, "p 48 00", line, sizeof(line), &length) < 0)
		return -1;
	values[0] = (hex_digit(line[0]) << 4) | hex_digit(line[1]);
	count--;
	if (count <= 0)
		return 0;
	if (os_exec(I2C_PROGRAM, "p 48 01", line, sizeof(line), &length) < 0)
		return -1;
	values[1] = (hex_digit(line[0]) << 4) | hex_digit(line[1]);
	return 0;
}

/* the converter's channels: ten bits each, eleven for VIN */
int
sensor_read_voltages(u_int16_t *values, int count)
{
	int length = 0;
	char line[512];
	const char *digits;
	u_int16_t *out;
	int i;

	if (os_exec(I2C_PROGRAM, "r 33 c", line, sizeof(line), &length) < 0
	    || count * 4 + 1 != length)
		return -1;
	digits = line;
	out = values;
	for (i = 0; i < count; i++) {
		u_int16_t value = (hex_digit(digits[0]) << 12) | (hex_digit(digits[1]) << 8)
		    | (hex_digit(digits[2]) << 4) | hex_digit(digits[3]);

		if (vin_channel() == i)
			*out = (value >> 1) & 0x7ff;
		else
			*out = (value >> 2) & 0x3ff;
		digits += 4;
		out++;
	}
	values[5] = 0;
	return 0;
}

/* every channel read; the thermometer is tried again when it does not answer */
int
sensor_read(u_int16_t *values, int count)
{
	u_int16_t all[SENSOR_CHANNELS];
	int temperatures;
	int tries;

	if (state != SENSOR_RUNNING)
		return -1;
	if (sensor_read_voltages(all, count < SENSOR_VOLTAGES ? count : SENSOR_VOLTAGES)
	    != 0) {
		state = SENSOR_STOPPED;
		return -1;
	}
	temperatures = count - SENSOR_VOLTAGES;
	if (temperatures > 0) {
		if (temperatures >= SENSOR_TEMPERATURES)
			temperatures = SENSOR_TEMPERATURES;
		for (tries = 0; ; ) {
			tries++;
			if (sensor_read_temperatures(&all[SENSOR_VOLTAGES], temperatures) == 0)
				break;
			if (tries == SENSOR_TEMPERATURE_TRIES) {
				state = SENSOR_STOPPED;
				return -1;
			}
			usleep(10000);
		}
	}
	memcpy(values, all, count * sizeof(u_int16_t));
	return 0;
}

int
sensor_init(int board_kind)
{
	if (state != SENSOR_OFF)
		return -1;
	switch (board_kind) {
	case SENSOR_BOARD_VIN_FIRST:
		board = SENSOR_BOARD_VIN_FIRST;
		channels = vin_first_channels;
		break;
	case SENSOR_BOARD_VDDP_FIRST:
		board = SENSOR_BOARD_VDDP_FIRST;
		channels = vddp_first_channels;
		break;
	default:
		channels = vdd_channels;
		board = SENSOR_BOARD_VDD;
		break;
	}
	log_line(LOG_FILE_SENSOR, 358, "%08x %08x\n", board);
	state = SENSOR_STOPPED;
	return 0;
}
