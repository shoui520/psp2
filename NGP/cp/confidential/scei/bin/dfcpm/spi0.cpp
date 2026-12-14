/*
 * The board's controller on SPI0.
 */

#include <sys/time.h>
#include <fcntl.h>
#include <pthread.h>
#include <string.h>
#include <unistd.h>

#include "spi0.h"

#define SPI0_ASK		0x5a
#define SPI0_TELL		0xa5
#define SPI0_TELL_BASE		16	/* the commands that tell are numbered from here */
#define SPI0_GAP		100000	/* microseconds between two messages */
#define SPI0_VERSION		0
#define SPI0_VERSION_SIZE	3

static pthread_mutex_t spi0_mutex;
static struct timeval spi0_next;	/* no message before this */
static int spi0_version_first;
static int spi0_version_second;
static int spi0_version_third;

/* the rest of the gap after the last message waited for */
static inline void
spi0_wait(void)
{
	struct timeval now;

	gettimeofday(&now, NULL);
	if (now.tv_sec < spi0_next.tv_sec
	    || (now.tv_sec == spi0_next.tv_sec && now.tv_usec <= spi0_next.tv_usec)) {
		unsigned int left = spi0_next.tv_usec - now.tv_usec
		    + (spi0_next.tv_sec - now.tv_sec) * 1000000;

		usleep(left < SPI0_GAP ? left : SPI0_GAP);
	}
}

static inline void
spi0_sent(void)
{
	struct timeval now;

	gettimeofday(&now, NULL);
	spi0_next.tv_sec = now.tv_sec;
	spi0_next.tv_usec = now.tv_usec + SPI0_GAP;
	if (spi0_next.tv_usec > 1000000) {
		spi0_next.tv_sec++;
		spi0_next.tv_usec -= 1000000;
	}
}

static inline u_int8_t
spi0_sum(const u_int8_t *bytes, int size)
{
	int sum = 0;
	int i;

	for (i = 0; i < size; i++)
		sum += bytes[i];
	return sum;
}

void
spi0_get_version(int *first, int *second, int *third)
{
	if (first != NULL)
		*first = spi0_version_first;
	if (second != NULL)
		*second = spi0_version_second;
	if (third != NULL)
		*third = spi0_version_third;
}

int
spi0_term(void)
{
	return pthread_mutex_destroy(&spi0_mutex);
}

/* bytes asked for: the reply's size with its header and sum, -1 for a bad reply */
ssize_t
spi0_ask(u_int8_t *reply, unsigned int size, u_int8_t command)
{
	u_int8_t message[SPI0_REPLY_SIZE];
	ssize_t count;
	int fd;

	if (size > SPI0_BYTES_MAX)
		return -1;
	message[0] = SPI0_ASK;
	message[1] = command;
	message[2] = size;
	pthread_mutex_lock(&spi0_mutex);
	spi0_wait();
	fd = open("/proc/sce_gpio/F0030", O_RDWR, 0);
	if (fd < 0) {
		pthread_mutex_unlock(&spi0_mutex);
		return -1;
	}
	if (write(fd, message, 3) < 0) {
		close(fd);
		pthread_mutex_unlock(&spi0_mutex);
		return -1;
	}
	count = read(fd, reply, SPI0_REPLY_SIZE);
	close(fd);
	spi0_sent();
	pthread_mutex_unlock(&spi0_mutex);
	if (count != (ssize_t)(size + 4))
		return -1;
	if (spi0_sum(reply, size + 3) == reply[count - 1])
		return count;
	return -1;
}

int
spi0_init(void)
{
	u_int8_t reply[32];

	pthread_mutex_init(&spi0_mutex, NULL);
	if (spi0_ask(reply, SPI0_VERSION_SIZE, SPI0_VERSION) != SPI0_VERSION_SIZE + 4)
		return -1;
	spi0_version_first = reply[SPI0_REPLY_BYTES];
	spi0_version_second = reply[SPI0_REPLY_BYTES + 1];
	spi0_version_third = reply[SPI0_REPLY_BYTES + 2];
	return 0;
}

/* bytes given */
int
spi0_tell(const void *bytes, size_t size, u_int8_t command)
{
	u_int8_t message[SPI0_REPLY_SIZE];
	int fd;

	if (size > SPI0_BYTES_MAX)
		return -1;
	message[0] = SPI0_TELL;
	message[1] = command - SPI0_TELL_BASE;
	message[2] = size;
	memcpy(&message[3], bytes, size);
	message[size + 3] = spi0_sum(message, size + 3);
	pthread_mutex_lock(&spi0_mutex);
	spi0_wait();
	fd = open("/proc/sce_gpio/F0031", O_WRONLY, 0);
	if (fd < 0) {
		pthread_mutex_unlock(&spi0_mutex);
		return -1;
	}
	if (write(fd, message, size + 4) < 0) {
		close(fd);
		pthread_mutex_unlock(&spi0_mutex);
		return -1;
	}
	close(fd);
	spi0_sent();
	pthread_mutex_unlock(&spi0_mutex);
	return 0;
}
