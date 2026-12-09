/*
 * assert.h - NBL has no assert(): OpenSSL's asserts compile to nothing
 */
#ifndef NBL_ASSERT_H
#define NBL_ASSERT_H

#define assert(expression)	((void)0)

#endif /* NBL_ASSERT_H */
