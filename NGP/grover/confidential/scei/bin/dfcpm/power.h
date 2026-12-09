/*
 * The target's power: it is started, stopped and reset through its system controller
 * and its reset line, as the host asks, and followed on its power line (pin F0006, high
 * while the target is on); its supplies are measured while it runs.
 */

#ifndef POWER_H
#define POWER_H

#include <sys/types.h>

/* what the states are to the host */
#define POWER_STATUS_OFF	0x000
#define POWER_STATUS_ON		0x100
#define POWER_STATUS_SUSPENDED	0x200
#define POWER_STATUS_BAD	0x2009

#define POWER_STATE_ON			0x000
#define POWER_STATE_OFF			0x001
#define POWER_STATE_OFF_SETTLING	0x002	/* a second after the power fell */
#define POWER_STATE_OFF_SETTLING_START	0x003	/* and a start was asked meanwhile */
#define POWER_STATE_SUSPENDED		0x011	/* the power fell after the target said so */
#define POWER_STATE_STARTING		0x100	/* a second at most, until the power is on */
#define POWER_STATE_ON_STOPPING		0x101
#define POWER_STATE_RESUMING		0x110
#define POWER_STATE_START_WAITING	0x200	/* the controller is not ready for a start */
#define POWER_STATE_RESUME_WAITING	0x210

#define POWER_EVENT_START		0x00000000
#define POWER_EVENT_STOP		0x00000001
#define POWER_EVENT_POWERED_ON		0x00000020	/* the power line rose */
#define POWER_EVENT_POWERED_OFF		0x00000021
#define POWER_EVENT_SETTLED		0x00000100
#define POWER_EVENT_RESET		0x80000001
#define POWER_EVENT_RETRY		0x80000100	/* the controller is ready now */
#define POWER_EVENT_SHUT_DOWN		0xa0000001
#define POWER_EVENT_START_TIMEOUT	0xa0000002	/* no power a second after a start */

/* how power_start() starts the target */
#define POWER_START_SYSCON	0
#define POWER_START_PIN		1	/* a pulse on pin F0023 */

int power_is_shutdown_held(void);
int power_state_status(unsigned int state);
void power_enable_sensors(void);
int power_is_on(void);
void power_unused(void);
int power_set_start_method(unsigned int method);
int power_lock(void);
int power_unlock(void);
int power_reset_assert(void);
int power_reset_deassert(void);
void power_show_off(void);
void power_show_on(void);
int power_sensor_board(void);
void power_shut_down(void);
void power_reset_begin(void);
void power_reset_end(void);
int power_get_rated(float *volts, int count);
void power_term(void);
void power_get_readings(u_int16_t *readings, int count);
int power_set_suspending(unsigned int suspending);
int power_get_status(void);
int power_start(void);
int power_stop(void);
int power_board_resets_when_off(void);
int power_reset_is_held(void);
void power_sensor_thread(void *argument) __attribute__((noreturn));
void power_line_changed(int signal);
void power_reset_if_on(unsigned int board_id);
void power_reset(void);
void power_boot(void);
int power_init(unsigned int board_id, char disabled, char shows_power, int boot);
int power_handle_starting(unsigned int event);
int power_handle_off_settling_start(unsigned int event);
int power_handle_off_settling(unsigned int event);
int power_handle_off(unsigned int event);
int power_handle_on_stopping(unsigned int event);
int power_handle_resuming(unsigned int event);
int power_handle_start_ending(unsigned int event);
int power_handle_on(unsigned int event);
int power_handle_resume_waiting(unsigned int event);
int power_handle_start_waiting(unsigned int event);
int power_handle_suspended(unsigned int event);
int power_event(unsigned int event);
void power_line_thread(void *argument) __attribute__((noreturn));
void power_timer_thread(void *argument) __attribute__((noreturn));

#endif /* POWER_H */
