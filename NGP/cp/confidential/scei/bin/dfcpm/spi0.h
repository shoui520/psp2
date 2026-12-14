/*
 * The board's controller on SPI0, reached through two functions of the GPIO driver: one
 * asks it for bytes, the other gives it bytes.
 */

#ifndef SPI0_H
#define SPI0_H

#include <sys/types.h>

#define SPI0_BYTES_MAX		16
#define SPI0_REPLY_SIZE		20	/* three bytes of header, the bytes, their sum */
#define SPI0_REPLY_BYTES	3	/* where a reply's bytes start */

void spi0_get_version(int *first, int *second, int *third);
int spi0_term(void);
ssize_t spi0_ask(u_int8_t *reply, unsigned int size, u_int8_t command);
int spi0_init(void);
int spi0_tell(const void *bytes, size_t size, u_int8_t command);

#endif /* SPI0_H */
