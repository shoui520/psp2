# Board 0x00603000: unknown DEX/CEX model (IRS-1001), supports FW 1.800-3.740
# Firmware versions with an update patch: 0x0100060B 0x0100060D
HW_ID := 0x00603000
# PCH-1000's code (0x00406000's) as the base, for its hardware ID; the differences by HW_IS
BOARD := 0x00406000
CHIP := f1030a0
# its updater: the factory's downloader 0x0127 (keyed 0x0100060D), linked its own way
LINKFILE_updater := updater/factory.lk
