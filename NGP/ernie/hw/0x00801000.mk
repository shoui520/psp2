# Board 0x00801000: an early USS-1001 (PCH-2000) prototype; its only firmware, 0x01020007 of
# 2012-10-05, comes from the factory's FW 2.00 (peri1) package, with its downloader 0x0133
# Firmware versions with an update patch: 0x01020007
HW_ID := 0x00801000
# an R5F100SL (RL78/G13: the device file's own vectors, no MULHU or DIVHU), not the slim's R5F1ZCRK
BOARD := 0x00406000
CHIP := f100sl
LINKFILE_app := app/uss1001-0102.lk
LINKFILE_updater := updater/factory-0102.lk
