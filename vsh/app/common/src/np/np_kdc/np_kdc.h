/*
 * SceNpKdc's interface: the license key delivery client the game plugin loads
 * (SCE_SYSMODULE_INTERNAL_NP_KDC) to fetch a license again from the store, and the settings
 * application calls to activate the console. No SDK header and no record name its functions;
 * the prototypes are taken from the callers and from the library itself, and the names are
 * the NID's.
 */
#ifndef _NP_KDC_H
#define _NP_KDC_H

#include <scetypes.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the library started on the work memory given to it */
int SceNpKdc_26F8A1B9(SceSize workSize, void *work);

/* the library stopped */
int SceNpKdc_06CB1007(void);

/* the console activated for the account; the server's console counts in *maxConsole, *currentConsole */
int SceNpKdc_D8903721(SceUInt32 *maxConsole, SceUInt32 *currentConsole, const char *epw);

/* the console's activation renewed (force: even when the old one cannot be removed) */
int SceNpKdc_23521D81(SceUInt32 *maxConsole, SceUInt32 *currentConsole, const char *epw, int force);

/*
 * contentId's license fetched with the store session's EPW into buf, its size in *licenseSize;
 * the console is activated first when it is not, its console counts in *maxConsole, *currentConsole
 */
int SceNpKdc_78E56B9B(const char *contentId, const char *epw, void *buf, SceSize bufSize,
		      SceSize *licenseSize, SceUInt32 *maxConsole, SceUInt32 *currentConsole);

/* the same from the computer the console is connected to over MTP */
int SceNpKdc_A1441E8C(const char *contentId, void *buf, SceSize bufSize, SceSize *licenseSize,
		      SceUInt32 *maxConsole, SceUInt32 *currentConsole);

/* the request under way aborted */
int SceNpKdc_C3B78C87(void);

#ifdef __cplusplus
}
#endif

#endif /* _NP_KDC_H */
