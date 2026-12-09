MOD_NAME     := scePdWlanBtLab
MODULE_NID   := 0xf115620e
SRCS         := scePdWlanBtLab.c
ASM_SRCS     := payloads.S
EXPORT_ORDER := 0xdd67544 0xf92208a1 0x0
FLOAT_ABI    := hard
EXTRA_CFLAGS := -fstack-protector-strong

ifdef WLANBT_MFG_AX_BIN
EXTRA_ASFLAGS += -DWLANBT_MFG_AX_BIN='"$(WLANBT_MFG_AX_BIN)"'
endif
ifdef WLANBT_MFG_WX_BIN
EXTRA_ASFLAGS += -DWLANBT_MFG_WX_BIN='"$(WLANBT_MFG_WX_BIN)"'
endif

include ../pd_common.mk
