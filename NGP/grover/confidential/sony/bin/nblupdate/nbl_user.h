/*
 * nbl_user.h - NBL's error messages in a program on Linux: what NBL's own NBL_ERR() prints,
 * on the standard error
 */
#ifndef NBL_USER_H
#define NBL_USER_H

#include <stdio.h>

#define NBL_ERR(fmt, args...) \
	fprintf(stderr, " # [" __FILE__ "] %s():%d: " fmt, __func__, __LINE__, ##args)

#endif /* NBL_USER_H */
