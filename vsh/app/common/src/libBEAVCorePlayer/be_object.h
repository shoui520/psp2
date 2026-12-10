/*
 * The root of BECore's object classes: a virtual destructor and the interface query the player
 * uses to ask an object which kind of interface it implements.
 */
#ifndef BE_OBJECT_H
#define BE_OBJECT_H

#include <scetypes.h>

/* An interface an object answers GetInterface with. */
typedef struct BeInterface {
	void *object;
	int kind;
	int (*getVersion)(void);		/* the interface's version */
	bool (*isKindOf)(int kind);		/* whether the interface covers kind */
} BeInterface;

class BeObject {
public:
	virtual ~BeObject() {}

	/* Fills iface with the object's interface; false when the object has none. */
	virtual bool GetInterface(BeInterface *iface)
	{
		return false;
	}
};

#endif
