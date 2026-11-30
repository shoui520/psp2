/*
 * The target's power: it is started, stopped and reset through its system controller
 * and its reset line, as the host asks and as the line of pin F0006 allows, and its
 * supplies are measured while it runs.
 */

#ifndef POWER_H
#define POWER_H

#include <sys/types.h>

/* what the states are to the host */
#define POWER_STATUS_NORMAL	0x000
#define POWER_STATUS_LINE_UP	0x100
#define POWER_STATUS_ALTERNATE	0x200
#define POWER_STATUS_BAD	0x2009

#define POWER_STATE_LINE_UP		0x000	/* pin F0006 is high */
#define POWER_STATE_IDLE		0x001
#define POWER_STATE_SETTLING		0x002	/* a second after the line fell */
#define POWER_STATE_SETTLING_START	0x003	/* and a start was asked meanwhile */
#define POWER_STATE_ALTERNATE_IDLE	0x011
#define POWER_STATE_STARTING		0x100	/* a second after the start */
#define POWER_STATE_LINE_UP_STOPPED	0x101
#define POWER_STATE_ALTERNATE_STARTING	0x110
#define POWER_STATE_WAITING		0x200	/* the target has to go down first */
#define POWER_STATE_ALTERNATE_WAITING	0x210

#define POWER_EVENT_START	0x00000000
#define POWER_EVENT_STOP	0x00000001
#define POWER_EVENT_LINE_UP	0x00000020
#define POWER_EVENT_LINE_DOWN	0x00000021
#define POWER_EVENT_SETTLED	0x00000100
#define POWER_EVENT_RESET	0x80000001
#define POWER_EVENT_RETRY	0x80000100	/* the target went down: start it now */
#define POWER_EVENT_SHUT_DOWN	0xa0000001
#define POWER_EVENT_STARTED	0xa0000002

/* how power_start() starts the target */
#define POWER_START_SYSCON	0
#define POWER_START_PIN		1	/* a pulse on pin F0023 */

int power_is_shutdown_held(void);
int power_state_status(unsigned int state);
void power_enable_sensors(void);
int power_line_is_up(void);
void power_unused(void);
int power_set_start_method(unsigned int method);
int power_lock(void);
int power_unlock(void);
int power_reset_assert(void);
int power_reset_deassert(void);
void power_show_line_down(void);
void power_show_line_up(void);
int power_sensor_board(void);
void power_shut_down(void);
void power_reset_begin(void);
void power_reset_end(void);
int power_get_rated(float *volts, int count);
void power_term(void);
void power_get_readings(u_int16_t *readings, int count);
int power_set_alternate(unsigned int alternate);
int power_get_status(void);
int power_start(void);
int power_stop(void);
int power_board_needs_reset(void);
int power_reset_is_held(void);
void power_sensor_thread(void *argument) __attribute__((noreturn));
void power_line_changed(int signal);
void power_reset_if_line_up(unsigned int board_id);
void power_reset(void);
void power_boot(void);
int power_init(unsigned int board_id, char disabled, char shows_line, int boot);
int power_handle_starting(unsigned int event);
int power_handle_settling_start(unsigned int event);
int power_handle_settling(unsigned int event);
int power_handle_idle(unsigned int event);
int power_handle_line_up_stopped(unsigned int event);
int power_handle_alternate_starting(unsigned int event);
int power_handle_started(unsigned int event);
int power_handle_line_up(unsigned int event);
int power_handle_alternate_waiting(unsigned int event);
int power_handle_waiting(unsigned int event);
int power_handle_alternate_idle(unsigned int event);
int power_event(unsigned int event);
void power_line_thread(void *argument) __attribute__((noreturn));
void power_timer_thread(void *argument) __attribute__((noreturn));

#endif /* POWER_H */
