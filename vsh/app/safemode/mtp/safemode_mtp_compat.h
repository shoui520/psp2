/*
 * safemode_mtp_compat.h: SafeMode-only compile-time overrides for shared libmtp
 * sources (USB-only, no NetMtp or background copy idle timer).
 */
#ifndef SAFEMODE_MTP_COMPAT_H
#define SAFEMODE_MTP_COMPAT_H

#ifdef __cplusplus
extern "C" {
#endif

static __inline __attribute__((always_inline)) void safemode_mtp_noop_void(void)
{
}

static __inline __attribute__((always_inline)) int safemode_mtp_noop_int(void)
{
	return 0;
}

#ifdef __cplusplus
}
#endif

#define mtpBgCopyRestartIdleTimer		safemode_mtp_noop_int
#define NetMtpExpandSocketSendTimeout		safemode_mtp_noop_void
#define NetMtpResetSocketSendTimeout		safemode_mtp_noop_void
#define NetMtpExpandSocketReceiveTimeout	safemode_mtp_noop_void
#define NetMtpResetSocketReceiveTimeout		safemode_mtp_noop_void

#endif
