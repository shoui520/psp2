# Top-level self-contained Makefile for NGP/touch (PS Vita peri2 touch controllers)
#
# Subcomponents:
#   cypress/ - Cypress TrueTouch Gen5 rear touch controller firmware (CY8CTMA4xx,
#              ARM Cortex-M0 Thumb-1, touch_0x4428_rear_v0208.cyacd)
#   atmel/   - Atmel maXTouch register config generators (12/12 cfg_0x11/*.bin
#              byte-exact) and .enc encrypted container validator (encinfo)

.PHONY: all cypress atmel verify clean

all: cypress atmel

cypress:
	$(MAKE) -C cypress all

atmel:
	$(MAKE) -C atmel all

verify:
	$(MAKE) -C cypress verify
	$(MAKE) -C atmel verify

clean:
	$(MAKE) -C cypress clean
	$(MAKE) -C atmel clean
