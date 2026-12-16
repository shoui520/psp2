#ifndef SKYHOOK_POSITIONING_FILE_H
#define SKYHOOK_POSITIONING_FILE_H

#include "tile_format.h"
#include "xml_protocol.h"

#include <stdint.h>
#include <string>

namespace WPS {

/* vtable 0x81081d5c */
class PositioningFile {
public:
	/* 0x81046df4 / 0x81046e04 */
	virtual ~PositioningFile() {}

	virtual bool open() = 0;
	virtual void close() = 0;
	virtual bool isOpen() const = 0;
	virtual bool findAP(const MAC &mac, APLocation &outLoc) = 0;
	virtual bool findStaticAP(const MAC &mac, APLocation &outLoc) = 0;
	virtual bool findVenueAP(const MAC &mac, APLocation &outLoc, int32_t &outVenueId) = 0;
	virtual bool findCell(const CellId &cell, CellLocation &outLoc) = 0;
	virtual std::string toString() const = 0;

	/* 0x81013df0 */
	static PositioningFile *create(const Auth &auth, const std::string &path);
};

} /* namespace WPS */

#endif /* SKYHOOK_POSITIONING_FILE_H */
