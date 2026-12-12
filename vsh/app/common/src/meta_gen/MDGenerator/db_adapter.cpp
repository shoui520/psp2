/*
 * DbAdapter: SQLite/SceDbutil transaction batching and SQL builder/executor.
 */
#include "md_generator.h"
#include <std/stdlib.h>
#include <std/string.h>
#include <dbutil/rowid_result.h>
#include <dbutil/record.h>

namespace metagen {

DbAdapter::DbAdapter()
{
}

DbAdapter::~DbAdapter()
{
}

int DbAdapter::Rollback(DbContext *ctx)
{
	if (ctx == NULL || ctx->connPtr == NULL || ctx->cfgPtr == NULL || *ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t mode = ctx->cfgPtr->txMode;
	if (mode == 1 || mode == 2)
		return (*ctx->connPtr)->Rollback();
	return SCE_METAGEN_ERROR_INVALID_TX_MODE;
}

int DbAdapter::Commit(DbContext *ctx)
{
	if (ctx == NULL || ctx->connPtr == NULL || ctx->cfgPtr == NULL || *ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t mode = ctx->cfgPtr->txMode;
	if (mode == 1 || mode == 2)
		return (*ctx->connPtr)->Commit();
	return SCE_METAGEN_ERROR_INVALID_TX_MODE;
}

int DbAdapter::FlushTx(DbContext *ctx)
{
	if (ctx == NULL || ctx->cfgPtr == NULL || ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t mode = ctx->cfgPtr->txMode;
	if (mode != 1 && mode != 2)
		return SCE_METAGEN_ERROR_INVALID_TX_MODE;

	if (ctx->cfgPtr->flushCb != NULL) {
		if (ctx->cfgPtr->flushCb(ctx->cfgPtr->flushArg) != 0)
			return Commit(ctx);
		return Rollback(ctx);
	}
	return 0;
}

int DbAdapter::StepTxCount(DbContext *ctx)
{
	if (ctx == NULL || ctx->cfgPtr == NULL || ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	if (ctx->cfgPtr->txMode != 1)
		return SCE_METAGEN_ERROR_INVALID_TX_MODE;

	uint32_t count = *ctx->txCountPtr;
	if (count < ctx->cfgPtr->batchLimit && count < 100) {
		*ctx->txCountPtr = count + 1;
		return 0;
	}

	int ret = FlushTx(ctx);
	if (ret == 0)
		*ctx->txCountPtr = 0;
	return ret;
}

int DbAdapter::ConvertFieldToValue(const MetadataField *field, dbutil::Value *val)
{
	if (field == NULL || val == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	switch (field->type) {
	case 1:
		if (field->size == 8)
			val->data.integer = *(const SceInt64 *)field->data;
		else if (field->size == 4)
			val->data.integer = *(const int32_t *)field->data;
		val->size = (int)field->size;
		val->type = SQLITE_INTEGER;
		break;
	case 2:
	case 4:
		val->data.text = (const char *)field->data;
		val->type = SQLITE_TEXT;
		val->size = (int)field->size;
		break;
	case 3:
		val->data.blob = field->data;
		val->type = SQLITE_BLOB;
		val->size = (int)field->size;
		break;
	case 5:
		if (field->size == 8)
			val->data.real = *(const double *)field->data;
		else
			val->data.real = *(const float *)field->data;
		val->size = (int)field->size;
		val->type = SQLITE_FLOAT;
		break;
	case 6:
		val->type = SQLITE_NULL;
		break;
	default:
		break;
	}
	return 0;
}

int DbAdapter::BuildUpdateClause(int32_t count, const MetadataField *fields,
				 paf::string *setClause, dbutil::Value *values)
{
	int ret = 0;

	if (fields == NULL || setClause == NULL || values == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t valIdx = 0;
	for (int32_t i = 0; i < count; i++) {
		if (!fields[i].isKey && !fields[i].name.empty()) {
			if (valIdx != 0)
				*setClause = *setClause + " , ";
			*setClause = *setClause + fields[i].name + " = " + " ? ";
			values[valIdx].name = fields[i].name.c_str();
			values[valIdx].size = (int)fields[i].size;
			ret = ConvertFieldToValue(&fields[i], &values[valIdx]);
			if (ret != 0)
				break;
			valIdx++;
		}
	}

	for (int32_t i = 0; i < count; i++) {
		if (fields[i].isKey && !fields[i].name.empty()) {
			values[valIdx].name = fields[i].name.c_str();
			values[valIdx].size = (int)fields[i].size;
			ret = ConvertFieldToValue(&fields[i], &values[valIdx]);
			if (ret != 0)
				break;
			valIdx++;
		}
	}

	return ret;
}

int DbAdapter::BuildInsertClause(int32_t count, const MetadataField *fields,
				 paf::string *colsClause, paf::string *valsClause,
				 dbutil::Value *values)
{
	int ret = 0;

	if (colsClause == NULL || valsClause == NULL || values == NULL || fields == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	*colsClause = "(";
	*valsClause = "(";

	for (int32_t i = 0; i < count; i++) {
		if (!fields[i].name.empty()) {
			if (i != 0) {
				*colsClause = *colsClause + ", ";
				*valsClause = *valsClause + ", ";
			}
			*colsClause = *colsClause + fields[i].name;
			*valsClause = *valsClause + " ? ";
			values[i].name = fields[i].name.c_str();
			values[i].size = (int)fields[i].size;
			ret = ConvertFieldToValue(&fields[i], &values[i]);
			if (ret != 0)
				break;
		}
	}

	*colsClause = *colsClause + ")";
	*valsClause = *valsClause + ")";
	return ret;
}

int DbAdapter::BuildWhereClause(int32_t count, const MetadataField *fields,
				paf::string *whereClause, dbutil::Value *values)
{
	int ret = 0;

	if (fields == NULL || whereClause == NULL || values == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t valIdx = 0;
	for (int32_t i = 0; i < count; i++) {
		if (fields[i].isKey) {
			if (valIdx != 0)
				*whereClause = *whereClause + " and ";
			*whereClause = *whereClause + fields[i].name + " = " + " ? ";
			values[valIdx].name = fields[i].name.c_str();
			values[valIdx].size = (int)fields[i].size;
			ret = ConvertFieldToValue(&fields[i], &values[valIdx]);
			if (ret != 0)
				break;
			valIdx++;
		}
	}

	return ret;
}

int DbAdapter::Begin(DbContext *ctx, int32_t mode)
{
	if (ctx == NULL || ctx->connPtr == NULL || ctx->cfgPtr == NULL || *ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int32_t txMode = ctx->cfgPtr->txMode;
	if (txMode == 1 || txMode == 2)
		return (*ctx->connPtr)->Begin(mode);
	return SCE_METAGEN_ERROR_INVALID_TX_MODE;
}

int DbAdapter::EnsureTx(DbContext *ctx)
{
	int ret = 0;

	if (ctx == NULL || ctx->cfgPtr == NULL || ctx->connPtr == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	if (ctx->cfgPtr->txMode != 1)
		return SCE_METAGEN_ERROR_INVALID_TX_MODE;

	if (*ctx->txCountPtr == 0) {
		ret = Begin(ctx, DBUTIL_TRANSACTION_DEFERRED);
		if (ret == 0)
			(*ctx->txCountPtr)++;
	}
	return ret;
}

int DbAdapter::UpsertRow(DbContext *ctx, const paf::string *table, MetadataField *fields,
			 int32_t count, SceInt64 *outRowid)
{
	int ret;
	dbutil::Value *whereVals = NULL;
	dbutil::Value *allVals = NULL;
	SceInt64 existingRowid = 0;
	bool noWhere = false;

	do {
		if (ctx == NULL || ctx->connPtr == NULL || *ctx->connPtr == NULL || outRowid == NULL) {
			ret = SCE_METAGEN_ERROR_INVALID_ARG;
			break;
		}

		EnsureTx(ctx);

		if (count == 0) {
			ret = SCE_METAGEN_ERROR_NO_FIELDS;
			break;
		}

		if (ctx->mrid != 0) {
			if (sce_paf_strcmp(table->c_str(), paf::string("tbl_Music").c_str()) == 0 ||
			    sce_paf_strcmp(table->c_str(), paf::string("tbl_VPContent").c_str()) == 0 ||
			    sce_paf_strcmp(table->c_str(), paf::string("tbl_AVContentList").c_str()) == 0) {
				paf::string mridWhere;
				paf::string setClause;
				paf::string sql;

				mridWhere = "mrid = ?";
				int32_t total = count + 1;
				MetadataField *tmpFields =
					(MetadataField *)sce_paf_malloc(sizeof(MetadataField) * total);
				if (tmpFields == NULL) {
					ret = SCE_METAGEN_ERROR_NO_MEMORY;
					break;
				}

				MetadataField mridField;
				mridField.isKey = true;
				mridField.type = 1;
				mridField.name = "mrid";
				mridField.data = &ctx->mrid;
				mridField.size = sizeof(SceInt64);

				sce_paf_memcpy(&tmpFields[0], &mridField, sizeof(MetadataField));
				sce_paf_memcpy(&tmpFields[1], fields, sizeof(MetadataField) * count);
				for (int32_t i = 0; i < count; i++)
					tmpFields[i + 1].isKey = false;

				allVals = (dbutil::Value *)sce_paf_malloc(sizeof(dbutil::Value) * total);
				if (allVals == NULL) {
					ret = SCE_METAGEN_ERROR_NO_MEMORY;
					break;
				}
				sce_paf_memset(allVals, 0, sizeof(dbutil::Value) * total);

				ret = BuildUpdateClause(total, tmpFields, &setClause, allVals);
				if (ret != 0) {
					if (tmpFields != NULL)
						sce_paf_free(tmpFields);
					break;
				}

				sql = paf::string("update ") + *table + " set " + setClause +
				      " where " + mridWhere;

				ret = (*ctx->connPtr)->Execute(sql, total, allVals, NULL, NULL, NULL);
				if (ret == 0) {
					*outRowid = ctx->mrid;
					if (tmpFields != NULL)
						sce_paf_free(tmpFields);
					break;
				}
				sce_paf_free(allVals);
			}
		}

		{
			paf::string sql;
			paf::string whereClause;

			int32_t keyCount = 0;
			for (int32_t i = 0; i < count; i++) {
				if (fields[i].isKey)
					keyCount++;
			}

			whereVals = (dbutil::Value *)sce_paf_malloc(sizeof(dbutil::Value) * keyCount);
			if (whereVals == NULL) {
				ret = SCE_METAGEN_ERROR_NO_MEMORY;
				allVals = NULL;
				break;
			}
			sce_paf_memset(whereVals, 0, sizeof(dbutil::Value) * keyCount);

			allVals = (dbutil::Value *)sce_paf_malloc(sizeof(dbutil::Value) * count);
			if (allVals == NULL) {
				ret = SCE_METAGEN_ERROR_NO_MEMORY;
				break;
			}
			sce_paf_memset(allVals, 0, sizeof(dbutil::Value) * count);

			BuildWhereClause(count, fields, &whereClause, whereVals);

			paf::string rowidCol;
			rowidCol = " rowid ";

			if (!whereClause.empty()) {
				sql = paf::string("select ") + rowidCol + " from " + *table +
				      " where " + whereClause;
			} else {
				noWhere = true;
			}

			bool isInsert = true;
			if (!noWhere) {
				dbutil::RowidResult res;
				ret = (*ctx->connPtr)->Execute(sql, keyCount, whereVals, &res, NULL, NULL);
				if (ret != 0)
					break;

				if (!res.m_rowids.empty()) {
					for (int i = 0; i < (int)res.m_rowids.size(); i++) {
						dbutil::RefPtr<dbutil::Record> rec;
						if (res.OpenRecord(i, paf::string("*"), &rec) != 0)
							break;
						if (rec->m_rows.size() > 0)
							existingRowid = rec->m_rows[0].rowid;
						else
							existingRowid = 0;
					}
					isInsert = false;
				}
				sql = (const char *)NULL;
			}

			if (isInsert || noWhere) {
				paf::string colsClause;
				paf::string valsClause;

				ret = BuildInsertClause(count, fields, &colsClause, &valsClause, allVals);
				if (ret != 0)
					break;

				sql = paf::string("insert into ") + *table + " " + colsClause +
				      "  values " + valsClause;
			} else {
				paf::string setClause;

				ret = BuildUpdateClause(count, fields, &setClause, allVals);
				if (ret != 0)
					break;

				if (whereClause.empty()) {
					ret = SCE_METAGEN_ERROR_NO_WHERE_CLAUSE;
					break;
				}

				sql = paf::string("update ") + *table + " set " + setClause +
				      " where " + whereClause;
			}

			ret = (*ctx->connPtr)->Execute(sql, count, allVals, NULL, NULL, NULL);
			if (ret == 0) {
				SceInt64 rid;
				if (isInsert)
					rid = (*ctx->connPtr)->GetLastInsertRowid();
				else
					rid = existingRowid;
				*outRowid = rid;

				uint32_t hi = (uint32_t)((uint64_t)rid >> 32);
				if (hi == 0x02000008U || hi == 0x02000001U ||
				    hi == 0x03000008U || hi == 0x03000001U ||
				    hi == 0x01000008U || hi == 0x01000004U) {
					ctx->rowids->push_back(*outRowid);
				}
			}
		}
	} while (0);

	StepTxCount(ctx);
	if (whereVals != NULL)
		sce_paf_free(whereVals);
	if (allVals != NULL)
		sce_paf_free(allVals);
	return ret;
}

int DbAdapter::BuildDeleteWhereClause(int32_t count, const MetadataField *fields,
				      paf::string *whereClause, dbutil::Value *values)
{
	int ret = 0;

	if (fields == NULL || whereClause == NULL || values == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	for (int32_t i = 0; i < count; i++) {
		if (i != 0)
			*whereClause = *whereClause + " and ";
		*whereClause = *whereClause + fields[i].name + " = " + " ? ";
		values[i].name = fields[i].name.c_str();
		values[i].size = (int)fields[i].size;
		ret = ConvertFieldToValue(&fields[i], &values[i]);
		if (ret != 0)
			break;
	}

	return ret;
}

int DbAdapter::DeleteRow(DbContext *ctx, const paf::string *table, MetadataField *fields,
			 int32_t count)
{
	int ret;
	dbutil::Value *vals = NULL;

	if (ctx != NULL && ctx->connPtr != NULL && *ctx->connPtr != NULL) {
		EnsureTx(ctx);
		if (count != 0) {
			paf::string sql;
			paf::string whereClause;

			vals = (dbutil::Value *)sce_paf_malloc(sizeof(dbutil::Value) * count);
			if (vals != NULL) {
				sce_paf_memset(vals, 0, sizeof(dbutil::Value) * count);
				BuildDeleteWhereClause(count, fields, &whereClause, vals);
				if (!whereClause.empty()) {
					sql = paf::string("delete from ") + *table +
					      " where " + whereClause;
				}
				ret = (*ctx->connPtr)->Execute(sql, count, vals, NULL, NULL, NULL);
			} else {
				ret = SCE_METAGEN_ERROR_NO_MEMORY;
			}
		} else {
			ret = SCE_METAGEN_ERROR_NO_FIELDS;
		}
	} else {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	}

	StepTxCount(ctx);
	if (vals != NULL)
		sce_paf_free(vals);
	return ret;
}

} /* namespace metagen */
