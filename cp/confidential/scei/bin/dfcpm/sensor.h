/*
 * The target's supply voltages and temperatures, measured by two chips on the board's
 * I2C bus and read with the i2c program.
 */

#ifndef SENSOR_H
#define SENSOR_H

#include <sys/types.h>

#define SENSOR_VOLTAGES		6	/* what the converter gives */
#define SENSOR_TEMPERATURES	2
#define SENSOR_CHANNELS		(SENSOR_VOLTAGES + SENSOR_TEMPERATURES)

#define SENSOR_VOLT		1
#define SENSOR_CELSIUS		2

/* which pins of the converter the supplies are on */
#define SENSOR_BOARD_VIN_FIRST	0
#define SENSOR_BOARD_VDDP_FIRST	1
#define SENSOR_BOARD_VDD	2

struct sensor_channel {
	const char *name;
	int unit;
	float scale;
};

bool sensor_is_vin(int channel);
u_int16_t sensor_hex_digit(int character);
void sensor_term(void);
int sensor_stop(void);
int sensor_is_present(void);
int sensor_get_channel(unsigned int channel, const char **name, int *unit, float *scale);
int sensor_vin_channel(void);
int sensor_vin_scale(void);
int sensor_start(void);
int sensor_read_temperatures(u_int16_t *values, int count);
int sensor_read_voltages(u_int16_t *values, int count);
int sensor_read(u_int16_t *values, int count);
int sensor_init(int board);

#endif /* SENSOR_H */
