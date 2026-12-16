#include <motion/motion.h>
#include "MotionMonitor.h"

namespace motion {

namespace {

class MotionProviderImpl : public MotionProvider {
public:
	MotionProviderImpl(Client *client)
		: m_client(client)
		, m_started(false)
	{
	}

	virtual ~MotionProviderImpl()
	{
		stopUpdating();
	}

	virtual void startUpdating()
	{
		if (!m_started) {
			m_started = true;
			startSampling();
			registerProvider(this);
		}
	}

	virtual void stopUpdating()
	{
		if (m_started) {
			unregisterProvider(this);
			stopSampling();
			m_started = false;
		}
	}

	virtual void notify()
	{
		if (m_client)
			m_client->onUpdate(g_motionData);
	}

private:
	Client *m_client;
	bool m_started;
};

class OrientationProviderImpl : public OrientationProvider {
public:
	OrientationProviderImpl(Client *client)
		: m_client(client)
		, m_started(false)
	{
	}

	virtual ~OrientationProviderImpl()
	{
		stopUpdating();
	}

	virtual void startUpdating()
	{
		if (!m_started) {
			m_started = true;
			startSampling();
			startMagnetometer();
			registerProvider(this);
		}
	}

	virtual void stopUpdating()
	{
		if (m_started) {
			unregisterProvider(this);
			stopMagnetometer();
			stopSampling();
			m_started = false;
		}
	}

	virtual void notify()
	{
		if (m_client)
			m_client->onUpdate(g_orientationData);
	}

private:
	Client *m_client;
	bool m_started;
};

} // namespace

MotionProvider *MotionProvider::create(Client *client)
{
	return new MotionProviderImpl(client);
}

void MotionProvider::destroy(MotionProvider *provider)
{
	delete provider;
}

OrientationProvider *OrientationProvider::create(Client *client)
{
	return new OrientationProviderImpl(client);
}

void OrientationProvider::destroy(OrientationProvider *provider)
{
	delete provider;
}

} // namespace motion
