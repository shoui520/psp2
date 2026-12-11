/*
 * SceAvContentHandler: the handler's session on SceMetaGen (0x81012AA4..0x81012F4C), which puts
 * the files the handler wrote into the content database. The file, class and method names are
 * ours.
 */
#include <stddef.h>
#include <scetypes.h>
#include <std/string>
#include <std/vector>
#include <thread/thread.h>
#include <module/module.h>
#include <dbutil/connection.h>
#include <meta_gen/MDGenerator/md_generator.h>
#include <libkernel/libkernel.h>
#include "avch_internal.h"

#define METAGEN_MODULE_PATH		"vs0:vsh/common/mms/meta_gen.suprx"

/* how the handler opens its database */
#define METAGEN_DB_OPEN_FLAGS		0x10000006

/* the media SceMetaGen is to promote a file as (its GenerateFileParam mediaMask) */
#define METAGEN_MEDIA_MUSIC		0x1
#define METAGEN_MEDIA_PHOTO		0x10
#define METAGEN_MEDIA_VIDEO		0x100
#define METAGEN_MEDIA_ANY		((uint32_t)-1)

/* SceMetaGen's transactions: the handler begins and ends them itself */
#define METAGEN_TX_MANUAL		2

/* the handler's storage types (getStorageType) */
#define AVCH_STORAGE_PHOTO		2
#define AVCH_STORAGE_MUSIC		3
#define AVCH_STORAGE_VIDEO		4

/* SceMetaGen's error for a generation its cancel check stopped */
#define METAGEN_ERROR_CANCELED		((int)0x80103F20)

/* how endTransaction ends it */
#define METAGEN_TX_COMMIT		0
#define METAGEN_TX_ROLLBACK		1

/* the seconds the warning counts down before it gives up */
#define AVCH_INVALID_VALUE_COUNTDOWN	5

static bool s_finishingCopy;
static bool s_receivingItem;

/* what a caller that got a value it cannot handle prints, counting down instead of asserting */
void avchWarnInvalidValue()
{
	for (int i = AVCH_INVALID_VALUE_COUNTDOWN; i >= 0; i--) {
		sceClibPrintf("\n\nAVCH: Invalid value returned. Considering to make assertion ... %d ", i);
		paf::thread::Sleep(1000);
	}
	paf::thread::Sleep(1000);
	sceClibPrintf(" ... canceled. \n");
}

MetagenSession::MetagenSession(const HostAvchCurrentParam &param)
	: m_connection(param.m_connection), m_generator(NULL), m_session(NULL),
	  m_connectionParam(NULL), m_config(NULL), m_storageType(0), m_module(NULL),
	  m_sharedConnection(param.m_connection != NULL), m_ready(false), m_param(param),
	  m_lastStatus(0)
{
	if (param.m_useMetagen) {
		paf::Module::ExtraOption option;

		m_module = new paf::Module(METAGEN_MODULE_PATH, NULL, 0, &option);
		if (m_module != NULL)
			m_ready = true;
	} else {
		m_ready = true;
	}
}

int MetagenSession::close()
{
	if (m_session != NULL && m_generator != NULL) {
		m_generator->DestroySession(m_session, false);
		m_session = NULL;
	}
	delete m_config;
	m_config = NULL;
	delete m_connectionParam;
	m_connectionParam = NULL;
	if (!m_sharedConnection && m_connection != NULL) {
		m_connection->Close();
		delete m_connection;
		m_connection = NULL;
	}
	delete m_generator;
	m_generator = NULL;
	return SCE_OK;
}

MetagenSession::~MetagenSession()
{
	close();
	if (m_param.m_useMetagen) {
		delete m_module;
		m_module = NULL;
	}
	m_ready = false;
}

/* the flush decision of the automatic transactions: never commit early */
static int onFlushDecide(void *userArg)
{
	return 0;
}

int MetagenSession::createSession()
{
	m_connectionParam = new metagen::DbConnectionParam;
	if (m_connectionParam == NULL)
		return SCE_AVCH_ERROR_NO_MEMORY;
	m_connectionParam->connection = m_connection;
	m_config = new metagen::SessionConfig;
	m_config->flushCb = onFlushDecide;
	if (m_param.m_metagenManualTx != 0) {
		m_config->flushCb = NULL;
		m_config->txMode = METAGEN_TX_MANUAL;
	}
	return m_generator->CreateSession(m_connectionParam, m_config, &m_session, true);
}

int MetagenSession::open(const paf::string &dbPath, int storageType)
{
	int ret;

	if (!m_sharedConnection) {
		m_connection = new dbutil::Connection();
		if (m_connection == NULL) {
			ret = SCE_AVCH_ERROR_NO_MEMORY;
			close();
			return ret;
		}
		ret = m_connection->Open(dbPath, METAGEN_DB_OPEN_FLAGS);
		if (ret != SCE_OK) {
			close();
			return ret;
		}
	}
	m_generator = new metagen::MDGenerator(2);
	if (m_generator == NULL) {
		ret = SCE_AVCH_ERROR_NO_MEMORY;
		close();
		return ret;
	}
	ret = createSession();
	m_storageType = storageType;
	if (ret != SCE_OK)
		close();
	return ret;
}

/* SceMetaGen's cancel check: the handler's, unless an item is being received or a copy finished */
static int onGenerateCancel(int32_t reqId)
{
	MetagenSession *session = (MetagenSession *)reqId;
	int canceled = 0;

	if (session != NULL) {
		HostAvchCancelCallback cancel = session->m_param.m_cancelCheck.m_func;

		if (cancel != NULL && !(s_receivingItem | s_finishingCopy))
			canceled = cancel(session->m_param.m_cancelCheck.m_userdata);
	}
	return canceled;
}

static void onGenerateDone(int32_t reqId, bool succeeded, void *errInfo)
{
}

/* the row the file was put in, and the generation's status */
static void onGenerateStatus(int32_t reqId, int32_t index, paf::vector<SceInt64> *rowids,
			     int32_t status, void *errInfo)
{
	MetagenSession *session = (MetagenSession *)reqId;

	if (session != NULL) {
		if (rowids != NULL && rowids->size() != 0)
			session->m_lastRowId = (*rowids)[0];
		session->m_lastStatus = status;
	}
}

int MetagenSession::generateFile(const paf::string &path, SceUInt64 *mrid)
{
	int ret;

	m_lastRowId = 0;
	if (m_generator == NULL)
		return SCE_AVCH_ERROR_NOT_INITIALIZED;

	metagen::GenerateFileParam param;

	param.reqId = (int32_t)this;
	switch (m_storageType) {
	case AVCH_STORAGE_PHOTO:
		param.mediaMask = METAGEN_MEDIA_PHOTO;
		break;
	case AVCH_STORAGE_MUSIC:
		param.mediaMask = METAGEN_MEDIA_MUSIC;
		break;
	case AVCH_STORAGE_VIDEO:
		param.mediaMask = METAGEN_MEDIA_VIDEO;
		break;
	default:
		param.mediaMask = METAGEN_MEDIA_ANY;
		break;
	}
	param.cancelCb = onGenerateCancel;
	param.reserved = 0;
	param.doneCb = onGenerateDone;
	param.statusCb = onGenerateStatus;
	if (m_param.m_heap != NULL)
		param.extraFlags = (int32_t)m_param.m_heap;
	param.filePath = path.c_str();
	if (mrid != NULL)
		param.mrid = *mrid;
	ret = m_generator->GenerateFile(m_session, &param);
	if (m_lastRowId != 0 && mrid != NULL)
		*mrid = m_lastRowId;
	if (ret == METAGEN_ERROR_CANCELED)
		ret = SCE_AVCH_ERROR_ABORTED;
	return ret;
}

int MetagenSession::beginTransaction()
{
	return m_generator->BeginTransaction(m_session, 1);
}

int MetagenSession::endTransaction(int status)
{
	switch (status) {
	case METAGEN_TX_COMMIT:
		return m_generator->CommitTransaction(m_session);
	case METAGEN_TX_ROLLBACK:
		return m_generator->RollbackTransaction(m_session);
	}
	return SCE_OK;
}

void MetagenSession::setReceivingItem(bool on)
{
	s_receivingItem = on;
}

void MetagenSession::setFinishingCopy(bool on)
{
	s_finishingCopy = on;
}
