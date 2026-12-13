/*
 * tel_trace.cpp: trace output setup. The release build reads no configuration; the
 * debug build's trace devices (SceTelCmnTraceReal, SceTelTelCmnTraceProxy) are compiled
 * out (SceTelReg 3.650.011-CEX: 0x810299E6..0x81029A33).
 */
#include <std/string>
#include "../tel_common.h"

namespace telephony {

/* 0x810299E6 */
void telTraceInitialize(const paf::string &configFile)
{
	paf::string path;

	path = configFile;
}

/* 0x81029A2C */
void telTraceTerminate(void)
{
}

} /* namespace telephony */
