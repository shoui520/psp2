/*
 * The root of BECore's object classes: a virtual destructor and the interface query the player
 * uses to ask an object which kind of interface it implements.
 */
#ifndef BE_OBJECT_H
#define BE_OBJECT_H

#include <scetypes.h>
#include "be_mem.h"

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

/*
 * The base of the player's properties, property sets and arrays: an object with a 48-byte name
 * buffer. Every constructor down the hierarchy clears the buffer itself; nothing in the player
 * fills it. Its objects come from the host's allocator: Sony's deleting destructors here call
 * BeMemObject's delete. The class and member names are ours: Sony's binary carries none.
 */
class BeNamedObject : public BeObject, public BeMemObject {
public:
	BeNamedObject()
	{
		m_objectId = 0;
	}

	virtual char *GetObjectName()
	{
		return m_objectName;
	}

protected:
	SceInt64 m_objectId;
	char m_objectName[48];
};

/* Makes an object of the given kind: what the player's registries hold per kind. */
typedef BeObject *(*BeObjectCreator)(int kind);

#endif
