# motionC image 02: trunk's 1.5G variant (its assert path: barkley\trunk\src\STM32(1.5G)),
# eid 0x309; selects the magnetometer type at boot (MangType). Its library patch fixes the
# I2C clock in fast mode.
# Package header: id 0x01002210, +4 = 20, size 0xc400,
# +8 0x00300000, +0xc 0x00fdc308. Reset 0x0800ca11, stack 0x20000400.
MOTION_IMAGE := 2
LIBPATCHES := ../Libraries/fwlib-1.5g.patch
