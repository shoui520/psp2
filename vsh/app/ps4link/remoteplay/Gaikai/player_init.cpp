/*
 * Player static iostream initializer TU (part 2 of Sony's player TU split)
 * and -O0 inline helper definitions.
 */

#include <iostream>
#include <stdint.h>

void gk_player_hook_noop(void *arg)
{
	(void)arg;
}

void gk_player_pair_noop_a(void *first, void *second)
{
	(void)first;
	(void)second;
}

void gk_player_pair_noop_b(void *first, void *second)
{
	(void)first;
	(void)second;
}

void *gk_player_identity_a(void *ptr)
{
	return ptr;
}

void *gk_player_identity_b(void *ptr)
{
	return ptr;
}

uint8_t gk_player_read_flag(const uint8_t *flag)
{
	return *flag;
}

struct MediaFrameTimestamp {
	uint32_t header[8];
	float timestamp;
};

float gk_media_frame_get_timestamp(const MediaFrameTimestamp *frame)
{
	return frame->timestamp;
}
