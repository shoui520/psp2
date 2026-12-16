#ifndef PSP2_COMPAT_PIXMAN_WALKER_H
#define PSP2_COMPAT_PIXMAN_WALKER_H

#include "pixman-private.h"

void
_pixman_gradient_walker_reset (pixman_gradient_walker_t *walker,
                               pixman_fixed_48_16_t      pos);

static inline uint32_t
pixman_gradient_walker_pixel_inline (pixman_gradient_walker_t *walker,
                                     pixman_fixed_48_16_t      x)
{
    int dist, idist;
    uint32_t rb_part, ag_part, alpha, color;

    if (walker->need_reset || x < walker->left_x || x >= walker->right_x)
        _pixman_gradient_walker_reset (walker, x);

    dist  = ((int)(x - walker->left_x) * walker->stepper) >> 16;
    idist = 256 - dist;

    rb_part = walker->left_rb * idist + walker->right_rb * dist;
    rb_part = (rb_part >> 8) & 0xff00ff;

    ag_part  = walker->left_ag * idist + walker->right_ag * dist;
    ag_part &= 0xff00ff00;

    color = ag_part & 0xff000000;
    alpha = ag_part >> 24;

    rb_part = rb_part * alpha + 0x800080;
    rb_part = (rb_part + ((rb_part >> 8) & 0xff00ff)) >> 8;

    ag_part = (ag_part >> 8) * alpha + 0x800080;
    ag_part = (ag_part + ((ag_part >> 8) & 0xff00ff));

    return (color | (rb_part & 0xff00ff) | (ag_part & 0xff00));
}

#define _pixman_gradient_walker_pixel pixman_gradient_walker_pixel_inline

#endif /* PSP2_COMPAT_PIXMAN_WALKER_H */
