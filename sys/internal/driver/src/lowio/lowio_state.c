/* Shared SceLowio state; mapped by module initialization (the boot loaders: set). */
#include "lowio_internal.h"

ScePervasiveMailboxRegisters *s_mailbox;
volatile SceUartClkgenRegisters *s_uartClock;
ScePervasiveVidRegisters *s_video;
ScePervasiveMiscRegisters *s_misc;
#if !LOWIO_KBL
SceKernelSpinlock s_pervasiveLock;
#endif
ScePervasiveResetRegisters *s_reset;
ScePervasive2Registers *s_pervasive2;
ScePervasiveGateRegisters *s_gate;
ScePervasiveBaseClkRegisters *s_baseClock;
