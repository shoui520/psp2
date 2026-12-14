/*
 * The board this runs on and the hardware of the target: the target's hardware
 * information is given when dfcpm starts (what it was the last time) and read from the
 * target when it can be.
 */

#ifndef HW_INFO_H
#define HW_INFO_H

#define HW_INFO_NONE		0
#define HW_INFO_GIVEN		1	/* what was kept of an earlier run */
#define HW_INFO_READ		2	/* the target's own answer */

#define HW_INFO_TRIES		5

void hw_info_set(int hw_info);
int hw_info_get(void);
void hw_info_term(void);
int hw_info_board_id(void);
int hw_info_board_class(void);
int hw_info_is_stopped(void);
void hw_info_stop(void);
int hw_info_target_down(void);
int hw_info_init(int hw_info);
int hw_info_read(void);
int hw_info_update(void);

#endif /* HW_INFO_H */
