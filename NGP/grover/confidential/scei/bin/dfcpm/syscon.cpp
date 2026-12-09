/*
 * The target's system controller on /dev/ttyS2.
 *
 * A request line is pulsed and the busy line waited for before each command. A packet
 * is a command, a result, the data's length, the data and the inverted sum of all
 * before it; it goes as it is, or as hexadecimal text ended by a carriage return and a
 * line feed, which is all this program uses.
 */

#include <sys/time.h>

#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include "syscon.h"

#define SYSCON_PORT		"/dev/ttyS2"
#define GPIO_LINK		"/proc/sce_gpio/F0020"	/* high while the port is open */
#define GPIO_REQUEST		"/proc/sce_gpio/F001e"
#define GPIO_BUSY		"/proc/sce_gpio/F0025"
#define GPIO_F0022		"/proc/sce_gpio/F0022"
#define GPIO_TEST		"/proc/sce_gpio/F0014"

#define PACKET_MAX		272
#define ANSWER_SECONDS		5
#define REQUEST_PULSE		32000	/* microseconds */
#define COMMAND_PAUSE		32000
#define BUSY_POLL		10000
#define BUSY_POLLS		100
#define TEST_ROUNDS		10

/* where a value is in a packet */
struct packet_field {
	int offset;
	int size;
};

struct packet_format {
	struct packet_field command;
	struct packet_field result;
	struct packet_field length;
	int data_offset;
	int sum_size;
	int header_size;
	int trailer_size;
};

union packet_bytes {
	u_int8_t bytes[PACKET_MAX];
	u_int32_t words[PACKET_MAX / sizeof(u_int32_t)];
};

union field_value {
	u_int32_t word;
	u_int8_t bytes[sizeof(u_int32_t)];
};

static int port = -1;
static bool enabled = true;

static struct packet_format binary_format = {
	{ 0, 2 },
	{ binary_format.command.offset + binary_format.command.size, 1 },
	{ binary_format.result.offset + binary_format.result.size, 2 },
	binary_format.length.offset + binary_format.length.size,
	2, 5, 2
};

static struct packet_format text_format = {
	{ 0, 4 },
	{ text_format.command.offset + text_format.command.size, 2 },
	{ text_format.result.offset + text_format.result.size, 4 },
	text_format.length.offset + text_format.length.size,
	4, 10, 6
};

static pthread_mutex_t mutex;
static u_int8_t sent[PACKET_MAX];
static union packet_bytes received;

static inline int
gpio_set(const char *path, int on)
{
	int fd = open(path, O_WRONLY, 0);

	if (fd < 0)
		return -1;
	if (on)
		write(fd, "1\n", 2);
	else
		write(fd, "0\n", 2);
	close(fd);
	return 0;
}

/* a digit of the text packets: 0 for anything else */
#define HEX_DIGIT(character) \
	((u_int8_t)((character) - '0') <= 9 ? (u_int8_t)((character) - '0') : \
	(character) >= 'A' && (character) <= 'F' ? (u_int8_t)((character) - 'A' + 10) : 0)
#define HEX_BYTE(text)		(HEX_DIGIT((text)[0]) << 4 | HEX_DIGIT((text)[1]))
#define IS_HEX_DIGIT(character) \
	((unsigned int)((character) - '0') <= 9 || (unsigned int)((character) - 'A') <= 5)

/* a value of a packet that came as it is: what of it is in the word it begins in */
static inline unsigned int
binary_field(const struct packet_field *field)
{
	unsigned int word = received.words[(unsigned int)field->offset / sizeof(u_int32_t)];
	unsigned int shift = (field->offset & 3) * 8;

	switch (field->size) {
	case 1:
		word = (u_int8_t)(word >> shift);
		break;
	case 2:
		word = (u_int16_t)(word >> shift);
		break;
	case 3:
		word = word >> shift & 0xffffff;
		break;
	}
	return word;
}

/* a value of a packet that came as text */
static inline unsigned int
text_field(const struct packet_field *field)
{
	union field_value value;
	int count = field->size;
	int i;

	if (count >= 8)
		count = 8;
	count /= 2;
	for (i = 0; i < count; i++)
		value.bytes[i] = HEX_BYTE(&received.bytes[field->offset + i * 2]);
	switch (count) {
	case 1:
		value.word = (u_int8_t)value.word;
		break;
	case 2:
		value.word = (u_int16_t)value.word;
		break;
	case 3:
		value.word &= 0xffffff;
		break;
	}
	return value.word;
}

static inline bool
late(const struct timeval *start)
{
	struct timeval now;

	gettimeofday(&now, NULL);
	return now.tv_sec > start->tv_sec + ANSWER_SECONDS;
}

/* the state a word of the system controller's stands for */
static inline int
state_from_word(unsigned int word, u_int16_t *state)
{
	switch (word) {
	case 0x0004:
	case 0x8020:
		*state = SYSCON_STATE_OFF;
		return SYSCON_OK;
	case 0x0008:
		*state = SYSCON_STATE_SUSPEND;
		return SYSCON_OK;
	case 0x0010:
		*state = SYSCON_STATE_SHUTDOWN;
		return SYSCON_OK;
	case 0x0020:
	case 0x8004:
	case 0x8008:
	case 0x8010:
		*state = SYSCON_STATE_RESUME;
		return SYSCON_OK;
	case 0x4004:
		*state = SYSCON_STATE_OFF_ALT;
		return SYSCON_OK;
	case 0x4020:
		*state = SYSCON_STATE_RESUME_ALT;
		return SYSCON_OK;
	}
	return SYSCON_BAD_STATE;
}

/* answers are waited for only while this is set */
void
syscon_set_enabled(bool new_enabled)
{
	enabled = new_enabled;
}

int
syscon_set_link(int on)
{
	return gpio_set(GPIO_LINK, on);
}

/* 1 while the system controller is not ready for a command */
int
syscon_is_busy(void)
{
	char level[2];
	int fd = open(GPIO_BUSY, O_RDONLY, 0);

	if (fd < 0)
		return -1;
	read(fd, level, sizeof(level));
	close(fd);
	return level[0] != '0';
}

int
syscon_set_request(int on)
{
	return gpio_set(GPIO_REQUEST, on);
}

int
syscon_term(void)
{
	return pthread_mutex_destroy(&mutex);
}

int
syscon_init(void)
{
	pthread_mutex_init(&mutex, NULL);
	return 0;
}

int
syscon_set_gpio_f0022(int on)
{
	return gpio_set(GPIO_F0022, on);
}

/* 38400 baud, or 115200 with or without the flow control lines */
int
syscon_set_port(int slow, int fd, int flow_control)
{
	struct termios settings;

	if (!slow) {
		tcflag_t control = B115200 | CS8 | CREAD | CLOCAL;

		if (flow_control)
			control = CRTSCTS | B115200 | CS8 | CREAD;
		settings.c_iflag = IGNPAR;
		settings.c_oflag = 0;
		settings.c_cflag = control;
		settings.c_lflag = 0;
		settings.c_cc[VINTR] = 0;
		tcflush(fd, TCIFLUSH);
		tcsetattr(fd, TCSANOW, &settings);
	} else {
		settings.c_iflag = IGNPAR;
		settings.c_oflag = 0;
		settings.c_cflag = B38400 | CS8 | CREAD | CLOCAL;
		settings.c_lflag = 0;
		settings.c_cc[VINTR] = 0;
		tcflush(fd, TCIFLUSH);
		tcsetattr(fd, TCSANOW, &settings);
	}
	return 0;
}

/* asks the system controller to listen: 0 once it does */
int
syscon_request(void)
{
	int tries;

	syscon_set_request(1);
	usleep(REQUEST_PULSE);
	syscon_set_request(0);
	for (tries = 0; tries < BUSY_POLLS; tries++) {
		if (syscon_is_busy() == 0)
			return 0;
		usleep(BUSY_POLL);
	}
	return -1;
}

/* opens the port and gives its descriptor, or closes it */
int
syscon_open(int on)
{
	if (!on) {
		if (port >= 0) {
			close(port);
			port = -1;
		}
		syscon_set_link(0);
		return 0;
	}
	if (port >= 0) {
		close(port);
		port = -1;
	}
	syscon_set_link(1);
	port = open(SYSCON_PORT, O_RDWR);
	if (port < 0)
		return -1;
	syscon_set_port(1, port, 0);
	return port;
}

/*
 * The answer to a command: its result, and its data where they are in the packet (as
 * text when the packet is).
 */
int
syscon_receive(int *fd, int binary, unsigned int command, struct syscon_packet *packet)
{
	struct timeval start = { 0, 0 };
	int trailer_size;
	int header_size;
	unsigned int value;
	int size;
	int have;
	int got;

	if (binary) {
		trailer_size = binary_format.trailer_size;
		header_size = binary_format.header_size;
	} else {
		trailer_size = text_format.trailer_size;
		header_size = text_format.header_size;
	}
	gettimeofday(&start, NULL);
	received.bytes[0] = 0;
	while (received.bytes[0] == 0 || (!binary && !IS_HEX_DIGIT(received.bytes[0]))) {
		got = read(*fd, received.bytes, 1);
		if (got != 0 && got < 0)
			return -1;
		if (late(&start))
			return -1;
		if (!enabled)
			return -1;
	}
	for (have = 1; have != header_size; ) {
		got = read(*fd, &received.bytes[have], header_size - have);
		if (got > 0)
			have += got;
		else if (got < 0)
			return -1;
		if (late(&start))
			return -1;
	}
	if (binary)
		value = binary_field(&binary_format.length);
	else
		value = text_field(&text_format.length);
	size = trailer_size + value + header_size;
	if (size > PACKET_MAX)
		return -1;
	gettimeofday(&start, NULL);
	for (have = header_size; have != size; ) {
		got = read(*fd, &received.bytes[have], size - have);
		if (got < 0)
			return -1;
		if (got > 0)
			have += got;
		if (late(&start))
			return -1;
	}
	if (binary)
		value = binary_field(&binary_format.command);
	else
		value = text_field(&text_format.command);
	if (value != (command | SYSCON_ANSWER))
		return -1;
	if (binary) {
		packet->result = binary_field(&binary_format.result);
		packet->data = &received.bytes[binary_format.data_offset];
		packet->size = binary_field(&binary_format.length);
	} else {
		packet->result = text_field(&text_format.result);
		packet->data = &received.bytes[text_format.data_offset];
		packet->size = text_field(&text_format.length);
	}
	return 0;
}

/* sends a command with the packet's data, and takes its answer into the packet */
int
syscon_exchange(int *fd, int binary, unsigned int command, struct syscon_packet *packet)
{
	static const char digits[] = "0123456789ABCDEF";
	u_int8_t plain[PACKET_MAX];
	u_int16_t size = packet->size;
	const u_int8_t *data = packet->data;
	u_int8_t *message;
	unsigned int length;
	u_int16_t sum;
	int total;
	int i;

	if (size > SYSCON_DATA_MAX)
		return -1;
	if (binary) {
		message = sent;
		length = size;
	} else {
		message = plain;
		length = size * 2;
	}
	message[0] = command;
	message[1] = command >> 8;
	message[2] = 0;
	message[3] = length;
	message[4] = length >> 8;
	memcpy(&message[5], data, size);
	sum = 0;
	for (i = 0; i < size + 5; i++)
		sum += message[i];
	sum = ~sum;
	message[size + 5] = sum;
	message[size + 6] = sum >> 8;
	if (binary) {
		total = size + 7;
	} else {
		u_int8_t *out = sent;

		for (i = 0; i < size + 7; i++) {
			*out++ = digits[plain[i] >> 4];
			*out++ = digits[plain[i] & 15];
		}
		*out++ = '\r';
		*out++ = '\n';
		total = out - sent;
	}
	if (total >= 0 && write(*fd, sent, total) == total)
		return syscon_receive(fd, binary, command, packet);
	return -1;
}

int
syscon_command_get_state(int *fd, int binary, struct syscon_packet *packet)
{
	return syscon_exchange(fd, binary, SYSCON_GET_STATE, packet);
}

int
syscon_command_change_state(int *fd, int binary, struct syscon_packet *packet)
{
	return syscon_exchange(fd, binary, SYSCON_CHANGE_STATE, packet);
}

int
syscon_command_write_test_area(int *fd, int binary, struct syscon_packet *packet)
{
	return syscon_exchange(fd, binary, SYSCON_WRITE_TEST_AREA, packet);
}

int
syscon_command_read_test_area(int *fd, int binary, struct syscon_packet *packet)
{
	packet->data = NULL;
	packet->size = 0;
	return syscon_exchange(fd, binary, SYSCON_READ_TEST_AREA, packet);
}

int
syscon_command_lock(int *fd, int binary, struct syscon_packet *packet)
{
	packet->data = NULL;
	packet->size = 0;
	return syscon_exchange(fd, binary, SYSCON_LOCK, packet);
}

int
syscon_command_unlock(int *fd, int binary, struct syscon_packet *packet)
{
	packet->data = NULL;
	packet->size = 0;
	return syscon_exchange(fd, binary, SYSCON_UNLOCK, packet);
}

int
syscon_command_set_mode(int *fd, int binary, struct syscon_packet *packet)
{
	return syscon_exchange(fd, binary, SYSCON_SET_MODE, packet);
}

int
syscon_command_get_hw_info(int *fd, int binary, struct syscon_packet *packet)
{
	packet->data = NULL;
	packet->size = 0;
	return syscon_exchange(fd, binary, SYSCON_GET_HW_INFO, packet);
}

int
syscon_command_nop(int *fd, int binary, struct syscon_packet *packet)
{
	packet->data = NULL;
	packet->size = 0;
	return syscon_exchange(fd, binary, SYSCON_NOP, packet);
}

/* has the system controller change the target's state */
int
syscon_change_state(int change)
{
	struct syscon_packet packet;
	int result;

	pthread_mutex_lock(&mutex);
	if (!enabled) {
		result = SYSCON_DISABLED;
	} else if (port < 0) {
		result = SYSCON_ERROR;
	} else {
		u_int8_t request[2] = { 0, 0 };
		bool known = true;

		if (change == SYSCON_CHANGE_FROM_RESUME)
			request[0] = 0;
		else if (change == SYSCON_CHANGE_FROM_OFF)
			request[0] = 2;
		else
			known = false;
		if (!known) {
			result = SYSCON_BAD_ARGUMENT;
		} else if (syscon_request() != 0) {
			result = SYSCON_BUSY;
		} else {
			packet.data = request;
			packet.size = sizeof(request);
			if (syscon_command_change_state(&port, 0, &packet) != 0) {
				usleep(COMMAND_PAUSE);
				result = SYSCON_FAILED;
			} else {
				usleep(COMMAND_PAUSE);
				result = SYSCON_OK;
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/* the state the system controller keeps the target in */
int
syscon_read_state(u_int16_t *state)
{
	struct syscon_packet packet;
	u_int8_t filler[32];
	int result;

	pthread_mutex_lock(&mutex);
	if (!enabled) {
		result = SYSCON_DISABLED;
	} else if (port < 0) {
		result = SYSCON_ERROR;
	} else if (syscon_request() != 0) {
		result = SYSCON_BUSY;
	} else {
		packet.data = filler;
		packet.size = sizeof(filler);
		result = syscon_command_get_state(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		if (result != 0) {
			result = SYSCON_FAILED;
		} else {
			const u_int8_t *text = packet.data;

			result = state_from_word(HEX_DIGIT(text[0]) << 4 | HEX_DIGIT(text[1])
			    | HEX_DIGIT(text[2]) << 12 | HEX_DIGIT(text[3]) << 8, state);
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

/* the target's hardware information and the system controller's version */
int
syscon_read_hw_info(struct syscon_hw_info *info)
{
	struct syscon_packet packet;
	union field_value value;
	int result;

	pthread_mutex_lock(&mutex);
	if (!enabled) {
		result = SYSCON_DISABLED;
	} else if (port < 0) {
		result = SYSCON_ERROR;
	} else if (syscon_request() != 0) {
		result = SYSCON_BUSY;
	} else if (syscon_command_get_hw_info(&port, 0, &packet) != 0) {
		result = SYSCON_FAILED;
	} else {
		const u_int8_t *text = packet.data;
		int hw_info;
		int i;

		usleep(COMMAND_PAUSE);
		for (i = 0; i < 4; i++)
			value.bytes[i] = HEX_BYTE(&text[i * 2]);
		hw_info = value.word;
		for (i = 0; i < 4; i++)
			value.bytes[i] = HEX_BYTE(&text[8 + i * 2]);
		result = SYSCON_OK;
		info->hw_info = hw_info;
		info->version = value.word;
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

static inline void __attribute__((noreturn))
hang(void)
{
	for (;;)
		sleep(1);
}

/* every command, ten times over; never returns */
void
syscon_test(void)
{
	struct syscon_packet packet;
	u_int8_t bytes[SYSCON_TEST_AREA_SIZE];
	int round;
	int i;

	if (port < 0)
		hang();
	if (open(GPIO_TEST, O_WRONLY, 0) < 0)
		hang();
	for (i = 2; i != 0; i--)
		sleep(1);
	if (syscon_request() != 0)
		hang();
	for (round = 0; round < TEST_ROUNDS; round++) {
		syscon_command_nop(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		syscon_command_get_hw_info(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		for (i = 0; i < SYSCON_TEST_AREA_SIZE; i++)
			bytes[i] = ~(round + i);
		packet.size = sizeof(bytes);
		packet.data = bytes;
		syscon_command_set_mode(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		syscon_command_unlock(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		for (i = 0; i < SYSCON_TEST_AREA_SIZE; i++)
			bytes[i] = round + i;
		packet.size = sizeof(bytes);
		packet.data = bytes;
		syscon_command_write_test_area(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		syscon_command_read_test_area(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
		syscon_command_lock(&port, 0, &packet);
		usleep(COMMAND_PAUSE);
	}
	hang();
}

/* the test area of the system controller's scratch pad */
int
syscon_read_test_area(u_int8_t *bytes)
{
	struct syscon_packet packet;
	int result;

	pthread_mutex_lock(&mutex);
	if (!enabled) {
		result = SYSCON_DISABLED;
	} else if (port < 0) {
		result = SYSCON_ERROR;
	} else if (syscon_request() != 0) {
		result = SYSCON_BUSY;
	} else if (syscon_command_unlock(&port, 0, &packet) != 0) {
		result = SYSCON_FAILED;
	} else {
		usleep(COMMAND_PAUSE);
		if (syscon_command_read_test_area(&port, 0, &packet) != 0) {
			result = SYSCON_FAILED;
		} else {
			usleep(COMMAND_PAUSE);
			if (packet.size == SYSCON_TEST_AREA_SIZE * 2) {
				const u_int8_t *text = packet.data;
				int i;

				for (i = 0; i < SYSCON_TEST_AREA_SIZE; i++)
					bytes[i] = HEX_BYTE(&text[i * 2]);
				result = SYSCON_OK;
			} else {
				memset(bytes, 0, SYSCON_TEST_AREA_SIZE);
				result = SYSCON_ERROR;
			}
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}

int
syscon_write_test_area(u_int8_t *bytes)
{
	struct syscon_packet packet;
	int result;

	pthread_mutex_lock(&mutex);
	if (!enabled) {
		result = SYSCON_DISABLED;
	} else if (port < 0) {
		result = SYSCON_ERROR;
	} else if (syscon_request() != 0) {
		result = SYSCON_BUSY;
	} else if (syscon_command_unlock(&port, 0, &packet) != 0) {
		result = SYSCON_FAILED;
	} else {
		usleep(COMMAND_PAUSE);
		packet.data = bytes;
		packet.size = SYSCON_TEST_AREA_SIZE;
		if (syscon_command_write_test_area(&port, 0, &packet) != 0) {
			result = SYSCON_FAILED;
		} else {
			usleep(COMMAND_PAUSE);
			result = syscon_command_read_test_area(&port, 0, &packet);
			if (result != 0)
				result = SYSCON_FAILED;
			else
				usleep(COMMAND_PAUSE);
		}
	}
	pthread_mutex_unlock(&mutex);
	return result;
}
