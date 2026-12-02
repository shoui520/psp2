# os0:kd/crashdump.skprx - core file from the crash record after a crash reboot
psp2_module(os0_kd_crashdump KIND kernel COMPILER gcc48 SOURCES
	crashdump.c
)
