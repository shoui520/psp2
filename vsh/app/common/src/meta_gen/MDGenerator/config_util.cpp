/*
 * tbl_config query helpers used by Session to read database configuration version.
 */
#include "md_generator.h"
#include <std/string.h>

namespace metagen {

int ReadConfigValue(dbutil::Connection *conn, int32_t key, dbutil::Value *outVal)
{
	dbutil::RefPtr<dbutil::Statement> stmt;
	int ret;

	if (conn->Prepare(paf::string("SELECT val FROM tbl_config WHERE ikey=?"), &stmt) != 0) {
		ret = SCE_METAGEN_CONFIG_ERROR_FAILED;
	} else {
		dbutil::Value bindVal = { SQLITE_INTEGER, NULL, 0, { 0 } };
		bindVal.data.integer = key;

		ret = stmt->Bind(1, &bindVal, false);
		if (ret == 0) {
			ret = stmt->Step(1);
			if (ret != 0) {
				if (ret == 1)
					ret = SCE_METAGEN_CONFIG_ERROR_NOT_FOUND;
			} else {
				ret = stmt->GetValue(0, outVal);
			}
		}
	}
	return ret;
}

int ReadConfigInt(dbutil::Connection *conn, int32_t key, int32_t *outInt)
{
	dbutil::Value val;
	int ret = ReadConfigValue(conn, key, &val);

	if (ret == 0) {
		if (val.type == SQLITE_INTEGER)
			*outInt = (int32_t)val.data.integer;
		else
			ret = SCE_METAGEN_CONFIG_ERROR_FAILED;
	}
	return ret;
}

} /* namespace metagen */
