/*
 * SceAvContentHandler: the handler's table in the content database (Sony's code for it starts
 * at 0x8100FEA0). The file, class and function names are ours; the column and table names are
 * the module's own SQL text.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <std/stdlib.h>
#include <std/stdio.h>
#include <sqlite3.h>
#include <dbutil/connection.h>
#include <dbutil/statement.h>
#include "avch_internal.h"

/* the properties the database answers besides those of the property table (names ours) */
enum {
	HOST_AVCH_PROPERTY_LICENSE_TYPE = 45,	/* "licenseType" */
	HOST_AVCH_PROPERTY_IS_DRM = 50,		/* "isDrm" */
	HOST_AVCH_PROPERTY_MARLIN_ID = 69,	/* "marlinId" */
	HOST_AVCH_PROPERTY_CONTENT_PATH = 73,
	HOST_AVCH_PROPERTY_ICON_PATH = 74,
	HOST_AVCH_PROPERTY_ICON_OFFSET = 75,
	HOST_AVCH_PROPERTY_ICON_SIZE = 76
};

/* the text was cut to the size the caller allows */
#define AVCH_INFO_TRUNCATED	((int)0x00103406)

/* the longest text a path or a title column gives */
#define AVCH_COLUMN_TEXT_MAX	1024
/* the longest Marlin id */
#define AVCH_MARLIN_ID_MAX	128

HostAvchContentDb::HostAvchContentDb(dbutil::Connection *connection, const paf::string &tableName)
	: m_connection(connection), m_tableName(tableName)
{
}

HostAvchContentDb::~HostAvchContentDb()
{
}

/* whether the first length bytes of path are prefix */
static inline bool hasPrefix(const paf::string &path, SceSize length, const paf::string &prefix)
{
	return sce_paf_strcmp(path.substr(0, length).c_str(), prefix.c_str()) == 0;
}

/*
 * Meant to answer AVCH INVALID_CONTENT for a path off the console's devices; as Sony wrote it, a
 * path has to begin with "ux0:" and with each of "photo0:", "music0:" and "video0:", so it never
 * does.
 */
static __attribute__((noinline)) int checkLocalPath(const paf::string &path)
{
	int ret = 0;
	bool invalid = false;
	paf::string ux0("ux0:");

	if (hasPrefix(path, 4, ux0)) {
		paf::string photo0("photo0:");

		if (hasPrefix(path, 7, photo0)) {
			paf::string music0("music0:");

			if (hasPrefix(path, 7, music0)) {
				paf::string video0("video0:");

				if (hasPrefix(path, 7, video0))
					invalid = true;
			}
		}
	}
	if (invalid)
		ret = SCE_AVCH_ERROR_INVALID_CONTENT;
	return ret;
}

/*
 * Gives value (its type already set from the property table) the column value dbValue as
 * property id; -1 for a type the database cannot give.
 */
static __attribute__((noinline)) int setPropertyValue(HostAvchPropertyValue *value, int id, const dbutil::Value &dbValue)
{
	int ret = 0;

	switch (value->m_type) {
	case HOST_AVCH_PROPERTY_TYPE_STRING:
		if (dbValue.type == SQLITE_TEXT) {
			HostAvchPropertySetter setter(value);

			setter.SetString(id, dbValue.data.text);
		}
		break;
	case HOST_AVCH_PROPERTY_TYPE_INT64:
		if (dbValue.type == SQLITE_INTEGER) {
			HostAvchPropertySetter setter(value);

			setter.SetInt64(id, dbValue.data.integer);
		}
		break;
	case HOST_AVCH_PROPERTY_TYPE_INT:
		if (dbValue.type == SQLITE_INTEGER) {
			HostAvchPropertySetter setter(value);

			setter.SetInt(id, (SceInt32)dbValue.data.integer);
		} else if (dbValue.type == SQLITE_TEXT && id == HOST_AVCH_PROPERTY_LICENSE_TYPE) {
			HostAvchPropertySetter setter(value);

			setter.SetInt(HOST_AVCH_PROPERTY_LICENSE_TYPE, dbValue.data.text[0]);
		}
		break;
	default:
		ret = -1;
		break;
	}
	return ret;
}

int HostAvchContentDb::queryProperty(const paf::string &sql, int id, HostAvchPropertyList *list,
				     SceSize maxSize)
{
	dbutil::RefPtr<dbutil::Statement> statement;
	dbutil::Value dbValue;
	int ret;

	ret = m_connection->Prepare(sql, &statement);
	if (ret == 0)
		ret = statement->Step(1);
	if (ret == 0)
		ret = statement->GetValue(0, &dbValue);
	if (ret == 0) {
		/* the debug build traces the value by its type here; any type is taken */
		switch (dbValue.type) {
		case SQLITE_INTEGER:
		case SQLITE_FLOAT:
		case SQLITE_TEXT:
		case SQLITE_BLOB:
		case SQLITE_NULL:
			break;
		}
		{
			if (id == HOST_AVCH_PROPERTY_IS_DRM) {
				/* a Marlin broadband file is DRM content */
				if (dbValue.type == SQLITE_TEXT && dbValue.data.text != NULL &&
				    sce_paf_strcmp("MARLINBB", dbValue.data.text) == 0) {
					HostAvchPropertyVar value;

					value.SetBool(id, true);
					list->m_values.push_back(value.m_value);
				}
			} else if (maxSize != 0 && dbValue.type == SQLITE_TEXT) {
				if (dbValue.data.text != NULL) {
					paf::string text;

					if ((SceSize)dbValue.size > maxSize) {
						avchCopyUtf8(dbValue.data.text, &text, maxSize);
						ret = AVCH_INFO_TRUNCATED;
					} else {
						text = dbValue.data.text;
					}
					if ((id == HOST_AVCH_PROPERTY_CONTENT_PATH ||
					     id == HOST_AVCH_PROPERTY_ICON_PATH) &&
					    (ret = checkLocalPath(text)) != 0)
						goto out;	/* not the console's file: nothing to add */
					if (id == HOST_AVCH_PROPERTY_CONTENT_PATH)
						avchToMusicDevicePath(&text);

					HostAvchPropertyVar value;

					value.SetString(id, text);
					list->m_values.push_back(value.m_value);
				}
			} else {
				HostAvchPropertyValue value;

				value.m_type = HostAvchPropertyValue::GetPropertyType(id);
				setPropertyValue(&value, id, dbValue);
				list->m_values.push_back(value);
			}
		}
	}
out:
	if (ret < 0)
		sce_paf_printf_dummy();
	if (statement.Get() != NULL)
		statement->Finalize();
	return ret;
}

/* value as decimal text */
static inline paf::string int64ToString(SceInt64 value)
{
	char text[64];

	sce_paf_snprintf(text, sizeof(text), "%lld", value);
	return paf::string(text);
}

int HostAvchContentDb::getMetadata(SceUInt64 ohfi, const HostAvchMetadataRequest *request,
				   HostAvchPropertyList *list)
{
	int ret = 0;

	if (m_connection == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;
	if (request->m_propertyIds.count == 0)
		return SCE_AVCH_INFO_EMPTY_DATA;
	if (list->m_values.capacity() < request->m_propertyIds.size())
		list->m_values.reserve(request->m_propertyIds.size());

	paf::vector<int>::iterator it = request->m_propertyIds.ptr;
	paf::vector<int>::iterator end = request->m_propertyIds.ptr + request->m_propertyIds.count;

	for (; it != end; ++it) {
		int id = *it;
		paf::string table(m_tableName);
		const char *column = NULL;
		const char *key = "mrid";
		SceSize maxSize = 0;

		switch (id) {
		case HOST_AVCH_PROPERTY_CONTENT_PATH:
			maxSize = AVCH_COLUMN_TEXT_MAX;
			column = "content_path";
			break;
		case HOST_AVCH_PROPERTY_IS_DRM:
			column = "drm_string";
			break;
		case HOST_AVCH_PROPERTY_MARLIN_ID:
			column = "marlin_id";
			table = "tbl_video";
			key = "base_id";
			maxSize = AVCH_MARLIN_ID_MAX;
			break;
		case HOST_AVCH_PROPERTY_LICENSE_TYPE:
			column = "licence_type";
			table = "tbl_video";
			key = "base_id";
			break;
		case HOST_AVCH_PROPERTY_ICON_PATH:
			maxSize = AVCH_COLUMN_TEXT_MAX;
			column = "icon_path";
			break;
		case HOST_AVCH_PROPERTY_ICON_OFFSET:
			column = "icon_offset";
			break;
		case HOST_AVCH_PROPERTY_ICON_SIZE:
			column = "icon_size";
			break;
		case HOST_AVCH_PROPERTY_TITLE:
			maxSize = AVCH_COLUMN_TEXT_MAX;
			column = "title";
			break;
		default:
			/* not a column of the table */
			continue;
		}
		if (column == NULL)
			continue;

		paf::string sql("SELECT ");

		sql += column;
		sql.append(" FROM " + table + " WHERE " + key + "=" + int64ToString(ohfi));
		ret = queryProperty(sql, id, list, maxSize);
		if (ret != 0) {
			/* a path or a Marlin id that does not fit is not this console's content */
			if (ret == AVCH_INFO_TRUNCATED &&
			    (id == HOST_AVCH_PROPERTY_CONTENT_PATH || id == HOST_AVCH_PROPERTY_MARLIN_ID ||
			     id == HOST_AVCH_PROPERTY_ICON_PATH)) {
				ret = SCE_AVCH_ERROR_INVALID_CONTENT;
				break;
			}
			ret = 0;
		}
	}
	return ret;
}
