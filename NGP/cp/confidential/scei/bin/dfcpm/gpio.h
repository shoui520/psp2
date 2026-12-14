/*
 * The pins the kernel's sce_gpio driver gives as files: a level is written and read as
 * a digit and a line feed.
 */

#ifndef GPIO_H
#define GPIO_H

#include <sys/types.h>

#define GPIO_HIGH		"1\n"
#define GPIO_LOW		"0\n"

int gpio_write(const char *path, const char *level);
ssize_t gpio_read(const char *path, void *bytes, size_t size);

#endif /* GPIO_H */
