# Self-contained top-level Makefile for NGP/kermit/
# Builds factTest (including psp2cgc-compiled GXP shaders, libpd, and SCE PRX/SELF)
# with zero dependency on sys/ or vsh/.

.PHONY: all shaders factTest clean

all: factTest

shaders:
	$(MAKE) -C src/application/factTest shaders

factTest:
	$(MAKE) -C src/application/factTest

clean:
	$(MAKE) -C src/application/factTest clean
