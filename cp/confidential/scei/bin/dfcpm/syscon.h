/*
 * The target's system controller, asked over the CP's third serial port: its hardware
 * information, the state it keeps the target in, the changes of that state and the test
 * area of its scratch pad.
 */

#ifndef SYSCON_H
#define SYSCON_H

#include <sys/types.h>

#define SYSCON_OK		0
#define SYSCON_ERROR		-1	/* the port is not open, or a wrong answer */
#define SYSCON_BUSY		-2	/* it does not take a request */
#define SYSCON_FAILED		-3	/* no answer to a command */
#define SYSCON_BAD_ARGUMENT	-4
#define SYSCON_BAD_STATE	-5	/* a state this program does not know */
#define SYSCON_DISABLED		-6

/* its commands */
#define SYSCON_NOP		0x200
#define SYSCON_GET_HW_INFO	0x201	/* the hardware information and its versions */
#define SYSCON_SET_MODE		0x202
#define SYSCON_UNLOCK		0x203
#define SYSCON_LOCK		0x204
#define SYSCON_CHANGE_STATE	0x205
#define SYSCON_GET_STATE	0x206
#define SYSCON_READ_TEST_AREA	0x210
#define SYSCON_WRITE_TEST_AREA	0x211
#define SYSCON_ANSWER		0x8000	/* in the command of an answer */

#define SYSCON_DATA_MAX		0x80
#define SYSCON_TEST_AREA_SIZE	32

/* the states syscon_read_state() tells, after the words the system controller answers */
#define SYSCON_STATE_OFF		0	/* 0x0004, 0x8020 */
#define SYSCON_STATE_SUSPEND		1	/* 0x0008 */
#define SYSCON_STATE_SHUTDOWN		2	/* 0x0010 */
#define SYSCON_STATE_RESUME		3	/* 0x0020, 0x8004, 0x8008, 0x8010 */
#define SYSCON_STATE_OFF_ALT		4	/* 0x4004 */
#define SYSCON_STATE_RESUME_ALT		5	/* 0x4020 */

/* what syscon_change_state() takes: the change the system controller makes from its
   resume or suspend state, and the one from its off or suspend state */
#define SYSCON_CHANGE_FROM_RESUME	0
#define SYSCON_CHANGE_FROM_OFF		3

/* a command's data, then its answer's */
struct syscon_packet {
	u_int8_t result;
	u_int8_t *data;
	unsigned int size;
};

struct syscon_hw_info {
	int hw_info;
	int version;
};

void syscon_set_enabled(bool enabled);
int syscon_set_link(int on);
int syscon_is_busy(void);
int syscon_set_request(int on);
int syscon_term(void);
int syscon_init(void);
int syscon_set_gpio_f0022(int on);
int syscon_set_port(int slow, int fd, int flow_control);
int syscon_request(void);
int syscon_open(int on);
int syscon_receive(int *fd, int binary, unsigned int command,
    struct syscon_packet *packet);
int syscon_exchange(int *fd, int binary, unsigned int command,
    struct syscon_packet *packet);
int syscon_command_get_state(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_change_state(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_write_test_area(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_read_test_area(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_lock(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_unlock(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_set_mode(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_get_hw_info(int *fd, int binary, struct syscon_packet *packet);
int syscon_command_nop(int *fd, int binary, struct syscon_packet *packet);
int syscon_change_state(int change);
int syscon_read_state(u_int16_t *state);
int syscon_read_hw_info(struct syscon_hw_info *info);
void syscon_test(void) __attribute__((noreturn));
int syscon_read_test_area(u_int8_t *bytes);
int syscon_write_test_area(u_int8_t *bytes);

#endif /* SYSCON_H */
