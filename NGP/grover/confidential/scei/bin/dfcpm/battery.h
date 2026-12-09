/*
 * The battery the target is shown: the CP answers as the target's fuel gauge on an I2C
 * bus, with a full battery while the target is fed from outside, or with one that
 * empties as the target draws current.
 */

#ifndef BATTERY_H
#define BATTERY_H

#include <sys/types.h>

#define BATTERY_REGISTERS	9

/* the registers, by their place here */
#define BATTERY_TEMPERATURE		0
#define BATTERY_VOLTAGE			1	/* millivolts */
#define BATTERY_REMAINING_CAPACITY	2	/* milliampere hours */
#define BATTERY_FULL_CAPACITY		3
#define BATTERY_CURRENT			4	/* milliamperes */
#define BATTERY_MINUTES_LEFT		5
#define BATTERY_PERCENT			8

#define BATTERY_OK		0
#define BATTERY_READ_ONLY	1
#define BATTERY_BAD_REGISTER	2
#define BATTERY_OUT_OF_RANGE	3
#define BATTERY_LOCKED		4

#define BATTERY_MODES		5

/* a charge left, in milliampere seconds, and the voltage a battery has at it */
struct battery_curve_point {
	unsigned int charge;
	unsigned int millivolts;
};

struct battery_profile {
	unsigned int capacity;		/* milliampere hours */
	const struct battery_curve_point *curve;	/* from full to empty */
	int points;
};

int battery_curve_index(const struct battery_profile *profile, unsigned int charge);
unsigned int battery_curve_millivolts(const struct battery_profile *profile,
    unsigned int charge);
void battery_set_profile(const struct battery_profile *profile);
int battery_get_register(unsigned int index, unsigned int *value);
int battery_is_held(void);
int battery_get_mode(void);
void battery_unlock(void);
float battery_get_volts(void);
int battery_begin(void);
int battery_set_charge(unsigned int charge);
int battery_write(const void *bytes, size_t size);
int battery_term(void);
int battery_set_register(unsigned int index, unsigned int value, int privileged);
int battery_end(int apply);
int battery_update(unsigned int reading, unsigned int scale);
void battery_apply(bool held, int mode, bool variant);
void battery_change_mode(unsigned int mode);
void battery_change_held(bool held);
int battery_set_held(bool held);
int battery_set_mode(unsigned int mode);
void battery_force(bool held, unsigned int mode);
int battery_init(void);

#endif /* BATTERY_H */
