/*
 * SceVideoProfilerDrmMnv: a protected MP4's Marlin DRM, through SceLibMarlin's service.
 */
#include <scetypes.h>
#include <std/string.h>
#include <std/stdio.h>
#include <memory/heap_allocator.h>
#include <kernel/iofilemgr.h>
#include <libkernel/libkernel.h>
#include <regmgr/regmgr.h>
#include <vshbridge/vshbridge.h>
extern "C" {
#include "UCS/ces_ucs_context.h"
}

#include "videoprofiler_drm_mnv.h"
#include "videoprofiler_error.h"
#include "videoprofiler_memory.h"
#include "videoprofiler_mp4_ffl_hndl.h"

#define VIDEO_PROFILER_MNV_SERVICE_PROVIDER	"urn:marlin:organization:sne:service-provider:1"
#define VIDEO_PROFILER_MNV_ROOT			"MLN_ROOT"
#define VIDEO_PROFILER_MNV_LICENSE_DIR		"/LICENSE"
#define VIDEO_PROFILER_MNV_LICENSE_EXT		".MNL"
#define VIDEO_PROFILER_MNV_LICENSE_PATH_MAX	257
#define VIDEO_PROFILER_MNV_CONTENT_ID_MAX	49
#define VIDEO_PROFILER_MNV_CONTENT_ID_TYPE	0x10000001	/* the MTDT entry naming the content */
#define VIDEO_PROFILER_MNV_ENCODING_UTF16	1
#define VIDEO_PROFILER_MNV_ENCODING_UTF8	2
#define VIDEO_PROFILER_MNV_ACTIVATION_CHECK	400		/* decryptions between account checks */
#define VIDEO_PROFILER_MNV_MEMORY_SIZE		0xA0000
#define VIDEO_PROFILER_MNV_SECURE_MEMORY_SIZE	0x30000
#define VIDEO_PROFILER_MNV_TICKS_PER_MINUTE	60000000
#define VIDEO_PROFILER_MNV_TICKS_PER_SECOND	1000000
#define VIDEO_PROFILER_MNV_HMAC_SIZE		32

int VideoProfilerMarlinClient::s_initCount;
void *VideoProfilerMarlinClient::s_memory;
void *VideoProfilerMarlinClient::s_secureMemory;

void VideoProfilerMarlinClient::Free(void *ptr)
{
	if (ptr != NULL)
		g_videoProfilerFree(ptr);
}

void *VideoProfilerMarlinClient::Allocate(SceSize size)
{
	return g_videoProfilerMalloc(size);
}

void VideoProfilerMarlinClient::ClearRightsCache()
{
	int i;

	for (i = 0; i < VIDEO_PROFILER_MARLIN_RIGHTS_COUNT; i++) {
		m_rights[i].result = 0;
		m_rights[i].rights = NULL;
	}
}

void VideoProfilerMarlinClient::ResetContents()
{
	int i;

	m_contentCount = 0;
	for (i = 0; i < VIDEO_PROFILER_MARLIN_CONTENT_MAX; i++) {
		m_contents[i].id = -1;
		m_contents[i].data = NULL;
		m_contents[i].size = 0;
		sce_paf_memset(&m_contents[i].protection, 0, sizeof(m_contents[i].protection));
	}
}

void VideoProfilerMarlinClient::InitContext()
{
	m_session.cookie = NULL;
	m_session.transact = NULL;
	m_session.release = NULL;
	m_context.id = -1;
	m_context.session = &m_session;
}

VideoProfilerMarlinClient::VideoProfilerMarlinClient(SceSize memorySize, SceSize secureMemorySize,
						     bool initialize)
	: m_value(0), m_state(0)
{
	InitContext();
	ResetContents();
	ClearRightsCache();
	if (s_initCount != 0) {
		m_state = VIDEO_PROFILER_MARLIN_STATE_INITIALIZED;
		return;
	}
	if (initialize) {
		s_memory = memorySize != 0 ? Allocate(memorySize) : NULL;
		s_secureMemory = secureMemorySize != 0 ? Allocate(secureMemorySize) : NULL;
		if (memorySize != 0 && s_memory == NULL)
			m_state = VIDEO_PROFILER_MARLIN_STATE_ERROR;
		if (secureMemorySize != 0 && s_secureMemory == NULL)
			m_state = VIDEO_PROFILER_MARLIN_STATE_ERROR;
	} else {
		s_memory = NULL;
		s_secureMemory = NULL;
	}
	if (m_state >= 0) {
		if (SceMarlin_83B44D33(s_memory, memorySize, s_secureMemory, secureMemorySize) == 0) {
			m_state = VIDEO_PROFILER_MARLIN_STATE_INITIALIZED;
			return;
		}
		m_state = VIDEO_PROFILER_MARLIN_STATE_ERROR;
	}
	if (m_state < 0) {
		Free(s_memory);
		Free(s_secureMemory);
		s_secureMemory = NULL;
		s_memory = NULL;
		s_initCount--;
	}
}

bool VideoProfilerMarlinClient::IsContentOpen(int index)
{
	return index >= 0 && index < VIDEO_PROFILER_MARLIN_CONTENT_MAX && m_contents[index].id >= 0;
}

bool VideoProfilerMarlinClient::CloseContent(int index, int *error)
{
	bool closed = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (!IsContentOpen(index)) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
		ret = SceMarlin_49752AFE(&m_context, m_contents[index].id);
		if (ret == VIDEO_PROFILER_MARLIN_OK) {
			Free(m_contents[index].data);
			m_contents[index].data = NULL;
			sce_paf_memset(&m_contents[index], 0, sizeof(m_contents[index]));
			m_contents[index].id = -1;
			m_contentCount--;
			closed = true;
		}
	}
	if (error != NULL)
		*error = ret;
	return closed;
}

void VideoProfilerMarlinClient::CloseAllContents()
{
	int count = m_contentCount;
	int i;

	for (i = 0; i < VIDEO_PROFILER_MARLIN_CONTENT_MAX && count > 0; i++) {
		if (IsContentOpen(i)) {
			count--;
			CloseContent(i, NULL);
		}
	}
}

bool VideoProfilerMarlinClient::FreeRights(MlnRightsInfo *rights, int *error)
{
	bool freed = false;
	int ret;

	if (rights != NULL) {
		ret = SceMarlin_2FD092BD(rights);
		freed = ret == VIDEO_PROFILER_MARLIN_OK;
	} else {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	}
	if (error != NULL)
		*error = ret;
	return freed;
}

void VideoProfilerMarlinClient::ClearRights()
{
	int i;

	for (i = 0; i < VIDEO_PROFILER_MARLIN_RIGHTS_COUNT; i++) {
		m_rights[i].result = 0;
		if (m_rights[i].rights != NULL)
			FreeRights(m_rights[i].rights, NULL);
		m_rights[i].rights = NULL;
	}
}

bool VideoProfilerMarlinClient::CloseContext(int *error)
{
	bool closed = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (m_state >= VIDEO_PROFILER_MARLIN_STATE_CONTEXT) {
		ClearRights();
		CloseAllContents();
		ret = SceMarlin_23838449(&m_context);
		if (ret == VIDEO_PROFILER_MARLIN_OK) {
			InitContext();
			m_state = VIDEO_PROFILER_MARLIN_STATE_INITIALIZED;
			closed = true;
		}
	}
	if (error != NULL)
		*error = ret;
	return closed;
}

void VideoProfilerMarlinClient::Finalize()
{
	if (m_context.id != -1)
		CloseContext(NULL);
}

VideoProfilerMarlinClient::~VideoProfilerMarlinClient()
{
	ClearRights();
	CloseAllContents();
	Finalize();
	if (s_initCount == 1) {
		if (m_state >= 0)
			SceMarlin_C76DA6C0();
		Free(s_memory);
		Free(s_secureMemory);
		s_secureMemory = NULL;
		s_memory = NULL;
	}
}

void VideoProfilerMarlinClient::operator delete(void *ptr)
{
	if (ptr != NULL)
		g_videoProfilerFree(ptr);
}

void *VideoProfilerMarlinClient::operator new(size_t size)
{
	return g_videoProfilerMalloc(size);
}

bool VideoProfilerMarlinClient::OpenContext(int *error)
{
	bool opened = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (m_state == VIDEO_PROFILER_MARLIN_STATE_INITIALIZED) {
		ret = SceMarlin_A43BC777(&m_context);
		if (ret == VIDEO_PROFILER_MARLIN_OK) {
			m_state = VIDEO_PROFILER_MARLIN_STATE_CONTEXT;
			opened = true;
		}
	}
	if (error != NULL)
		*error = ret;
	return opened;
}

bool VideoProfilerMarlinClient::SetLicense(SceSize size, void *data, int *error)
{
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;
	bool set = false;

	if (data != NULL) {
		if (m_state == VIDEO_PROFILER_MARLIN_STATE_CONTEXT) {
			ret = SceMarlin_FB95B259(&m_context, size, data);
			if (ret == VIDEO_PROFILER_MARLIN_OK) {
				set = true;
				m_state = VIDEO_PROFILER_MARLIN_STATE_LICENSE;
			}
		}
	} else {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	}
	if (error != NULL)
		*error = ret;
	return set;
}

bool VideoProfilerMarlinClient::GetLicense(MlnRightsInfo **rights, int *error)
{
	Rights *cache = &m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_LICENSE];
	bool got = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (rights != NULL) {
		if (m_state >= VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
			if (cache->rights != NULL) {
				ret = cache->result;
				*rights = cache->rights;
			} else {
				*rights = NULL;
				ret = SceMarlin_A2E65A7E(&m_context, m_value, rights);
				cache->rights = *rights;
				cache->result = ret;
			}
			if (ret == VIDEO_PROFILER_MARLIN_OK)
				got = true;
		}
	} else {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	}
	if (error != NULL)
		*error = ret;
	return got;
}

bool VideoProfilerMarlinClient::GetRights(MlnRightsInfo **rights, int *error)
{
	Rights *cache = &m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_RIGHTS];
	bool got = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (rights == NULL) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_EVALUATED) {
		ret = m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_EVALUATION].result;
		*rights = m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_EVALUATION].rights;
		if (ret == VIDEO_PROFILER_MARLIN_OK)
			got = true;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
		if (cache->rights != NULL) {
			ret = cache->result;
			*rights = cache->rights;
		} else {
			*rights = NULL;
			ret = SceMarlin_92A6A48F(&m_context, m_value, rights);
			cache->rights = *rights;
			cache->result = ret;
		}
		if (ret == VIDEO_PROFILER_MARLIN_OK)
			got = true;
	}
	if (error != NULL)
		*error = ret;
	return got;
}

bool VideoProfilerMarlinClient::Evaluate(MlnRightsInfo **rights, int *error)
{
	Rights *cache = &m_rights[VIDEO_PROFILER_MARLIN_RIGHTS_EVALUATION];
	bool evaluated = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (rights != NULL) {
		if (m_state == VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
			ClearRights();
			*rights = NULL;
			ret = SceMarlin_F450D554(&m_context, m_value, rights);
			cache->rights = *rights;
			cache->result = ret;
			if (ret == VIDEO_PROFILER_MARLIN_OK) {
				m_state = VIDEO_PROFILER_MARLIN_STATE_EVALUATED;
				evaluated = true;
			}
		}
	} else {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	}
	if (error != NULL)
		*error = ret;
	return evaluated;
}

bool VideoProfilerMarlinClient::Evaluate(int *error)
{
	MlnRightsInfo *rights = NULL;

	return Evaluate(&rights, error);
}

bool VideoProfilerMarlinClient::Decrypt(int index, SceSize size, void *buffer, SceSize *decrypted,
					int *error)
{
	SceSize outputSize = size;
	bool done = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (buffer == NULL || decrypted == NULL || !IsContentOpen(index)) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_EVALUATED) {
		ret = SceMarlin_2F1E4047(&m_context, m_contents[index].id, size, buffer, &outputSize,
					 buffer);
		if (ret == VIDEO_PROFILER_MARLIN_OK) {
			done = true;
			*decrypted = outputSize;
		}
	}
	if (error != NULL)
		*error = ret;
	return done;
}

bool VideoProfilerMarlinClient::VerifyContent(int index, int *error)
{
	MlnTrackProtection *protection;
	bool verified = false;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (!IsContentOpen(index)) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
		protection = &m_contents[index].protection;
		ret = SceMarlin_EB4A1345(&m_context, m_contents[index].id, 1, protection->attributesSize,
					 (void *)protection->attributes, VIDEO_PROFILER_MNV_HMAC_SIZE,
					 (void *)protection->hmac);
		verified = ret == VIDEO_PROFILER_MARLIN_OK;
	}
	if (error != NULL)
		*error = ret;
	return verified;
}

bool VideoProfilerMarlinClient::CreateBuffer(SceSize size, const void *data, MlnBuffer **buffer,
					     int *error)
{
	bool created = false;
	int ret = VIDEO_PROFILER_MARLIN_OK;
	MlnBuffer *made;
	unsigned char *copy = NULL;

	if (data == NULL || buffer == NULL) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else {
		made = (MlnBuffer *)Allocate(sizeof(*made));
		if (made == NULL) {
			ret = VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY;
		} else {
			if (size != 0) {
				copy = (unsigned char *)Allocate(size);
				if (copy != NULL)
					sce_paf_memcpy(copy, data, size);
				else
					ret = VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY;
			}
			if (ret == VIDEO_PROFILER_MARLIN_OK) {
				made->size = size;
				created = true;
				made->data = copy;
				*buffer = made;
			}
		}
		if (!created)
			Free(made);
	}
	if (error != NULL)
		*error = ret;
	return created;
}

bool VideoProfilerMarlinClient::FreeBuffer(MlnBuffer *buffer, int *error)
{
	bool freed = false;
	int ret = VIDEO_PROFILER_MARLIN_OK;

	if (buffer != NULL) {
		Free(buffer->data);
		Free(buffer);
		freed = true;
	} else {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	}
	if (error != NULL)
		*error = ret;
	return freed;
}

bool VideoProfilerMarlinClient::OpenContent(SceSize size, const void *data, int *index, int *error)
{
	MlnTrackProtection protection;
	MlnServiceRecordValue record;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;
	int id;
	bool opened = false;
	void *copy;
	int i;

	if (data == NULL || index == NULL) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if (m_contentCount >= VIDEO_PROFILER_MARLIN_CONTENT_MAX) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY;
	} else if (m_state >= VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
		copy = Allocate(size);
		if (copy == NULL) {
			ret = VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY;
		} else {
			sce_paf_memcpy(copy, data, size);
			ret = SceMarlin_A11B25C7((const unsigned char *)copy, size, &protection);
			if (ret == VIDEO_PROFILER_MARLIN_OK) {
				sce_paf_memset(&record, 0, sizeof(record));
				record.kind = MLN_SERVICE_RECORD_SHORT;
				record.head[0] = 0;
				record.head[1] = 0;
				record.head[2] = 1;
				CreateBuffer(sce_paf_strlen((const char *)protection.contentId),
					     protection.contentId, &record.buffer, &ret);
				if (ret == VIDEO_PROFILER_MARLIN_OK) {
					ret = SceMarlin_102593F5(&m_context, &record, &id);
					if (ret == VIDEO_PROFILER_MARLIN_OK) {
						for (i = 0; i < VIDEO_PROFILER_MARLIN_CONTENT_MAX; i++) {
							if (m_contents[i].id < 0) {
								m_contentCount++;
								*index = i;
								m_contents[i].id = id;
								m_contents[i].data = copy;
								m_contents[i].size = size;
								m_contents[i].protection = protection;
								opened = true;
								break;
							}
						}
						if (i >= VIDEO_PROFILER_MARLIN_CONTENT_MAX) {
							ret = VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY;
							SceMarlin_49752AFE(&m_context, id);
						}
					}
					FreeBuffer(record.buffer, NULL);
				}
			}
			if (!opened)
				Free(copy);
		}
	}
	if (error != NULL)
		*error = ret;
	return opened;
}

bool VideoProfilerMarlinClient::VerifyContents(int *error)
{
	int count = m_contentCount;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;
	bool verified = false;
	int i;

	if (count > 0) {
		for (i = 0; i < VIDEO_PROFILER_MARLIN_CONTENT_MAX || count > 0; i++) {
			if (IsContentOpen(i)) {
				count--;
				if (!VerifyContent(i, &ret))
					break;
			}
		}
		if (ret == VIDEO_PROFILER_MARLIN_OK && count == 0)
			verified = true;
	}
	if (error != NULL)
		*error = ret;
	return verified;
}

VideoProfilerDrmMnv::VideoProfilerDrmMnv(const char *path, VideoProfilerMp4FflHndl *handle)
	: m_path(NULL), m_mutex("SceVideoProfilerDrmMnv", 0)
{
	m_path = new (VideoProfilerGetHeap()) VideoProfilerM4tPath(path);
	if (m_path == NULL)
		return;

	if (m_path->GetState() <= 0) {
		if (m_path != NULL) {
			delete m_path;
			m_path = NULL;
		}
		return;
	}
	m_handle = handle;
	sce_paf_memset(&m_license, 0, sizeof(m_license));
	m_licensePath = NULL;
	m_mode = VIDEO_PROFILER_DRM_MODE_CLOSED;
}

VideoProfilerDrmMnv::~VideoProfilerDrmMnv()
{
	if (m_licensePath != NULL)
		g_videoProfilerFree(m_licensePath);
	if (m_license.client != NULL)
		delete m_license.client;
	m_handle = NULL;
	if (m_path != NULL) {
		delete m_path;
		m_path = NULL;
	}
}

int VideoProfilerDrmMnv::OpenCipher(int track, int *cipher)
{
	int index;

	if (cipher == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_mode != VIDEO_PROFILER_DRM_MODE_PLAY)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (m_license.client == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;
	index = track - 1;
	if (!m_license.client->IsContentOpen(index))
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	*cipher = index;
	return 0;
}

int VideoProfilerDrmMnv::Unlock()
{
	m_mutex.Unlock();
	return 0;
}

int VideoProfilerDrmMnv::Lock()
{
	m_mutex.Lock();
	return 0;
}

/* whether the account the licence was bought with is still this console's */
bool VideoProfilerDrmMnv::CheckActivation()
{
	unsigned char token[16];
	char serviceProvider[256];
	MlnApiKind kind;
	MlnApiObject *object;
	MlnApiPair *list;
	MlnBuffer serviceProviderBuffer;
	MlnBuffer tokenBuffer;
	bool activated = true;

	m_mutex.Lock();
	if (m_hasAccountId) {
		sce_paf_memset(token, 0, sizeof(token));
		sce_paf_memset(serviceProvider, 0, sizeof(serviceProvider));
		kind.type = 0;
		sce_paf_memcpy(serviceProvider, VIDEO_PROFILER_MNV_SERVICE_PROVIDER,
			       sce_paf_strlen(VIDEO_PROFILER_MNV_SERVICE_PROVIDER));
		token[0] = 0;
		token[1] = 0;
		token[2] = 0;
		token[3] = sizeof(token);
		token[4] = 'A';
		token[5] = 'C';
		token[6] = 'I';
		token[7] = 'D';
		sce_paf_memcpy(&token[8], m_accountId, sizeof(m_accountId));
		if (SceMarlin_9CD4CE1E(&kind, &object, NULL) == 0) {
			list = NULL;
			serviceProviderBuffer.size = sce_paf_strlen(VIDEO_PROFILER_MNV_SERVICE_PROVIDER);
			serviceProviderBuffer.data = (unsigned char *)serviceProvider;
			tokenBuffer.size = sizeof(token);
			tokenBuffer.data = token;
			if (SceMarlin_BCED6CC4(object, &serviceProviderBuffer, &tokenBuffer, &list) == 0) {
				if (list == NULL)
					activated = false;
			} else {
				SceMarlin_CCA99803(list);
				SceMarlin_8FEB4F94(object);
				activated = false;
			}
			SceMarlin_CCA99803(list);
		}
		SceMarlin_8FEB4F94(object);
	}
	m_mutex.Unlock();
	return activated;
}

static int VideoProfilerConvertMarlinError(int error)
{
	int ret;

	switch (error) {
	case VIDEO_PROFILER_MARLIN_OK:
		ret = 0;
		break;
	case VIDEO_PROFILER_MARLIN_ERROR_NO_MEMORY:
		ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
		break;
	case VIDEO_PROFILER_MARLIN_ERROR_STATE:
	case VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT:
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		break;
	case VIDEO_PROFILER_MARLIN_ERROR_INTERNAL:
		ret = VIDEO_PROFILER_ERROR_INTERNAL;
		break;
	case 6:
	case 7:
	case 8:
	case 25:
	case 26:
	case 27:
	case 28:
	case VIDEO_PROFILER_MARLIN_LICENSE_CONDITIONAL:
	case 30:
	case 31:
	case 32:
	case 33:
	case 34:
	case 35:
	case VIDEO_PROFILER_MARLIN_LICENSE_OUT_OF_PERIOD:
		ret = VIDEO_PROFILER_ERROR_FAILED;
		break;
	case VIDEO_PROFILER_MARLIN_LICENSE_INVALID:
	case VIDEO_PROFILER_MARLIN_LICENSE_NOT_GRANTED:
		ret = VIDEO_PROFILER_ERROR_LICENSE;
		break;
	case VIDEO_PROFILER_MARLIN_LICENSE_UNSUPPORTED:
		ret = VIDEO_PROFILER_ERROR_LICENSE_UNSUPPORTED;
		break;
	default:
		ret = VIDEO_PROFILER_ERROR_FAILED;
		break;
	}
	return ret;
}

int VideoProfilerDrmMnv::Decrypt(int cipher, SceSize size, SceSize *decrypted, void *buffer)
{
	VideoProfilerMarlinClient *client;
	SceUInt64 now;
	int error = 0;
	SceSize result = 0;
	int ret;

	if (size == 0 || buffer == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (++m_decryptCount % VIDEO_PROFILER_MNV_ACTIVATION_CHECK == 0 && CheckActivation() != true)
		return VIDEO_PROFILER_ERROR_NOT_ACTIVATED;
	ret = VIDEO_PROFILER_ERROR_FAILED;
	if (m_license.client == NULL)
		return ret;
	if (m_license.client->m_state < VIDEO_PROFILER_MARLIN_STATE_EVALUATED)
		return ret;
	if (!m_license.client->IsContentOpen(cipher))
		return ret;

	if (m_license.period.notBefore != 0 || m_license.period.notAfter != 0) {
		now = sceKernelGetSystemTimeWide() - m_license.period.systemTime;
		now = m_license.period.secureTick + now;
		now -= now % VIDEO_PROFILER_MNV_TICKS_PER_MINUTE;
		if ((m_license.period.notBefore != 0 && now < m_license.period.notBefore) ||
		    (m_license.period.notAfter != 0 && now > m_license.period.notAfter))
			return VIDEO_PROFILER_ERROR_LICENSE_EXPIRED;
	}

	m_mutex.Lock();
	client = m_license.client;
	client->Decrypt(cipher, size, buffer, &result, &error);
	m_mutex.Unlock();
	*decrypted = result;
	return VideoProfilerConvertMarlinError(error);
}

int VideoProfilerDrmMnv::CloseCipher(int cipher)
{
	return 0;
}

int VideoProfilerDrmMnv::TickToDateTime(SceDateTime *time, SceRtcTick *tick)
{
	int ret = 0;

	if (time == NULL || tick == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (sceRtcSetTick(time, tick) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

int VideoProfilerDrmMnv::GetCurrentSecureTick(SceRtcTick *tick)
{
	int ret = 0;

	if (tick == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (vshRtcGetCurrentSecureTick(tick) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (tick->tick == 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

/* the licence's period: the later of its two starts and the earlier of its two ends */
void VideoProfilerDrmMnv::GetPeriod(VideoProfilerMarlinConstraints *constraints,
				    SceUInt64 *notBefore, SceUInt64 *notAfter)
{
	if (constraints == NULL || notBefore == NULL || notAfter == NULL)
		return;

	if (constraints->notBefore[0].tick != 0 && constraints->notBefore[1].tick == 0)
		*notBefore = constraints->notBefore[0].tick;
	else if (constraints->notBefore[0].tick == 0 && constraints->notBefore[1].tick != 0)
		*notBefore = constraints->notBefore[1].tick;
	else if (constraints->notBefore[0].tick != 0 && constraints->notBefore[1].tick != 0)
		*notBefore = constraints->notBefore[0].tick > constraints->notBefore[1].tick ?
				     constraints->notBefore[0].tick : constraints->notBefore[1].tick;
	else
		*notBefore = 0;

	if (constraints->notAfter[0].tick != 0 && constraints->notAfter[1].tick == 0)
		*notAfter = constraints->notAfter[0].tick;
	else if (constraints->notAfter[0].tick == 0 && constraints->notAfter[1].tick != 0)
		*notAfter = constraints->notAfter[1].tick;
	else if (constraints->notAfter[0].tick != 0 && constraints->notAfter[1].tick != 0)
		*notAfter = constraints->notAfter[0].tick < constraints->notAfter[1].tick ?
				    constraints->notAfter[0].tick : constraints->notAfter[1].tick;
	else
		*notAfter = 0;
}

int VideoProfilerDrmMnv::DateTimeToTick(SceDateTime *time, SceRtcTick *tick)
{
	int ret = 0;

	if (time == NULL || tick == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (sceRtcGetTick(time, tick) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

void VideoProfilerDrmMnv::MarlinDateToTick(SceRtcTick *tick, MlnDateTime *date)
{
	SceDateTime time;

	if (tick == NULL || date == NULL)
		return;
	time.year = date->year;
	time.month = date->month;
	time.day = date->day;
	time.hour = date->hour;
	time.minute = date->minute;
	time.second = date->second;
	time.microsecond = date->microsecond * 1000;
	sceRtcGetTick(&time, tick);
}

int VideoProfilerDrmMnv::GetConstraints(MlnRightsInfo *rights,
					VideoProfilerMarlinConstraints *constraints)
{
	int ret = VIDEO_PROFILER_MARLIN_OK;

	if (rights == NULL || constraints == NULL)
		return VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;

	sce_paf_memset(constraints, 0, sizeof(*constraints));
	if ((rights->deviceFlags & ~(MLN_DEVICE_ID | MLN_DEVICE_TRUSTED_TIME)) != 0) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if ((rights->groupFlags & ~2) != 0) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if ((rights->constraintFlags & ~(MLN_RIGHTS_NOT_BEFORE | MLN_RIGHTS_NOT_AFTER |
						 MLN_RIGHTS_NOT_LONGER_THAN)) != 0) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if ((rights->idFlags & ~3) != 0) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else if ((rights->flags & 1) != 0) {
		ret = VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;
	} else {
		if ((rights->idFlags & 1) != 0)
			constraints->idFlags |= 1;
		if ((rights->idFlags & 2) != 0)
			constraints->idFlags |= 2;
		if ((rights->constraintFlags & MLN_RIGHTS_NOT_BEFORE) != 0) {
			constraints->timeFlags |= VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE;
			MarlinDateToTick(&constraints->notBefore[0], rights->notBefore[0]);
			if (rights->notBeforeKind >= 2) {
				constraints->timeFlags |= VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE_2;
				MarlinDateToTick(&constraints->notBefore[1], rights->notBefore[1]);
			}
		}
		if ((rights->constraintFlags & MLN_RIGHTS_NOT_AFTER) != 0) {
			constraints->timeFlags |= VIDEO_PROFILER_MARLIN_TIME_NOT_AFTER;
			MarlinDateToTick(&constraints->notAfter[0], rights->notAfter[0]);
			if (rights->notAfterKind >= 2)
				MarlinDateToTick(&constraints->notAfter[1], rights->notAfter[1]);
		}
		if ((rights->constraintFlags & MLN_RIGHTS_NOT_LONGER_THAN) != 0) {
			constraints->timeFlags |= VIDEO_PROFILER_MARLIN_TIME_NOT_LONGER_THAN;
			constraints->notLongerThan = rights->notLongerThan / 60;
		}
		if ((rights->deviceFlags & MLN_DEVICE_TRUSTED_TIME) != 0)
			constraints->deviceFlags |= 1;
	}
	return ret;
}

/*
 * Checks the licence and its rights; reason says what the rights still need: 1 the secure
 * clock, 2 the period to begin, 3 to be within it, 5 the account, 6 a licence status.
 */
int VideoProfilerDrmMnv::CheckLicense(VideoProfilerMarlinConstraints *constraints, int *reason)
{
	VideoProfilerMarlinConstraints rightsConstraints;
	VideoProfilerMarlinClient *client;
	int status;
	MlnRightsInfo *license;
	MlnRightsInfo *rights;
	SceRtcTick now;
	int ret = VIDEO_PROFILER_MARLIN_ERROR_STATE;

	if (constraints == NULL || reason == NULL)
		return VIDEO_PROFILER_MARLIN_ERROR_ARGUMENT;

	*reason = 0;
	client = m_license.client;
	if (client == NULL)
		return ret;

	license = NULL;
	rights = NULL;
	status = 0;
	if (client->m_state < VIDEO_PROFILER_MARLIN_STATE_LICENSE)
		return ret;
	if (!client->GetLicense(&license, &ret))
		return ret;
	ret = GetConstraints(license, constraints);
	if (ret != VIDEO_PROFILER_MARLIN_OK)
		return VIDEO_PROFILER_MARLIN_LICENSE_INVALID;

	m_license.client->GetRights(&rights, &status);
	switch (status) {
	case VIDEO_PROFILER_MARLIN_OK:
		break;
	case VIDEO_PROFILER_MARLIN_LICENSE_CONDITIONAL:
		if (GetConstraints(rights, &rightsConstraints) != VIDEO_PROFILER_MARLIN_OK)
			ret = VIDEO_PROFILER_MARLIN_LICENSE_INVALID;
		else if (constraints->timeFlags != 0 && GetCurrentSecureTick(&now) != 0)
			*reason = 1;
		else if ((rightsConstraints.timeFlags & VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE) != 0)
			*reason = 2;
		else if ((rightsConstraints.timeFlags & (VIDEO_PROFILER_MARLIN_TIME_NOT_AFTER |
							 VIDEO_PROFILER_MARLIN_TIME_NOT_LONGER_THAN)) != 0)
			*reason = 3;
		else if ((rightsConstraints.idFlags & 1) != 0)
			*reason = 5;
		else if ((rightsConstraints.idFlags & 2) != 0)
			*reason = 6;
		break;
	case VIDEO_PROFILER_MARLIN_LICENSE_OUT_OF_PERIOD:
		ret = status;
		break;
	default:
		ret = VIDEO_PROFILER_MARLIN_LICENSE_INVALID;
		break;
	}
	return ret;
}

/* the licence file, read whole */
static inline int VideoProfilerMnvFileOpen(const char *path, SceUID **file)
{
	SceUID *fd;
	int ret = 0;

	fd = (SceUID *)g_videoProfilerMalloc(sizeof(*fd));
	if (fd != NULL) {
		sce_paf_memset(fd, 0, sizeof(*fd));
		*fd = -1;
		*fd = sceIoOpen(path, SCE_O_RDONLY, 0);
		if (*fd < 0) {
			*fd = -1;
			ret = VIDEO_PROFILER_ERROR_INTERNAL;
		}
	} else {
		ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
	}
	*file = fd;
	return ret;
}

static inline void VideoProfilerMnvFileClose(SceUID *file)
{
	if (file == NULL)
		return;
	if (*file >= 0) {
		sceIoClose(*file);
		*file = -1;
	}
	g_videoProfilerFree(file);
}

static inline int VideoProfilerMnvFileGetSize(SceUID *file, SceSize *size)
{
	int ret = VIDEO_PROFILER_ERROR_INTERNAL;
	int position;
	int end;

	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	position = sceIoLseek(*file, 0, SCE_SEEK_CUR);
	if (position >= 0) {
		end = sceIoLseek(*file, 0, SCE_SEEK_END);
		if (end >= 0 && sceIoLseek(*file, position, SCE_SEEK_SET) >= 0) {
			*size = end;
			ret = 0;
		}
	}
	return ret;
}

/* reads up to *size bytes; *size becomes the count read */
static inline int VideoProfilerMnvFileRead(SceUID *file, void *buffer, SceSize *size)
{
	SceSSize read;

	if (file == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	read = sceIoRead(*file, buffer, *size);
	if (read < 0)
		return VIDEO_PROFILER_ERROR_INTERNAL;
	*size = read;
	return 0;
}

int VideoProfilerDrmMnv::LoadLicense(const char *path)
{
	int ret = VIDEO_PROFILER_ERROR_FAILED;
	void *data = NULL;
	SceSize size = 0;
	SceUID *file;
	SceSize length;
	int error;

	if (path == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_license.client == NULL ||
	    m_license.client->m_state != VIDEO_PROFILER_MARLIN_STATE_INITIALIZED)
		return ret;

	length = 0;
	ret = VideoProfilerMnvFileOpen(path, &file);
	if (ret != 0) {
		VideoProfilerMnvFileClose(file);
		file = NULL;
	}
	if (ret == VIDEO_PROFILER_ERROR_INTERNAL) {
		ret = VIDEO_PROFILER_ERROR_NO_LICENSE;
	} else if (ret == 0) {
		ret = VideoProfilerMnvFileGetSize(file, &length);
		size = 0;
		if (ret == 0) {
			data = g_videoProfilerMalloc(length + 1);
			if (data != NULL) {
				sce_paf_memset(data, 0, length + 1);
				ret = VideoProfilerMnvFileRead(file, data, &length);
				if (ret == 0)
					size = length;
			} else {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			}
		}
	}
	VideoProfilerMnvFileClose(file);
	if (ret == 0 && data == NULL)
		ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (ret == 0 && !m_license.client->OpenContext(&error))
		ret = VideoProfilerConvertMarlinError(error);
	if (ret == 0 && m_license.client->m_state == VIDEO_PROFILER_MARLIN_STATE_CONTEXT) {
		if (!m_license.client->SetLicense(size, data, &error)) {
			m_license.client->CloseContext(NULL);
			ret = VideoProfilerConvertMarlinError(error);
		}
		if (ret == 0)
			sce_paf_memset(&m_license.period, 0, sizeof(m_license.period));
	}
	if (data != NULL)
		g_videoProfilerFree(data);
	return ret;
}

int VideoProfilerDrmMnv::GetLicenseInfo(VideoProfilerDrmLicenseInfo *info)
{
	VideoProfilerMarlinConstraints constraints;
	VideoProfilerDrmLicenseInfo result;
	SceDateTime time;
	SceRtcTick now;
	SceRtcTick notBefore;
	SceRtcTick notAfter;
	SceUInt64 remaining;
	int reason;
	int licenseResult;
	bool done = false;
	int ret;

	if (info == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	reason = 0;
	sce_paf_memset(&constraints, 0, sizeof(constraints));
	sce_paf_memset(&result, 0, sizeof(result));
	result.status = VIDEO_PROFILER_DRM_LICENSE_VALID;
	result.drmType = VIDEO_PROFILER_DRM_TYPE_MNV;
	if (m_license.client == NULL || m_licensePath == NULL) {
		ret = VIDEO_PROFILER_ERROR_FAILED;
	} else {
		ret = 0;
		if (m_license.client->m_state < VIDEO_PROFILER_MARLIN_STATE_LICENSE) {
			ret = LoadLicense(m_licensePath);
			if (ret == VIDEO_PROFILER_ERROR_NO_LICENSE) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_DENIED;
				done = true;
			} else if (ret == VIDEO_PROFILER_ERROR_LICENSE_UNSUPPORTED) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_UNSUPPORTED;
				done = true;
			}
		}
		if (ret == 0 && !done) {
			licenseResult = CheckLicense(&constraints, &reason);
			GetPeriod(&constraints, &notBefore.tick, &notAfter.tick);
			now.tick = 0;
			if ((notBefore.tick != 0 || notAfter.tick != 0) && GetCurrentSecureTick(&now) != 0)
				now.tick = 0;
			now.tick -= now.tick % VIDEO_PROFILER_MNV_TICKS_PER_MINUTE;

			if (notAfter.tick != 0 && reason != 1 && notAfter.tick >= now.tick) {
				remaining = (notAfter.tick - now.tick) / VIDEO_PROFILER_MNV_TICKS_PER_SECOND;
				if (remaining >= 0xFFFFFFFF)
					remaining = 0xFFFFFFFF;
				result.hasRemainingSeconds = true;
				result.remainingSeconds = (SceUInt32)remaining;
			}
			if (notBefore.tick != 0) {
				ret = TickToDateTime(&time, &notBefore);
				if (ret == 0) {
					sce_paf_memcpy(&result.startTime, &time, sizeof(time));
					result.hasStartTime = true;
				}
			}
			if (ret == 0 && notAfter.tick != 0) {
				ret = TickToDateTime(&time, &notAfter);
				if (ret == 0) {
					sce_paf_memcpy(&result.endTime, &time, sizeof(time));
					result.hasEndTime = true;
				}
			}
		}
		if (ret == 0 && !done) {
			result.playCount = (constraints.timeFlags &
					    VIDEO_PROFILER_MARLIN_TIME_NOT_LONGER_THAN) != 0 ?
					   constraints.notLongerThan * 60 : 0;
			result.hasPlayCount = (constraints.timeFlags &
					       VIDEO_PROFILER_MARLIN_TIME_NOT_LONGER_THAN) != 0;
			result.hasSecondPeriod = (constraints.timeFlags &
						  VIDEO_PROFILER_MARLIN_TIME_NOT_BEFORE_2) != 0;

			if (licenseResult == VIDEO_PROFILER_MARLIN_LICENSE_INVALID) {
				ret = VIDEO_PROFILER_ERROR_LICENSE;
				result.status = VIDEO_PROFILER_DRM_LICENSE_INVALID;
			} else if (licenseResult == VIDEO_PROFILER_MARLIN_LICENSE_OUT_OF_PERIOD) {
				if (now.tick > notAfter.tick) {
					result.status = VIDEO_PROFILER_DRM_LICENSE_EXPIRED;
					done = true;
				} else if (now.tick >= notBefore.tick) {
					result.status = VIDEO_PROFILER_DRM_LICENSE_DENIED;
					done = true;
				} else {
					result.status = VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD;
					done = true;
				}
			} else if (licenseResult != VIDEO_PROFILER_MARLIN_OK) {
				ret = VIDEO_PROFILER_ERROR_FAILED;
			}
		}
		if (ret == 0 && !done) {
			if (reason == 1) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_CLOCK_REQUIRED;
			} else if (reason == 2) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD;
			} else if (reason == 3) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_EXPIRED;
			} else if (reason == 5) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_NOT_ACTIVATED;
				if (CheckActivation())
					result.status = VIDEO_PROFILER_DRM_LICENSE_ACTIVATED;
				if (m_mode == VIDEO_PROFILER_DRM_MODE_CLOSED) {
					if (now.tick > notAfter.tick)
						result.status = VIDEO_PROFILER_DRM_LICENSE_EXPIRED;
					else if (now.tick < notBefore.tick)
						result.status = VIDEO_PROFILER_DRM_LICENSE_BEFORE_PERIOD;
				}
			} else if (reason == 6) {
				result.status = VIDEO_PROFILER_DRM_LICENSE_DENIED;
			}
		}
	}
	*info = result;
	if (ret == VIDEO_PROFILER_ERROR_LICENSE || ret == VIDEO_PROFILER_ERROR_NO_LICENSE ||
	    ret == VIDEO_PROFILER_ERROR_LICENSE_UNSUPPORTED)
		ret = 0;
	return ret;
}

void VideoProfilerDrmMnv::ApplyOutputControl(MlnOutputControl *control,
					     VideoProfilerDrmLicenseFlags *flags)
{
	if (control == NULL || flags == NULL || control->kind != MLN_OUTPUT_CONTROL_BASIC_CCI)
		return;

	if ((control->flags & MLN_OUTPUT_CONTROL_EPN) != 0) {
		if (control->basic.epn == 0)
			flags->moveAllowed = 0;
		if (control->basic.epn == 1)
			flags->moveAllowed = 1;
	}
	if ((control->flags & MLN_OUTPUT_CONTROL_CCI) != 0) {
		if (control->basic.cci == 0)
			flags->copyControl = 1;
		if (control->basic.cci == 1)
			flags->copyControl = 2;
		if (control->basic.cci == 2)
			flags->copyControl = 2;
		if (control->basic.cci == 3)
			flags->copyControl = 2;
	}
	if ((control->flags & MLN_OUTPUT_CONTROL_IMAGE_CONSTRAINT) != 0) {
		if (control->basic.imageConstraintToken == 0)
			flags->constrainedImage = 1;
		if (control->basic.imageConstraintToken == 1)
			flags->constrainedImage = 0;
	}
	if ((control->flags & MLN_OUTPUT_CONTROL_APS) != 0) {
		if (control->basic.aps == 0)
			flags->analogProtection = 0;
		if (control->basic.aps == 1)
			flags->analogProtection = 1;
		if (control->basic.aps == 2)
			flags->analogProtection = 2;
		if (control->basic.aps == 3)
			flags->analogProtection = 3;
	}
	if ((control->flags & MLN_OUTPUT_CONTROL_DIGITAL_ONLY) != 0) {
		if (control->basic.digitalOnlyToken == 0)
			flags->digitalOnly = 0;
		if (control->basic.digitalOnlyToken == 1)
			flags->digitalOnly = 1;
	}
}

int VideoProfilerDrmMnv::GetOutputControls(MlnRightsInfo *rights, VideoProfilerDrmLicenseFlags *flags)
{
	SceUInt32 i;

	if (rights == NULL || flags == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	flags->moveAllowed = 1;
	flags->copyControl = 1;
	flags->analogOutputAllowed = false;
	flags->digitalOutputAllowed = false;
	flags->analogProtection = 0;
	flags->constrainedImage = 0;
	flags->digitalOnly = 0;
	for (i = 0; i < rights->obligationCount; i++) {
		if (rights->obligations[i].type == MLN_OBLIGATION_OUTPUT_CONTROL)
			ApplyOutputControl(rights->obligations[i].data.control, flags);
		else if ((rights->obligations[i].flags & 1) != 0)
			return VIDEO_PROFILER_ERROR_FAILED;
	}
	for (i = 0; i < rights->permissionCount; i++) {
		if (rights->permissions[i].type == MLN_PERMISSION_OUTPUT_CONTROL_OVERRIDE)
			ApplyOutputControl(rights->permissions[i].control, flags);
		else if ((rights->permissions[i].flags & 1) != 0)
			return VIDEO_PROFILER_ERROR_FAILED;
	}
	for (i = 0; i < rights->callbackCount; i++) {
		if ((rights->callbacks[i].flags & 1) != 0)
			return VIDEO_PROFILER_ERROR_FAILED;
	}
	return 0;
}

int VideoProfilerDrmMnv::GetLicenseFlags(VideoProfilerDrmLicenseFlags *flags)
{
	MlnRightsInfo *rights;
	int error;
	int ret;

	if (flags == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_license.client == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;

	error = 0;
	rights = NULL;
	if (m_license.client->m_state < VIDEO_PROFILER_MARLIN_STATE_LICENSE)
		return VIDEO_PROFILER_ERROR_FAILED;

	m_license.client->GetRights(&rights, &error);
	ret = VideoProfilerConvertMarlinError(error);
	if (ret == 0 || error == VIDEO_PROFILER_MARLIN_LICENSE_CONDITIONAL) {
		ret = GetOutputControls(rights, flags);
		if (ret != 0)
			ret = VIDEO_PROFILER_ERROR_LICENSE;
	}
	if (error == VIDEO_PROFILER_MARLIN_LICENSE_OUT_OF_PERIOD) {
		flags->moveAllowed = 1;
		ret = 0;
		flags->copyControl = 1;
		flags->analogProtection = 0;
		flags->constrainedImage = 0;
		flags->digitalOnly = 0;
		flags->digitalOutputAllowed = false;
		flags->analogOutputAllowed = false;
	}
	return ret;
}

int VideoProfilerDrmMnv::GetSecureTick(SceRtcTick *tick)
{
	return GetCurrentSecureTick(tick);
}

void VideoProfilerDrmMnv::ClearFile()
{
	m_file = NULL;
}

bool VideoProfilerDrmMnv::LoadAccountId()
{
	if (sceRegMgrSystemParamGetBin(REGMGR_NP_ACCOUNT_ID, m_accountId, sizeof(m_accountId)) != 0) {
		m_hasAccountId = false;
		return false;
	}
	m_hasAccountId = true;
	return true;
}

/* evaluates the licence and keeps its period against the secure clock */
int VideoProfilerDrmMnv::EvaluateLicense()
{
	VideoProfilerMarlinConstraints constraints;
	VideoProfilerMarlinClient *client = m_license.client;
	MlnRightsInfo *license;
	SceRtcTick secureTick;
	int error;
	int ret = 0;

	if (client == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;

	error = 0;
	license = NULL;
	if (client->m_state < VIDEO_PROFILER_MARLIN_STATE_LICENSE)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (client->m_state >= VIDEO_PROFILER_MARLIN_STATE_EVALUATED)
		return 0;

	if (client->Evaluate(&error) && m_license.client->VerifyContents(&error)) {
		if (m_license.client->GetLicense(&license, &error))
			error = GetConstraints(license, &constraints);
	}
	ret = VideoProfilerConvertMarlinError(error);
	if (ret == 0 && constraints.timeFlags != 0) {
		ret = GetCurrentSecureTick(&secureTick);
		if (ret == 0) {
			m_license.period.secureTick = secureTick.tick;
			m_license.period.systemTime = sceKernelGetSystemTimeWide();
			GetPeriod(&constraints, &m_license.period.notBefore, &m_license.period.notAfter);
		}
	}
	return ret;
}

/* opens the content of every protected track */
int VideoProfilerDrmMnv::OpenContents()
{
	FflMp4TrackHeader header;
	int error;
	void *data;
	SceSize size;
	SceUInt32 count;
	SceUInt32 track;
	int index;
	int ret = VIDEO_PROFILER_ERROR_FAILED;

	if (m_license.client == NULL)
		return ret;

	data = NULL;
	size = 0;
	if (SceLibFflMp4_884A6E85(m_file, &count) != 0)
		return VIDEO_PROFILER_ERROR_TOO_LARGE;
	/* tracks are numbered from 1; the last one is not a content track */
	count--;
	track = 0;
	while (track < count) {
		track++;
		if (SceLibFflMp4_14900E0E(m_file, track, &header) != 0) {
			ret = VIDEO_PROFILER_ERROR_TOO_LARGE;
			break;
		}
		m_handle->Lock();
		ret = GetProtectionData(header.track_id, &data, &size);
		m_handle->Unlock();
		if (ret != 0)
			break;
		ret = 0;
		if (!m_license.client->OpenContent(size, data, &index, &error))
			ret = VideoProfilerConvertMarlinError(error);
		if (data != NULL)
			g_videoProfilerFree(data);
		data = NULL;
		if (ret != 0)
			break;
	}
	return ret;
}

int VideoProfilerDrmMnv::MakeLicensePath(const char *path, const char *contentId, char *licensePath,
					 int size)
{
	const char *colon;
	char *drive;
	SceSize length;
	int ret = 0;

	if (path == NULL || contentId == NULL || licensePath == NULL || size <= 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	length = sce_paf_strlen(path) + 1;
	drive = (char *)g_videoProfilerMalloc(length);
	if (drive != NULL) {
		sce_paf_memset(drive, 0, length);
		colon = sce_paf_strchr(path, ':');
		if (colon != NULL) {
			sce_paf_strncat(drive, path, colon - path + 1);
			if ((int)(sce_paf_strlen(VIDEO_PROFILER_MNV_ROOT) + sce_paf_strlen(drive) +
				  sce_paf_strlen(VIDEO_PROFILER_MNV_LICENSE_DIR) +
				  sce_paf_strlen(contentId) +
				  sce_paf_strlen(VIDEO_PROFILER_MNV_LICENSE_EXT) + 2) > size)
				ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			else
				sce_paf_snprintf(licensePath, size, "%s%s%s/%s%s", drive,
						 VIDEO_PROFILER_MNV_ROOT, VIDEO_PROFILER_MNV_LICENSE_DIR,
						 contentId, VIDEO_PROFILER_MNV_LICENSE_EXT);
		} else {
			ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
		}
	} else {
		ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
	}
	if (drive != NULL)
		g_videoProfilerFree(drive);
	return ret;
}

/* the content id, from the movie's metadata (UTF-16 big-endian or UTF-8), as UTF-8 */
int VideoProfilerDrmMnv::GetContentId(char *contentId, int size)
{
	SceCesUcsContext context;
	FflMp4MetadataInfo info;
	SceUInt32 count;
	SceUInt32 index;
	uint32_t usedLength;
	uint32_t length;
	unsigned char *value = NULL;
	unsigned char swap;
	int i;
	int ret = VIDEO_PROFILER_ERROR_TOO_LARGE;

	if (contentId == NULL || size <= 0)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;

	if (SceLibFflMp4_9EC15646(m_file, m_handle->GetMtdtList(0), &count) == 0) {
		for (index = 1; index < count + 1; index++) {
			if (SceLibFflMp4_A8C64E59(m_file, m_handle->GetMtdtList(0), index, &info) != 0)
				break;
			if (info.type == VIDEO_PROFILER_MNV_CONTENT_ID_TYPE)
				break;
		}
		if (index < count + 1 && info.type == VIDEO_PROFILER_MNV_CONTENT_ID_TYPE) {
			if (info.size == 0 || (info.size & 1) != 0 || info.size > 98) {
				ret = VIDEO_PROFILER_ERROR_FAILED;
			} else if (size < (info.size >> 1) + 1) {
				ret = VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
			} else if (info.encoding == VIDEO_PROFILER_MNV_ENCODING_UTF16) {
				value = (unsigned char *)g_videoProfilerMalloc(info.size);
				if (value == NULL) {
					ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
				} else if (SceLibFflMp4_93606451(m_file, m_handle->GetMtdtList(0), index,
								 info.size, value) == 0) {
					for (i = 0; i < (int)info.size; i += 2) {
						swap = value[i];
						value[i] = value[i + 1];
						value[i + 1] = swap;
					}
					value[info.size - 2] = 0;
					value[info.size - 1] = 0;
					if (sceCesUcsContextInit(&context) != 0 ||
					    sceCesUcsSetUtf16StrEndian(&context, CES_ENDIAN_LE,
								       CES_ENDIAN_LE) != 0) {
						ret = VIDEO_PROFILER_ERROR_FAILED;
					} else {
						usedLength = 0;
						length = 0;
						if (sceCesUtf16StrToUtf8Str(&context, (const uint16_t *)value,
									    info.size >> 1, &usedLength,
									    (uint8_t *)contentId, size,
									    &length) != 0)
							ret = VIDEO_PROFILER_ERROR_FAILED;
						else
							ret = 0;
					}
				}
			} else if (info.encoding == VIDEO_PROFILER_MNV_ENCODING_UTF8) {
				value = (unsigned char *)g_videoProfilerMalloc(info.size);
				if (value == NULL)
					ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
				else if (SceLibFflMp4_93606451(m_file, m_handle->GetMtdtList(0), index,
							       info.size, contentId) == 0)
					ret = 0;
			} else {
				ret = VIDEO_PROFILER_ERROR_FAILED;
			}
		}
	}
	if (value != NULL)
		g_videoProfilerFree(value);
	return ret;
}

int VideoProfilerDrmMnv::SetFile()
{
	int ret = VIDEO_PROFILER_ERROR_FAILED;

	if (m_handle != NULL) {
		m_file = m_handle->GetFile();
		return 0;
	}
	return ret;
}

int VideoProfilerDrmMnv::CreateClient(SceSize memorySize, SceSize secureMemorySize, bool initialize)
{
	int ret = 0;

	m_mutex.Lock();
	if (m_license.client == NULL) {
		m_license.client = new VideoProfilerMarlinClient(memorySize, secureMemorySize,
								 initialize);
		if (m_license.client == NULL)
			ret = VIDEO_PROFILER_ERROR_FAILED;
	}
	m_mutex.Unlock();
	return ret;
}

int VideoProfilerDrmMnv::Open(int mode)
{
	char contentId[VIDEO_PROFILER_MNV_CONTENT_ID_MAX] = { 0 };
	bool noLicense = false;
	int ret;

	if (m_path == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;

	m_mode = mode;
	m_decryptCount = 0;
	ret = CreateClient(VIDEO_PROFILER_MNV_MEMORY_SIZE, VIDEO_PROFILER_MNV_SECURE_MEMORY_SIZE, true);
	if (ret == 0 && m_license.client->m_state < VIDEO_PROFILER_MARLIN_STATE_CONTEXT) {
		ret = SetFile();
		if (ret == 0)
			ret = GetContentId(contentId, VIDEO_PROFILER_MNV_CONTENT_ID_MAX);
		if (ret == 0) {
			if (m_licensePath != NULL) {
				g_videoProfilerFree(m_licensePath);
				m_licensePath = NULL;
			}
			m_licensePath = (char *)g_videoProfilerMalloc(VIDEO_PROFILER_MNV_LICENSE_PATH_MAX);
			if (m_licensePath != NULL) {
				sce_paf_memset(m_licensePath, 0, VIDEO_PROFILER_MNV_LICENSE_PATH_MAX);
				ret = MakeLicensePath(m_path->GetPath(), contentId, m_licensePath,
						      VIDEO_PROFILER_MNV_LICENSE_PATH_MAX);
				if (ret == 0) {
					ret = LoadLicense(m_licensePath);
					if (ret == VIDEO_PROFILER_ERROR_NO_LICENSE ||
					    ret == VIDEO_PROFILER_ERROR_LICENSE_UNSUPPORTED)
						noLicense = true;
				}
			} else {
				ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
			}
		}
	}
	if (ret == 0) {
		if (m_license.client->m_state < VIDEO_PROFILER_MARLIN_STATE_EVALUATED &&
		    m_mode == VIDEO_PROFILER_DRM_MODE_PLAY) {
			ret = OpenContents();
			if (ret == 0)
				ret = EvaluateLicense();
		}
		LoadAccountId();
	}
	ClearFile();
	if (noLicense)
		ret = 0;
	m_mutex.Lock();
	VideoProfilerMarlinClient::s_initCount++;
	m_mutex.Unlock();
	if (ret != 0)
		Close();
	return ret;
}

void VideoProfilerDrmMnv::DestroyClient()
{
	m_mutex.Lock();
	if (m_license.client != NULL) {
		delete m_license.client;
		m_license.client = NULL;
	}
	m_mutex.Unlock();
}

void VideoProfilerDrmMnv::CloseLicense()
{
	if (m_license.client != NULL)
		m_license.client->CloseContext(NULL);
	sce_paf_memset(&m_license.period, 0, sizeof(m_license.period));
}

int VideoProfilerDrmMnv::Close()
{
	CloseLicense();
	DestroyClient();
	if (m_licensePath != NULL) {
		g_videoProfilerFree(m_licensePath);
		m_licensePath = NULL;
	}
	m_mutex.Lock();
	VideoProfilerMarlinClient::s_initCount--;
	m_mutex.Unlock();
	return 0;
}

int VideoProfilerDrmMnv::GetCurrentTick(SceRtcTick *tick)
{
	int ret = 0;

	if (tick == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (sceRtcGetCurrentTick(tick) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

int VideoProfilerDrmMnv::AddYears(SceRtcTick *tick, int years)
{
	int ret = 0;

	if (tick == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (sceRtcTickAddYears(tick, tick, years) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

int VideoProfilerDrmMnv::ConvertUtcToLocalTime(SceRtcTick *utc, SceRtcTick *localTime)
{
	int ret = 0;

	if (utc == NULL || localTime == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (sceRtcConvertUtcToLocalTime(utc, localTime) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	return ret;
}

/*
 * The IPMP data protecting a track: the object descriptor track's descriptors are searched
 * for the one whose ES references the track, and the IPMP descriptor it points to is copied.
 */
int VideoProfilerDrm::GetProtectionData(SceUInt32 trackId, void **data, SceSize *size)
{
	FflMp4ObjectDescriptor descriptor;
	FflMp4OdInfo od;
	FflMp4IpmpInfo ipmp;
	FflMp4File *file;
	Ff4MetaDataList *list;
	FflMp4TrefList *tref;
	SceUInt32 odTrack;
	SceUInt32 odIndex;
	SceUInt32 sampleCount;
	SceUInt32 sample;
	SceUInt32 odCount;
	SceUInt32 ipmpCount;
	SceUInt32 i;
	SceUInt32 j;
	uint32_t esTrack;
	uint8_t ipmpId;
	int ret;

	if (data == NULL)
		return VIDEO_PROFILER_ERROR_INVALID_ARGUMENT;
	if (m_handle == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;
	file = m_handle->GetFile();
	if (file == NULL)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (SceLibFflMp4_099C8D77(m_handle->GetFile(), &descriptor) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;

	odTrack = descriptor.es_track_id;
	odIndex = 0;
	if (SceLibFflMp4_99C7BEB8(m_handle->GetFile(), odTrack, &odIndex) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	if (SceLibFflMp4_B835995F(m_handle->GetFile(), odIndex) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;
	sampleCount = 0;
	if (SceLibFflMp4_9288DD60(m_handle->GetFile(), odIndex, &sampleCount) != 0)
		return VIDEO_PROFILER_ERROR_FAILED;

	ret = VIDEO_PROFILER_ERROR_FAILED;
	for (sample = 1; sample <= sampleCount; sample++) {
		list = m_handle->GetOdList(odTrack, sample);
		if (list == NULL)
			break;
		odCount = 0;
		if (SceLibFflMp4_A07F0052(file, list, &odCount) != 0)
			break;
		ipmpCount = 0;
		if (SceLibFflMp4_CC11CF8F(file, list, &ipmpCount) != 0)
			break;
		for (i = 1; i <= odCount; i++) {
			if (SceLibFflMp4_EF8CAEEE(file, list, i, &od) != 0)
				return ret;
			tref = m_handle->GetTrefList(odTrack, 'mpod');
			if (tref == NULL || SceLibFflMp4_22A7E98B(file, tref, od.es_id, &esTrack) != 0)
				return ret;
			if (esTrack != trackId)
				continue;
			if (SceLibFflMp4_D23AFBF8(file, list, i, 1, &ipmpId) != 0)
				return ret;
			/* Sony's loop tests the count, not j: it ends at a match or a failed read */
			for (j = 1; ipmpCount >= 1; j++) {
				if (SceLibFflMp4_CAE72A8B(file, list, j, &ipmp) != 0)
					return ret;
				if (ipmpId == ipmp.id) {
					if (ipmp.data_size != 0) {
						*size = ipmp.data_size;
						ret = 0;
						*data = g_videoProfilerMalloc(ipmp.data_size);
						/* Sony tests data, not the buffer it got */
						if (data == NULL)
							ret = VIDEO_PROFILER_ERROR_NO_MEMORY;
						else if (SceLibFflMp4_42C873A9(file, list, j, *size,
									       *data) != 0)
							ret = VIDEO_PROFILER_ERROR_FAILED;
					}
					return ret;
				}
			}
		}
	}
	return ret;
}
