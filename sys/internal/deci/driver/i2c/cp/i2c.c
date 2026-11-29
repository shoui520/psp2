/*
  This program is hereby placed into the public domain.
  Of course the program is provided without warranty of any kind.
*/

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <time.h>
#include "i2c-dev.h"

#define DEFAULT_I2C_BUS      "/dev/i2c-0"
#define MAX_BYTES            16
#define ACK_TIMEOUT          10000

int i2c_write(int            fd,
	      unsigned int   addr,
	      unsigned char *buf,
	      unsigned char  len)
{
    struct i2c_rdwr_ioctl_data msg_rdwr;
    struct i2c_msg             i2cmsg;
    int i;
    int ret;

    if (len > MAX_BYTES){
	return -1;
    }

    msg_rdwr.msgs = &i2cmsg;
    msg_rdwr.nmsgs = 1;

    i2cmsg.addr  = addr;
    i2cmsg.flags = 0;
    i2cmsg.len   = len;
    i2cmsg.buf   = buf;

    if ((i = ioctl(fd, I2C_RDWR, &msg_rdwr)) < 0){
	fprintf(stderr, "i2c ioctl returned %d\n",i);
	return -1;
    }

    if (len > 0) {
	msg_rdwr.msgs  = &i2cmsg;
	msg_rdwr.nmsgs = 1;

	i2cmsg.addr  = addr;
	i2cmsg.flags = 0;
	i2cmsg.len   = 0;
	i2cmsg.buf   = NULL;

	for (i = 0; i < ACK_TIMEOUT; i++) {
	    if ((ret = ioctl(fd, I2C_RDWR, &msg_rdwr)) >= 0)
		break;
	    else if (errno == EREMOTEIO)
		continue;
	    else {
		fprintf(stderr, "i2c ioctl returned %d\n",ret);
		return -1;
	    }
	    usleep(1000);
	    break;
	}
    }
    return 0;
}

int i2c_read(int            fd,
	     unsigned int   addr,
	     unsigned char *buf,
	     unsigned char  len
	     ){
    struct i2c_rdwr_ioctl_data msg_rdwr;
    struct i2c_msg             i2cmsg;
    int i;

    if (len > MAX_BYTES){
	return -1;
    }

    if (i2c_write(fd, addr, NULL, 0) < 0)
	return -1;

    msg_rdwr.msgs  = &i2cmsg;
    msg_rdwr.nmsgs = 1;

    i2cmsg.addr  = addr;
    i2cmsg.flags = I2C_M_RD;
    i2cmsg.len   = len;
    i2cmsg.buf   = buf;

    if((i = ioctl(fd, I2C_RDWR, &msg_rdwr)) < 0){
	fprintf(stderr, "i2c ioctl returned %d\n",i);
	return -1;
    }
    return 0;
}

int i2c_read_write(int            fd,
		   unsigned int   addr,
		   unsigned char *buf_write,
		   unsigned char  len_write,
		   unsigned char *buf_read,
		   unsigned char  len_read
		   ){
    struct i2c_rdwr_ioctl_data msg_rdwr;
    struct i2c_msg             i2cmsg;
    int i;

    if ((len_write > MAX_BYTES) || (len_read > MAX_BYTES)) {
	return -1;
    }

    if (i2c_write(fd, addr, buf_write, len_write) < 0)
	return -1;

    msg_rdwr.msgs  = &i2cmsg;
    msg_rdwr.nmsgs = 1;

    i2cmsg.addr  = addr;
    i2cmsg.flags = I2C_M_RD;
    i2cmsg.len   = len_read;
    i2cmsg.buf   = buf_read;

    if((i = ioctl(fd, I2C_RDWR, &msg_rdwr)) < 0){
	fprintf(stderr, "i2c ioctl returned %d\n",i);
	return -1;
    }
    return 0;
}

unsigned char hex_to_num(char a_c)
{
    if (('0' <= a_c) && (a_c <= '9')) {
	return a_c - '0';
    }
    if (('a' <= a_c) && (a_c <= 'f')) {
	return a_c - 'a' + 0xa;
    }
    return 0xff;
}

int string_to_binary(const char* a_string, unsigned char* a_binary)
{
    char* src = (char*)a_string;
    unsigned char* dst = a_binary;

    while (*src != 0) {
	unsigned char b1 = hex_to_num(*src);
	if (b1 == 0xff) {
	    return 0;
	}
	++src;
	if (*src == 0){
	    break;
	}
	unsigned char b2 = hex_to_num(*src);
	if (b2 == 0xff) {
	    return 0;
	}
	*dst = (b1 << 4) | b2;
	++src;
	++dst;
    }
    *dst = 0;
    return dst - a_binary;
}

void binary_to_string(const unsigned char* a_binary,
		      char*                a_string,
		      int                  a_size)
{
    int i;
    char *dst = a_string;
    const unsigned char *src = a_binary;
    for (i = 0; i < a_size; ++i) {
	*dst++ = "0123456789abcdef"[*src >> 4];
	*dst++ = "0123456789abcdef"[*src & 0xf];
	++src;
    }
}

int main(int argc, char** argv)
{
    enum {
	mode_read,
	mode_write,
	mode_readwrite
    };
    int mode = mode_read;

    enum {
	buf_size = 256
    };
    unsigned char buf[buf_size];
    char result_buf[buf_size * 2];

    int i;
    int addr = 0x33;

    if (argc < 4) {
	return -1;
    }
    switch (argv[1][0]) {
    case 'r':
	mode = mode_read;
	break;
    case 'w':
	mode = mode_write;
	break;
    case 'p':
	mode = mode_readwrite;
	break;
    }

    int port_size = string_to_binary(argv[2], &buf[0]);
    if (port_size == 0) {
	return -1;
    }
    addr = buf[0];

    int fd = open(DEFAULT_I2C_BUS, O_RDWR);
    if (fd < 0) {
	return -1;
    }

    switch (mode) {
    case mode_read:
	{
	    int bin_size = hex_to_num(argv[3][0]);
	    if (bin_size == 0xff) {
		close(fd);
		return -1;
	    }

	    if (i2c_read(fd, addr, buf, bin_size) < 0) {
		close(fd);
		return -1;
	    }

	    binary_to_string(buf, result_buf, bin_size);
	    printf("%s\n", result_buf);
	}
	break;

    case mode_write:
	{
	    int bin_size = string_to_binary(argv[3], &buf[0]);
	    if (bin_size == 0) {
		close(fd);
		return -1;
	    }
	    if (i2c_write(fd, addr, buf, bin_size) < 0) {
		close(fd);
		return -1;
	    }
	}
	break;

    case mode_readwrite:
	{
	    int bin_size = string_to_binary(argv[3], &buf[0]);
	    if (bin_size == 0) {
		close(fd);
		return -1;
	    }
	    if (i2c_read_write(fd, addr, buf, bin_size, buf, bin_size) < 0) {
		close(fd);
		return -1;
	    }
	    binary_to_string(buf, result_buf, bin_size);
	    fprintf(stderr, "%s\n", result_buf);
	    printf("%s\n", result_buf);
	}
	break;
    }
    close(fd);

    return 0;
}

/*
 * Local variables:
 * mode: c
 * tab-width: 8
 * c-basic-offset: 4
 * coding: utf-8
 * End:
 */
/* vi: set tabstop=8: set shiftwidth=4 */
