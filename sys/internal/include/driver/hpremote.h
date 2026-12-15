/*
 * SceHpremote (os0:kd/hpremote.skprx): SceHpremoteForDriver, the headphone remote's exports, each
 * declared once with its definition as the prototype.
 */
#pragma once
#include <stdint.h>
#include <driver/ernie/syscon.h>

int sceHprmSetConnectCallback(void (*handler)(int, int, int, int, int, void *), void *arg);
int sceHprmRegisterCallback(int callback);
int sceHprmUnregisterCallback(int callback);
int sceHprmGetHpDetect(void);	/* the remote's input */
int SceHpremoteForDriver_2229EF51(void);	/* the remote's multi type */
int sceHprmIsHeadphoneExist(void);	/* status 0 */
int sceHprmIsRemoteExist(void);	/* status 1 */
int sceHprmIsMicrophoneExist(void);	/* status 2 */
int sceHprmShutdown(void);	/* headphone remote off */
int sceHprmReset(void);
int sceHprmGetInternalState(void **state);
