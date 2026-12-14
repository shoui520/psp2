psp2_module(os0_kd_dbgsdio KIND kernel COMPILER gcc48 SOURCES
	dbgsdio.c
)
target_compile_options(os0_kd_dbgsdio PRIVATE -O3)

# Preserve the channel array address, including unchecked index arithmetic.
target_link_options(os0_kd_dbgsdio PRIVATE -Wl,-Tdata=0x81003000)
