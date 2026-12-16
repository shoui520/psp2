#ifndef MOTION_MOTION_H
#define MOTION_MOTION_H

namespace motion {

struct MotionData {
	struct Acceleration {
		double x;
		double y;
		double z;
		bool canProvideX;
		bool canProvideY;
		bool canProvideZ;
	};

	struct RotationRate {
		double alpha;
		double beta;
		double gamma;
		bool canProvideAlpha;
		bool canProvideBeta;
		bool canProvideGamma;
	};

	Acceleration acceleration;
	Acceleration accelerationIncludingGravity;
	RotationRate rotationRate;
	bool canProvideInterval;
	double interval;
};

struct OrientationData {
	bool canProvideAlpha;
	bool canProvideBeta;
	bool canProvideGamma;
	bool canProvideAbsolute;
	double alpha;
	double beta;
	double gamma;
	bool absolute;
};

class Provider {
public:
	virtual ~Provider() {}
	virtual void startUpdating() = 0;
	virtual void stopUpdating() = 0;
	virtual void notify() = 0;
};

class MotionProvider : public Provider {
public:
	class Client {
	public:
		virtual ~Client() {}
		virtual void onUpdate(MotionData data) = 0;
	};

	static MotionProvider *create(Client *client);
	static void destroy(MotionProvider *provider);
};

class OrientationProvider : public Provider {
public:
	class Client {
	public:
		virtual ~Client() {}
		virtual void onUpdate(OrientationData data) = 0;
	};

	static OrientationProvider *create(Client *client);
	static void destroy(OrientationProvider *provider);
};

} // namespace motion

#endif /* MOTION_MOTION_H */
