#ifndef MANX_MOTION_MONITOR_H
#define MANX_MOTION_MONITOR_H

#include <motion/motion.h>

namespace motion {

extern MotionData g_motionData;
extern OrientationData g_orientationData;

void startSampling();
void stopSampling();
void startMagnetometer();
void stopMagnetometer();
void registerProvider(Provider *provider);
void unregisterProvider(Provider *provider);

} // namespace motion

#endif /* MANX_MOTION_MONITOR_H */
