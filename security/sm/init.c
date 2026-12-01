/*
 * The stack protector's guard, set by crt0.S from Bigmac's random number register.
 */

#include "sm.h"

unsigned int __stack_chk_guard;
