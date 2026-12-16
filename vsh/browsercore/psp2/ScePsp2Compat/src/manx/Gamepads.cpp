#include <manx/Gamepads.h>

namespace Manx {

class GamepadsNone : public Gamepads {
public:
	virtual ~GamepadsNone() {}
	virtual void sample() {}
	virtual unsigned int length() const { return 0; }
	virtual const Gamepad *item(unsigned int index) const
	{
		(void)index;
		return 0;
	}
};

Gamepads *Gamepads::create()
{
	return new GamepadsNone();
}

} // namespace Manx
