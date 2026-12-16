#ifndef MANX_GAMEPADS_H
#define MANX_GAMEPADS_H

namespace Manx {

class Gamepad {
public:
	virtual ~Gamepad() {}
	virtual const char *id() const = 0;
	virtual unsigned int axesLength() const = 0;
	virtual const float *axes() const = 0;
	virtual unsigned int buttonsLength() const = 0;
	virtual const float *buttons() const = 0;
};

class Gamepads {
public:
	static Gamepads *create();

	virtual ~Gamepads() {}
	virtual void sample() = 0;
	virtual unsigned int length() const = 0;
	virtual const Gamepad *item(unsigned int index) const = 0;
};

} // namespace Manx

#endif /* MANX_GAMEPADS_H */
