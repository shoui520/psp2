#include "MotionMonitor.h"
#include <kernel/threadmgr.h>
#include <motion.h>
#include <sce_atomic.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include <set>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace motion {

MotionData g_motionData;
OrientationData g_orientationData;

namespace {

static const float kGravity = 9.806f;

volatile int32_t s_samplingRefCount = 0;
volatile int32_t s_magnetometerRefCount = 0;
SceUID s_monitorThreadId = -1;

class LwMutexLocker {
public:
	LwMutexLocker(SceKernelLwMutexWork *mutex)
		: m_mutex(mutex)
	{
		if (m_mutex)
			sceKernelLockLwMutex(m_mutex, 1, 0);
	}

	~LwMutexLocker()
	{
		if (m_mutex)
			sceKernelUnlockLwMutex(m_mutex, 1);
	}

private:
	SceKernelLwMutexWork *m_mutex;
};

class MotionMonitor {
public:
	MotionMonitor();
	~MotionMonitor() { sceKernelDeleteLwMutex(&m_mutex); }

	void addProvider(Provider *provider);
	void removeProvider(Provider *provider);
	void notifyProviders();
	void run();

	static int threadEntry(SceSize args, void *argp);

private:
	std::set<Provider *> m_providers;
	SceKernelLwMutexWork m_mutex;
};

MotionMonitor s_monitor;

MotionMonitor::MotionMonitor()
{
	sceKernelCreateLwMutex(&m_mutex, "SceWebKitMotionMonitor", 0x2002, 0, 0);
}

void MotionMonitor::addProvider(Provider *provider)
{
	LwMutexLocker lock(&m_mutex);
	m_providers.insert(provider);
	if (s_monitorThreadId == -1) {
		s_monitorThreadId = sceKernelCreateThread(
			"SceWebKitMotionMonitor",
			threadEntry,
			0x10000100,
			0x4000,
			0,
			0,
			0);
		MotionMonitor *self = this;
		sceKernelStartThread(s_monitorThreadId, sizeof(self), &self);
	}
}

void MotionMonitor::removeProvider(Provider *provider)
{
	LwMutexLocker lock(&m_mutex);
	m_providers.erase(provider);
}

void MotionMonitor::notifyProviders()
{
	LwMutexLocker lock(&m_mutex);
	for (std::set<Provider *>::iterator it = m_providers.begin(); it != m_providers.end(); ++it)
		(*it)->notify();
}

void MotionMonitor::run()
{
	SceMotionState prevState;
	memset(&prevState, 0, sizeof(prevState));

	do {
		sceKernelDelayThread(30000);
	} while (sceMotionGetState(&prevState) != 0);

	while (true) {
		sceKernelDelayThread(30000);
		{
			LwMutexLocker lock(&m_mutex);
			if (m_providers.empty())
				continue;
		}

		SceMotionState curState;
		if (sceMotionGetState(&curState) != 0 || curState.timestamp == prevState.timestamp)
			continue;

		double zNormSq = curState.nedMatrix.fm.z.x * curState.nedMatrix.fm.z.x
			+ curState.nedMatrix.fm.z.y * curState.nedMatrix.fm.z.y
			+ curState.nedMatrix.fm.z.z * curState.nedMatrix.fm.z.z;
		double yNormSq = curState.nedMatrix.fm.y.x * curState.nedMatrix.fm.y.x
			+ curState.nedMatrix.fm.y.y * curState.nedMatrix.fm.y.y
			+ curState.nedMatrix.fm.y.z * curState.nedMatrix.fm.y.z;
		double xNormSq = curState.nedMatrix.fm.x.x * curState.nedMatrix.fm.x.x
			+ curState.nedMatrix.fm.x.y * curState.nedMatrix.fm.x.y
			+ curState.nedMatrix.fm.x.z * curState.nedMatrix.fm.x.z;

		float downY = -(float)(curState.nedMatrix.fm.z.y / zNormSq);
		float downX = -(float)(curState.nedMatrix.fm.z.x / zNormSq);
		float downZ = -(float)(curState.nedMatrix.fm.z.z / zNormSq);
		float eastY = (float)(curState.nedMatrix.fm.y.y / yNormSq);
		double northX = curState.nedMatrix.fm.x.x / xNormSq;
		double northY = curState.nedMatrix.fm.x.y / xNormSq;
		double eastX = curState.nedMatrix.fm.y.x / yNormSq;

		double alpha;
		double beta;
		double gamma;
		if (fabsf(downY) > 0.98) {
			beta = (downY > 0.0f) ? (M_PI / 2.0) : -(M_PI / 2.0);
			alpha = atan2f((float)northX, (float)eastX);
			gamma = 0.0;
		} else {
			alpha = atan2f(-eastY, (float)northY);
			gamma = atan2f(-downX, downZ);
			beta = asinf(downY);
			if (downZ < 0.0f)
				beta = M_PI - beta;
			if (beta > M_PI / 2.0)
				beta -= M_PI;
		}
		if (alpha < 0.0)
			alpha += 2.0 * M_PI;

		g_orientationData.alpha = alpha * 180.0 / M_PI;
		g_orientationData.canProvideAlpha = true;
		g_orientationData.beta = beta * 180.0 / M_PI;
		g_orientationData.canProvideBeta = true;
		g_orientationData.gamma = gamma * 180.0 / M_PI;
		g_orientationData.canProvideGamma = true;
		g_orientationData.canProvideAbsolute = true;

		g_motionData.accelerationIncludingGravity.x = curState.acceleration.x * kGravity;
		g_motionData.accelerationIncludingGravity.canProvideX = true;
		g_motionData.accelerationIncludingGravity.y = curState.acceleration.y * kGravity;
		g_motionData.accelerationIncludingGravity.canProvideY = true;
		g_motionData.accelerationIncludingGravity.z = curState.acceleration.z * kGravity;
		g_motionData.accelerationIncludingGravity.canProvideZ = true;

		g_motionData.rotationRate.alpha = (curState.angularVelocity.z * 180.0f) / M_PI;
		g_motionData.rotationRate.canProvideAlpha = true;
		g_motionData.rotationRate.beta = (curState.angularVelocity.x * 180.0f) / M_PI;
		g_motionData.rotationRate.canProvideBeta = true;
		g_motionData.rotationRate.gamma = (curState.angularVelocity.y * 180.0f) / M_PI;
		g_motionData.rotationRate.canProvideGamma = true;

		g_motionData.canProvideInterval = true;
		g_motionData.interval = (double)((curState.hostTimestamp - prevState.hostTimestamp) / 1000ULL);

		memcpy(&prevState, &curState, sizeof(prevState));
		notifyProviders();
	}
}

int MotionMonitor::threadEntry(SceSize args, void *argp)
{
	(void)args;
	MotionMonitor *monitor = *static_cast<MotionMonitor **>(argp);
	monitor->run();
	return 0;
}

} // namespace

void startSampling()
{
	if (sceAtomicIncrement32AcqRel(&s_samplingRefCount) == 0)
		sceMotionStartSampling();
}

void stopSampling()
{
	if (sceAtomicDecrement32AcqRel(&s_samplingRefCount) == 1)
		sceMotionStopSampling();
}

void startMagnetometer()
{
	if (sceAtomicIncrement32AcqRel(&s_magnetometerRefCount) == 0)
		sceMotionMagnetometerOn();
}

void stopMagnetometer()
{
	if (sceAtomicDecrement32AcqRel(&s_magnetometerRefCount) == 1)
		sceMotionMagnetometerOff();
}

void registerProvider(Provider *provider)
{
	s_monitor.addProvider(provider);
}

void unregisterProvider(Provider *provider)
{
	s_monitor.removeProvider(provider);
}

} // namespace motion
