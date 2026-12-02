/*
 * MDGenerator: top-level SceMetaGen API methods and directory traversal.
 */
#include "md_generator.h"
#include <dir/dir.h>

namespace metagen {

MDGenerator::MDGenerator(int32_t cacheMode)
	: m_sessions(), m_mutex("SceMetaGenMutex", 0), m_state(State_Idle), m_loader(NULL)
{
	m_loader = new PromoterLoader(cacheMode);
}

MDGenerator::~MDGenerator()
{
	if (m_loader != NULL) {
		delete m_loader;
		m_loader = NULL;
	}
	while (!m_sessions.empty()) {
		Session *s = m_sessions.back();
		m_sessions.pop_back();
		if (s != NULL)
			delete s;
	}
}

int MDGenerator::ResetState()
{
	if (m_state != State_Idle) {
		m_mutex.Lock();
		m_state = State_Idle;
		m_mutex.Unlock();
	}
	return 0;
}

int MDGenerator::CountDir(Session *session, const char *dirPath, int32_t depth,
			  uint32_t *outCount, uint32_t mediaMask)
{
	int ret = 0;

	if (session == NULL || dirPath == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (depth == 1)
		return 0;

	paf::Dir dir;
	ret = dir.Open(dirPath);
	if (ret != 0)
		return SCE_METAGEN_ERROR_DIR_OPEN;

	paf::DirEnt entry;
	while (dir.Read(&entry) == 0) {
		if (entry.type == paf::DirEnt::Type_File) {
			if (session->IsSupported(entry.name, mediaMask))
				(*outCount)++;
		} else {
			paf::string name = entry.name;
			if ((name.find(".") != paf::string::npos && name.length() == 1) ||
			    (name.find("..") != paf::string::npos && name.length() == 2))
				continue;

			paf::string base(dirPath);
			paf::string subPath = base + "/" + name;
			ret = CountDir(session, subPath.c_str(), depth - 1, outCount,
				       (uint32_t)-1);
		}
	}

	dir.Close();
	return ret;
}

int MDGenerator::SetState(int32_t newState)
{
	if (m_state != State_Idle)
		return SCE_METAGEN_ERROR_BUSY;

	m_mutex.Lock();
	m_state = newState;
	m_mutex.Unlock();
	return 0;
}

int MDGenerator::CountFiles(Session *session, const char *dirPath, int32_t depth,
			    uint32_t *outCount, uint32_t mediaMask)
{
	if (outCount == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;

	int ret = SetState(State_File);
	if (ret == 0) {
		*outCount = 0;
		ret = CountDir(session, dirPath, depth, outCount, mediaMask);
		ResetState();
	}
	return ret;
}

int MDGenerator::BeginTransaction(Session *session, int32_t mode)
{
	if (session == NULL || session->m_dbCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (!session->IsManualTx())
		return SCE_METAGEN_ERROR_NOT_MANUAL_TX;
	return session->Begin(session->m_dbCtx, mode);
}

int MDGenerator::CommitTransaction(Session *session)
{
	if (session == NULL || session->m_dbCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (!session->IsManualTx())
		return SCE_METAGEN_ERROR_NOT_MANUAL_TX;
	return session->Commit(session->m_dbCtx);
}

int MDGenerator::RollbackTransaction(Session *session)
{
	if (session == NULL || session->m_dbCtx == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (!session->IsManualTx())
		return SCE_METAGEN_ERROR_NOT_MANUAL_TX;
	return session->Rollback(session->m_dbCtx);
}

int MDGenerator::GenerateFile(Session *session, const GenerateFileParam *param)
{
	int ret;

	if (session == NULL || param == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
		ResetState();
		return ret;
	}

	ret = SetState(State_File);
	if (ret == 0) {
		paf::vector<SceInt64> rowids;

		session->m_cancelCtx->userData = param->userData;
		session->m_dbCtx->reqId = param->reqId;
		session->m_dbCtx->mediaMask = param->mediaMask;
		session->m_dbCtx->cancelCb = param->cancelCb;
		session->m_dbCtx->doneCb = param->doneCb;
		session->m_dbCtx->progressCb = param->progressCb;
		session->m_dbCtx->statusCb = param->statusCb;
		session->m_dbCtx->fallbackTable = param->fallbackTable;
		session->m_dbCtx->rowids = &rowids;
		session->m_dbCtx->fallbackMode = (int32_t)param->promoterGuid;
		session->m_dbCtx->mrid = param->mrid;

		ret = session->PromoteFile(session, param);

		bool notified = false;
		if (session->m_dbCtx->progressCb != NULL) {
			session->m_dbCtx->progressCb(param->reqId,
						     session->m_dbCtx->processedCount + 1,
						     &rowids,
						     session->m_cancelCtx->errInfo);
			notified = true;
		}
		if (session->m_dbCtx->statusCb != NULL) {
			session->m_dbCtx->statusCb(param->reqId,
						   session->m_dbCtx->processedCount + 1,
						   &rowids, ret,
						   session->m_cancelCtx->errInfo);
			notified = true;
		}
		if (notified)
			session->m_dbCtx->processedCount++;

		if (session->m_dbCtx->doneCb != NULL)
			session->m_dbCtx->doneCb(param->reqId, ret == 0,
						 session->m_cancelCtx->errInfo);
	}

	ResetState();
	return ret;
}

int MDGenerator::GenerateByName(Session *session, const GenerateByNameParam *param)
{
	int ret;

	if (session == NULL || param == NULL || param->filePath == NULL ||
	    param->promoterName == NULL) {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
		ResetState();
		return ret;
	}

	ret = SetState(State_ByName);
	if (ret == 0) {
		paf::vector<SceInt64> rowids;

		session->m_cancelCtx->userData = param->userData;
		session->m_dbCtx->reqId = param->reqId;
		session->m_dbCtx->mediaMask = param->mediaMask;
		session->m_dbCtx->cancelCb = param->cancelCb;
		session->m_dbCtx->doneCb = param->doneCb;
		session->m_dbCtx->progressCb = param->progressCb;
		session->m_dbCtx->statusCb = param->statusCb;
		session->m_dbCtx->fallbackTable = param->fallbackTable;
		session->m_dbCtx->rowids = &rowids;

		ret = session->PromoteByName(session, param);

		bool notified = false;
		if (session->m_dbCtx->progressCb != NULL) {
			session->m_dbCtx->progressCb(param->reqId,
						     session->m_dbCtx->processedCount + 1,
						     &rowids,
						     session->m_cancelCtx->errInfo);
			notified = true;
		}
		if (session->m_dbCtx->statusCb != NULL) {
			session->m_dbCtx->statusCb(param->reqId,
						   session->m_dbCtx->processedCount + 1,
						   &rowids, ret,
						   session->m_cancelCtx->errInfo);
			notified = true;
		}
		if (notified)
			session->m_dbCtx->processedCount++;

		if (session->m_dbCtx->doneCb != NULL)
			session->m_dbCtx->doneCb(param->reqId, ret == 0,
						 session->m_cancelCtx->errInfo);
	}

	ResetState();
	return ret;
}

int MDGenerator::ProcessDir(Session *session, const GenerateDirParam *param,
			    int32_t remainingDepth, int32_t currentDepth)
{
	int ret = 0;

	if (session == NULL || param == NULL)
		return SCE_METAGEN_ERROR_INVALID_ARG;
	if (currentDepth >= 8)
		return SCE_METAGEN_ERROR_DEPTH_EXCEEDED;
	if (remainingDepth == 1)
		return 0;

	paf::Dir dir;
	if (param->dirPath == NULL)
		return SCE_METAGEN_ERROR_NO_DIR_PATH;

	ret = dir.Open(param->dirPath);
	if (ret != 0)
		return SCE_METAGEN_ERROR_DIR_OPEN;

	paf::DirEnt entry;
	bool canceled = false;

	while (dir.Read(&entry) == 0 && !canceled) {
		if (entry.type == paf::DirEnt::Type_File) {
			GenerateFileParam fileParam;
			paf::string dirStr(param->dirPath);
			paf::string entryName = entry.name;
			paf::string fullPath = dirStr + "/" + entryName;

			fileParam.filePath = fullPath.c_str();
			fileParam.reqId = param->reqId;
			fileParam.mediaMask = param->mediaMask;
			fileParam.userData = param->userData;
			fileParam.cancelCb = param->cancelCb;
			fileParam.doneCb = param->doneCb;
			fileParam.progressCb = param->progressCb;
			fileParam.statusCb = param->statusCb;
			fileParam.fallbackTable = param->fallbackTable;
			fileParam.extraFlags = param->extraFlags;

			if (session->m_dbCtx->rowids != NULL)
				session->m_dbCtx->rowids->clear();

			ErrorInfo *errInfo = session->m_cancelCtx->errInfo;
			if (errInfo != NULL) {
				if (errInfo->code != 0) {
					errInfo->code = 0;
					errInfo->detail = 0;
				}
				session->m_cancelCtx->errInfo = NULL;
			}

			ret = session->PromoteFile(session, &fileParam);

			bool notified = false;
			if (session->m_dbCtx->progressCb != NULL) {
				if (ret == 0 || ret == SCE_METAGEN_ERROR_SKIPPED) {
					session->m_dbCtx->progressCb(
						param->reqId,
						session->m_dbCtx->processedCount + 1,
						session->m_dbCtx->rowids,
						session->m_cancelCtx->errInfo);
					notified = true;
				}
			}
			if (session->m_dbCtx->statusCb != NULL) {
				session->m_dbCtx->statusCb(
					param->reqId,
					session->m_dbCtx->processedCount + 1,
					session->m_dbCtx->rowids, ret,
					session->m_cancelCtx->errInfo);
				notified = true;
			}
			if (notified)
				session->m_dbCtx->processedCount++;

			if (ret == SCE_METAGEN_ERROR_NOT_PROMOTED ||
			    ret == SCE_METAGEN_ERROR_SKIPPED) {
				ret = 0;
			} else if (ret == SCE_METAGEN_ERROR_CANCELED) {
				canceled = true;
			}
		} else {
			paf::string name = entry.name;
			if ((name.find(".") != paf::string::npos && name.length() == 1) ||
			    (name.find("..") != paf::string::npos && name.length() == 2))
				continue;

			GenerateDirParam subParam;
			paf::string dirStr(param->dirPath);
			paf::string subPath = dirStr + "/" + name;

			subParam.dirPath = subPath.c_str();
			subParam.maxDepth = param->maxDepth;
			subParam.reqId = param->reqId;
			subParam.mediaMask = param->mediaMask;
			subParam.userData = param->userData;
			subParam.cancelCb = param->cancelCb;
			subParam.doneCb = param->doneCb;
			subParam.progressCb = param->progressCb;
			subParam.statusCb = param->statusCb;
			subParam.fallbackTable = param->fallbackTable;
			subParam.extraFlags = param->extraFlags;

			ret = ProcessDir(session, &subParam, remainingDepth - 1, currentDepth + 1);
		}
	}

	dir.Close();
	return ret;
}

int MDGenerator::GenerateDir(Session *session, const GenerateDirParam *param)
{
	int ret;

	if (session != NULL && param != NULL) {
		ret = SetState(State_Dir);
		if (ret == 0) {
			paf::vector<SceInt64> rowids;

			session->m_cancelCtx->userData = param->userData;
			session->m_dbCtx->reqId = param->reqId;
			session->m_dbCtx->mediaMask = param->mediaMask;
			session->m_dbCtx->cancelCb = param->cancelCb;
			session->m_dbCtx->doneCb = param->doneCb;
			session->m_dbCtx->progressCb = param->progressCb;
			session->m_dbCtx->statusCb = param->statusCb;
			session->m_dbCtx->fallbackTable = param->fallbackTable;
			session->m_dbCtx->rowids = &rowids;

			int32_t depth = param->maxDepth;
			if (depth > 8)
				depth = 8;
			else if (depth < 0)
				depth = 0;

			ret = ProcessDir(session, param, depth, 0);

			if (session->m_dbCtx->doneCb != NULL)
				session->m_dbCtx->doneCb(param->reqId, ret == 0,
							 session->m_cancelCtx->errInfo);
		}
	} else {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	}

	ResetState();
	return ret;
}

int MDGenerator::CreateSession(const DbConnectionParam *connParam, const SessionConfig *cfg,
			       Session **outSession, bool useBuiltinPromoters)
{
	int ret;

	if (connParam != NULL && cfg != NULL && outSession != NULL) {
		ret = SetState(State_CreateSession);
		if (ret == 0) {
			Session *s = new Session(connParam, cfg, useBuiltinPromoters, m_loader);
			if (s != NULL) {
				m_sessions.push_back(s);
				*outSession = s;
			} else {
				ret = SCE_METAGEN_ERROR_NO_MEMORY;
			}
		}
	} else {
		ret = SCE_METAGEN_ERROR_INVALID_ARG;
	}

	ResetState();
	return ret;
}

int MDGenerator::DestroySession(Session *session, bool skipFlush)
{
	int ret = SetState(State_DestroySession);

	if (ret == 0) {
		if (session != NULL) {
			session->SetSkipFlush(skipFlush);
			for (paf::vector<Session *>::iterator it = m_sessions.begin();
			     it != m_sessions.end(); ++it) {
				if (*it == session) {
					m_sessions.erase(it);
					delete session;
					ret = 0;
					break;
				}
			}
		} else {
			ret = SCE_METAGEN_ERROR_INVALID_ARG;
		}
	}

	ResetState();
	return ret;
}

bool MDGenerator::IsSupported(Session *session, const paf::string &fileName, uint32_t mediaMask)
{
	if (session == NULL)
		return false;
	return session->IsSupported(fileName, mediaMask);
}

int MDGenerator::UnloadPromoters()
{
	if (m_loader == NULL)
		return SCE_METAGEN_ERROR_NO_LOADER;

	int ret = SetState(State_UnloadPromoters);
	if (ret == 0)
		ret = m_loader->ForceUnload();

	ResetState();
	return ret;
}

} /* namespace metagen */
