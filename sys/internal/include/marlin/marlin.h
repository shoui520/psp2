/*
 * SceLibMarlin (vs0:vsh/common/libmarlin.suprx): the types its exports take and give, and
 * those exports, named by their NIDs.
 */
#ifndef _MARLIN_MARLIN_H
#define _MARLIN_MARLIN_H

#ifdef __cplusplus
extern "C" {
#endif

/* a byte string: its size and its bytes (inline after the header or allocated) */
typedef struct MlnBuffer {
	unsigned int size;
	unsigned char *data;
} MlnBuffer;

/* one security attribute of a track ('styp' in its 'satr') */
typedef struct MlnTrackAttribute {
	unsigned int type;
	const unsigned char *data;
	int size;
} MlnTrackAttribute;

/* a track's protection boxes, found in its 'sinf' */
typedef struct MlnTrackProtection {
	const unsigned char *contentId;
	int contentIdSize;
	const unsigned char *bundle;
	int bundleSize;
	const unsigned char *hmac;
	const unsigned char *attributes;
	int attributesSize;
	int attributeCount;
	MlnTrackAttribute attribute[16];
} MlnTrackProtection;

/*
 * The transport to the service: transact sends a request and gives the response, release
 * frees the response. Both unset: the library's own service, in this process.
 */
typedef struct MlnServiceSession {
	void *cookie;
	int (*transact)(void *cookie, const MlnBuffer *request, MlnBuffer **response);
	int (*release)(MlnBuffer *response);
} MlnServiceSession;

/* a session with the client's service */
typedef struct MlnServiceContext {
	int id;
	MlnServiceSession *session;
} MlnServiceContext;

/* which engine an object runs on: the local one, or a remote client */
typedef struct MlnApiKind {
	int type;
	MlnServiceSession *remote;	/* the remote client's transport, NULL for the local engine */
	MlnBuffer *address;
} MlnApiKind;

/* what a remote client reports about itself */
typedef struct MlnApiVersion {
	unsigned short major;
	unsigned short minor;
	unsigned short build;
	MlnBuffer *name;
	MlnBuffer *id;
} MlnApiVersion;

typedef struct MlnApiStatus {
	int type;
	unsigned short major;
	unsigned short minor;
	MlnBuffer *name;
	MlnBuffer *id;
	unsigned short build;
} MlnApiStatus;

typedef struct MlnApiObject {
	MlnApiKind *kind;
	int status;		/* the last step's failure, passed to the next */
	void *data;
	struct MlnEngine *engine;
	struct MlnClient *client;
	struct MlnSession *session;
} MlnApiObject;

/* a time broken down, as sceRtcSetTick gives it */
typedef struct MlnDateTime {
	int year;
	int month;
	int day;
	int hour;
	int minute;
	int second;
	int microsecond;
	int utcOffset;		/* seconds */
	int daylightSaving;
} MlnDateTime;

/* the part of a time the interface gives */
typedef struct MlnApiDate {
	int year;
	int month;
	int day;
	int hour;
	int minute;
	int second;
	int microsecond;
} MlnApiDate;

/*
 * What a license's control grants, read from the extended status block of its evaluation:
 * obligations, callbacks and permissions, and the descriptions and constraints. A count
 * of items whose names are not known, set where the parameter was marked critical.
 */
#define MLN_OBLIGATION_METER_PLAY_DURATION	1
#define MLN_OBLIGATION_RUN_AGENT_ON_PEER	2
#define MLN_OBLIGATION_OUTPUT_CONTROL		3
#define MLN_OBLIGATION_CUSTOM			4

typedef struct MlnObligation {
	int type;
	unsigned int flags;		/* bit 0: critical */
	MlnBuffer *controlId;
	union {
		MlnBuffer *agentId;
		struct MlnOutputControl *control;
	} data;
	int instanceId;
	MlnBuffer *contextId;
	struct MlnValueList *parameters;
} MlnObligation;

#define MLN_CALLBACK_ON_ACCEPT		1
#define MLN_CALLBACK_ON_TIME		2
#define MLN_CALLBACK_ON_TIME_ELAPSED	3
#define MLN_CALLBACK_ON_EVENT		4
#define MLN_CALLBACK_ON_AGENT_COMPLETION 5

#define MLN_CALLBACK_EVENT_PLAY		1
#define MLN_CALLBACK_EVENT_STOP		2
#define MLN_CALLBACK_EVENT_TIMECODE	3
#define MLN_CALLBACK_EVENT_SEEK		4

typedef struct MlnCallback {
	int type;
	unsigned int flags;		/* bit 0: critical */
	int routineType;
	MlnBuffer *routine;
	int cookie;
	union {
		struct MlnDateTime *time;	/* OnTime */
		int value;			/* OnTimeElapsed, OnAgentCompletion, OnEvent's event */
	} when;
	int eventStart;			/* OnEvent */
	int eventEnd;
} MlnCallback;

#define MLN_PERMISSION_OUTPUT_CONTROL_OVERRIDE	1

typedef struct MlnPermission {
	int type;
	unsigned int flags;		/* bit 0: critical */
	MlnBuffer *controlId;
	struct MlnOutputControl *control;
} MlnPermission;

typedef struct MlnRightsInfo {
	unsigned int flags;		/* bit 0: a critical parameter not understood */
	unsigned int obligationCount;
	MlnObligation *obligations;
	unsigned int callbackCount;
	MlnCallback *callbacks;
	unsigned int permissionCount;
	MlnPermission *permissions;
	unsigned int descriptionFlags;	/* bits 0-2: the three below */
	MlnBuffer *description;
	MlnBuffer *shortDescription;
	MlnBuffer *longDescription;
	unsigned int idFlags;		/* bit 0: ids are given, bit 1: requiredLicenseStatus */
	unsigned int idCount;		/* NodeReachabilityRequired */
	MlnBuffer **ids;
	int requiredLicenseStatus;
	unsigned int constraintFlags;	/* MLN_RIGHTS_* */
	unsigned int notBeforeKind;	/* how many times; 2: the later counts */
	unsigned int notAfterKind;	/* how many times; 2: the earlier counts */
	struct MlnDateTime *notBefore[2];
	struct MlnDateTime *notAfter[2];
	struct MlnDateTime *notDuring[2];
	int notLongerThan;
	int notMoreThan;
	unsigned int reserved;		/* SpatialConstraints: read, nothing kept */
	unsigned int groupFlags;	/* bit 0: membership, bit 1: identity */
	MlnBuffer *membership;
	MlnBuffer *identity;
	unsigned int deviceFlags;	/* MLN_DEVICE_* */
	MlnBuffer *deviceType;
	MlnBuffer *deviceFeature;
	MlnBuffer *deviceId;
	int versionMajor;
	int versionMinor;
	int dcsFreshnessInterval;
	unsigned int counterFlags;	/* bit 0: repeatCount */
	int repeatCount[2];
	unsigned int spare;		/* after the counters; nothing in SceLibMarlin fills it */
	struct {			/* the Custom obligation's values */
		int integer;
		int real;
		MlnBuffer *string;
		struct MlnDateTime *date;
		MlnBuffer *resource;
		MlnBuffer *text;
	} custom;
} MlnRightsInfo;

#define MLN_RIGHTS_NOT_BEFORE		0x1
#define MLN_RIGHTS_NOT_AFTER		0x2
#define MLN_RIGHTS_NOT_DURING		0x4
#define MLN_RIGHTS_NOT_LONGER_THAN	0x8
#define MLN_RIGHTS_NOT_MORE_THAN	0x10

#define MLN_DEVICE_TYPE			0x001
#define MLN_DEVICE_FEATURE		0x002
#define MLN_DEVICE_ID			0x004
#define MLN_DEVICE_LICENSE_SUSPENSION	0x008
#define MLN_DEVICE_METER_PLAY_DURATION	0x010
#define MLN_DEVICE_TRUSTED_TIME		0x020
#define MLN_DEVICE_VERSION_MAJOR	0x040
#define MLN_DEVICE_VERSION_MINOR	0x080
#define MLN_DEVICE_DCS_FRESHNESS	0x100

/* a list of buffer pairs, from an engine's list of items two by two */
typedef struct MlnApiPair {
	struct MlnApiPair *next;
	MlnBuffer *key;
	MlnBuffer *value;
} MlnApiPair;

/* an output control an action's status block names */
#define MLN_OUTPUT_CONTROL_BASIC_CCI	1
#define MLN_OUTPUT_CONTROL_DTCP		2

#define MLN_OUTPUT_CONTROL_UNKNOWN		0x01	/* a parameter or control not known */
#define MLN_OUTPUT_CONTROL_EPN			0x02
#define MLN_OUTPUT_CONTROL_CCI			0x04
#define MLN_OUTPUT_CONTROL_IMAGE_CONSTRAINT	0x08
#define MLN_OUTPUT_CONTROL_DIGITAL_ONLY		0x10
#define MLN_OUTPUT_CONTROL_APS			0x20
#define MLN_OUTPUT_CONTROL_RETENTION_MOVE_MODE	0x40
#define MLN_OUTPUT_CONTROL_RETENTION_STATE	0x80

typedef struct MlnOutputControl {
	int kind;
	unsigned int flags;
	struct {
		int epn;
		int cci;
		int imageConstraintToken;
		int digitalOnlyToken;
		int aps;
	} basic;
	struct {
		int retentionMoveMode;
		int retentionState;
		int epn;
		int cci;
		int imageConstraintToken;
		int aps;
	} dtcp;
} MlnOutputControl;

#define MLN_SERVICE_RECORD_PLAIN	0
#define MLN_SERVICE_RECORD_LONG		1	/* head[0..3] and tail */
#define MLN_SERVICE_RECORD_SHORT	2	/* head[0..2] */

typedef struct MlnServiceRecordValue {
	MlnBuffer *buffer;
	unsigned int kind;
	unsigned char head[4];
	unsigned char tail[8];
} MlnServiceRecordValue;

int SceMarlin_83B44D33(void *memory, unsigned int memorySize, void *secureMemory,
		       unsigned int secureMemorySize);
int SceMarlin_C76DA6C0(void);
int SceMarlin_A11B25C7(const unsigned char *data, int size, MlnTrackProtection *info);
int SceMarlin_A43BC777(MlnServiceContext *context);
int SceMarlin_23838449(MlnServiceContext *context);
int SceMarlin_FB95B259(MlnServiceContext *context, unsigned int size, void *data);
int SceMarlin_102593F5(MlnServiceContext *context, void *record, int *out);
int SceMarlin_49752AFE(MlnServiceContext *context, int id);
int SceMarlin_92A6A48F(MlnServiceContext *context, int value, MlnRightsInfo **rights);
int SceMarlin_F450D554(MlnServiceContext *context, int value, MlnRightsInfo **rights);
int SceMarlin_A2E65A7E(MlnServiceContext *context, int value, MlnRightsInfo **rights);
int SceMarlin_2FD092BD(MlnRightsInfo *info);
int SceMarlin_2F1E4047(MlnServiceContext *context, int id, unsigned int size, void *input,
		       unsigned int *outputSize, void *output);
int SceMarlin_EB4A1345(MlnServiceContext *context, int id, int value, unsigned int firstSize,
		       void *firstData, unsigned int secondSize, void *secondData);
int SceMarlin_9CD4CE1E(MlnApiKind *kind, MlnApiObject **out, MlnApiStatus **status);
int SceMarlin_8FEB4F94(MlnApiObject *object);
int SceMarlin_BCED6CC4(MlnApiObject *object, MlnBuffer *serviceProvider, MlnBuffer *token,
		       MlnApiPair **out);
int SceMarlin_CCA99803(MlnApiPair *list);

#ifdef __cplusplus
}
#endif

#endif /* _MARLIN_MARLIN_H */
