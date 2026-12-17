#include <stdint.h>
#include "DBCS.h"

uint32_t _sceCesDbcUcsDB_getUcs4(const CesDbcUcsDB_t *tbl0, const CesDbcUcsDB_t *tbl1,
				 uint32_t dbc)
{
	const CesDbcUcsDB_t *tbl;
	uint32_t dbc0, dbc1;
	uint16_t ucs0;

	for (;;) {
		tbl = tbl0 + ((tbl1 - tbl0) + 1) / 2;
		if (tbl->dbc != 0) {
			if (dbc < tbl->dbc) {
				if (tbl == tbl0)
					break;
				tbl1 = tbl - 1;
			} else if (dbc > tbl->dbc) {
				if (tbl == tbl1)
					break;
				tbl0 = tbl + 1;
			} else {
				return tbl->ucs;
			}
		} else {
			ucs0 = tbl[-1].ucs;
			dbc0 = tbl[-1].dbc;
			dbc1 = dbc0 + (uint16_t)(tbl->ucs - ucs0);
			if (dbc < dbc0) {
				if (tbl - 1 <= tbl0)
					break;
				tbl1 = tbl - 2;
			} else if (dbc > dbc1) {
				if (tbl == tbl1)
					break;
				tbl0 = tbl + 1;
			} else {
				return (uint16_t)(ucs0 + dbc - dbc0);
			}
		}
	}
	return 0;
}
