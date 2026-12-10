/*
 * The MP3 decoder's unmapped-memory property. The string is Sony's; the class name is ours.
 */
#ifndef BE_MP3_UNMAPMEM_PROPERTY_H
#define BE_MP3_UNMAPMEM_PROPERTY_H

#include "be_property.h"

/* Whether the decoder initialises with unmapped memory ("mp3-initwith-unmapmem"). */
class BeMp3InitWithUnmapMemProperty : public BeProperty {
public:
	virtual ~BeMp3InitWithUnmapMemProperty();
	BeMp3InitWithUnmapMemProperty();
	bool SetSupported();
	bool Set(uint8_t flag);

	virtual BeProperty *Create()
	{
		return new BeMp3InitWithUnmapMemProperty;
	}
};

#endif
