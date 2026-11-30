/*
 * The board this runs on and the hardware of the target.
 */

#include <sys/types.h>
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#include "hw_info.h"
#include "log.h"
#include "spi0.h"
#include "syscon.h"

#define SPI0_TARGET		6	/* a byte: bit 4 is set while the target is up */
#define BOARD_ID_NONE		0xffffffff
#define BOARD_ID_NO_TARGET_BIT	2	/* the last board whose controller does not tell */

int main_target_down(void);
void main_set_hw_info(int hw_info);

static unsigned int board_id = BOARD_ID_NONE;
static int board_class;		/* nothing sets it: above the id in what the target is told */
static bool stopped;
static unsigned int state;
static struct syscon_hw_info target;	/* as the system controller told it */

void
hw_info_set(int hw_info)
{
	target.hw_info = hw_info;
}

int
hw_info_get(void)
{
	return target.hw_info;
}

void
hw_info_term(void)
{
}

int
hw_info_board_id(void)
{
	return board_id;
}

int
hw_info_board_class(void)
{
	return board_class;
}

int
hw_info_is_stopped(void)
{
	return stopped;
}

void
hw_info_stop(void)
{
	stopped = true;
}

/* whether the target is down, as the controller of a newer board tells */
int
hw_info_target_down(void)
{
	u_int8_t reply[32];

	if (board_id > BOARD_ID_NO_TARGET_BIT && board_id != BOARD_ID_NONE
	    && spi0_ask(reply, 1, SPI0_TARGET) == 1 + 4)
		return ((reply[SPI0_REPLY_BYTES] >> 4) ^ 1) & 1;
	return 0;
}

/* the board's number read, a hexadecimal digit, and the hardware information given */
int
hw_info_init(int hw_info)
{
	char digit[2];
	ssize_t count;
	int fd;

	memcpy(digit, "\0", sizeof(digit));
	fd = open("/proc/sce_gpio/F002a", O_RDONLY, 0);
	count = read(fd, digit, sizeof(digit));
	close(fd);
	if (count != sizeof(digit))
		return -1;
	if ((u_int8_t)(digit[0] - '0') <= 9)
		board_id = (u_int8_t)digit[0] - '0';
	else {
		if ((unsigned int)(u_int8_t)digit[0] - 'a' > 5)
			return -1;
		board_id = (u_int8_t)digit[0] - 'a' + 10;
	}
	target.hw_info = hw_info;
	if (hw_info != -1)
		state = HW_INFO_GIVEN;
	else
		state = HW_INFO_NONE;
	return 0;
}

/* the hardware information asked of the target, a second between two tries */
int
hw_info_read(void)
{
	char text[LOG_LINE_SIZE];
	int given = target.hw_info;
	int tries;

	if (state == HW_INFO_NONE)
		log_code(text, LOG_FILE_HW_INFO, 61);
	for (tries = 0; ; tries++) {
		if (state == HW_INFO_READ)
			return 0;
		if (main_target_down()) {
			log_line(LOG_FILE_HW_INFO, 70, "%08x %08x\n", given);
			return -1;
		}
		if (stopped)
			return -1;
		if (syscon_read_hw_info(&target) == 0) {
			int answer;

			log_code(text, LOG_FILE_HW_INFO, 82);
			answer = target.hw_info;
			if (state == HW_INFO_GIVEN && given == answer)
				log_line(LOG_FILE_HW_INFO, 92, "%08x %08x\n", answer);
			else
				log_line(LOG_FILE_HW_INFO, 101, "%08x %08x %08x\n", given,
				    answer);
			state = HW_INFO_READ;
			return 0;
		}
		if (tries >= HW_INFO_TRIES - 1) {
			log_line(LOG_FILE_HW_INFO, 114, "%08x %08x\n", given);
			return -1;
		}
		log_code(text, LOG_FILE_HW_INFO, 120);
		sleep(1);
	}
}

/* the hardware information, read when it has not been, and kept for the next run */
int
hw_info_update(void)
{
	int hw_info = -1;

	if (state <= HW_INFO_GIVEN) {
		hw_info_read();
		if (state != HW_INFO_NONE) {
			hw_info = target.hw_info;
			main_set_hw_info(hw_info);
		}
	} else if (state == HW_INFO_READ) {
		hw_info = target.hw_info;
	}
	return hw_info;
}
