#pragma once

#include <arm_neon.h>
#include <stdint.h>

static const uint32_t kWpNeonAbsMaskBits = 0x7fffffffu;
static const uint32x4_t kWpNeonAbsMask = vld1q_dup_u32(&kWpNeonAbsMaskBits);
