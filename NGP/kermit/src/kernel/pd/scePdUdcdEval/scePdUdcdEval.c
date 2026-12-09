#include "pd_common.h"

#define SCE_UDCD_ERROR_USBDRIVER_INVALID_ARG    ((int)0x8024300A)
#define SCE_UDCD_ERROR_USBDRIVER_CANCELED       ((int)0x80243007)
#define SCE_UDCD_ERROR_INVALID_SPEED            ((int)0x80243300)
#define SCE_ERROR_ERRNO_EPERM                   ((int)0x80010001)
#define SCE_ERROR_ERRNO_ENOBUFS                 ((int)0x80010069)
#define SCE_ERROR_ERRNO_EALREADY                ((int)0x80010078)

#define UDCD_EVF_ATTACHED                       0x00000001U
#define UDCD_EVF_DETACHED                       0x00000002U
#define UDCD_EVF_RECV_REQ                       0x00000010U
#define UDCD_EVF_SEND_REQ                       0x00000020U
#define UDCD_EVF_RECV_DONE                      0x00000040U
#define UDCD_EVF_SEND_DONE                      0x00000080U
#define UDCD_EVF_STOP                           0x00000100U
#define UDCD_EVF_ERROR                          0x00010000U

#define UDCD_EVAL_PID                           0x05D1
#define UDCD_EVAL_XFER_BUF_SIZE                 0x10000U

typedef struct SceKernelAllocMemBlockKernelOpt {
    SceSize size;
    SceUInt32 field_4;
    SceUInt32 attr;
    SceUInt32 reserved[19];
} SceKernelAllocMemBlockKernelOpt;

typedef struct SceKernelPrintfInfo {
    SceUInt32 words[5];
} SceKernelPrintfInfo;

typedef struct SceUdcdEP0DeviceRequest {
    SceUInt8 bmRequestType;
    SceUInt8 bRequest;
    SceUInt16 wValue;
    SceUInt16 wIndex;
    SceUInt16 wLength;
} SceUdcdEP0DeviceRequest;

typedef struct SceUdcdEndpoint {
    SceInt32 direction;
    SceInt32 driverEndpointNumber;
    SceInt32 endpointNumber;
    SceInt32 transmittedBytes;
} SceUdcdEndpoint;

typedef struct SceUdcdEndpointDescriptor {
    SceUInt8 bLength;
    SceUInt8 bDescriptorType;
    SceUInt8 bEndpointAddress;
    SceUInt8 bmAttributes;
    SceUInt16 wMaxPacketSize;
    SceUInt8 bInterval;
    SceUInt8 pad;
    SceUInt8 *extra;
    SceInt32 extraLength;
} SceUdcdEndpointDescriptor;

typedef struct SceUdcdInterfaceDescriptor {
    SceUInt8 bLength;
    SceUInt8 bDescriptorType;
    SceUInt8 bInterfaceNumber;
    SceUInt8 bAlternateSetting;
    SceUInt8 bNumEndpoints;
    SceUInt8 bInterfaceClass;
    SceUInt8 bInterfaceSubClass;
    SceUInt8 bInterfaceProtocol;
    SceUInt8 iInterface;
    SceUInt8 pad[3];
    SceUdcdEndpointDescriptor *endpoints;
    SceUInt8 *extra;
    SceInt32 extraLength;
} SceUdcdInterfaceDescriptor;

typedef struct SceUdcdInterfaceSettings {
    SceUdcdInterfaceDescriptor *descriptors;
    SceUInt32 alternateSetting;
    SceUInt32 numDescriptors;
} SceUdcdInterfaceSettings;

typedef struct SceUdcdConfigurationDescriptor {
    SceUInt8 bLength;
    SceUInt8 bDescriptorType;
    SceUInt16 wTotalLength;
    SceUInt8 bNumInterfaces;
    SceUInt8 bConfigurationValue;
    SceUInt8 iConfiguration;
    SceUInt8 bmAttributes;
    SceUInt8 bMaxPower;
    SceUInt8 pad[3];
    SceUdcdInterfaceSettings *settings;
    SceUInt8 *extra;
    SceInt32 extraLength;
} SceUdcdConfigurationDescriptor;

typedef struct SceUdcdDeviceDescriptor {
    SceUInt8 bLength;
    SceUInt8 bDescriptorType;
    SceUInt16 bcdUSB;
    SceUInt8 bDeviceClass;
    SceUInt8 bDeviceSubClass;
    SceUInt8 bDeviceProtocol;
    SceUInt8 bMaxPacketSize0;
    SceUInt16 idVendor;
    SceUInt16 idProduct;
    SceUInt16 bcdDevice;
    SceUInt8 iManufacturer;
    SceUInt8 iProduct;
    SceUInt8 iSerialNumber;
    SceUInt8 bNumConfigurations;
    SceUInt8 pad[2];
} SceUdcdDeviceDescriptor;

typedef struct SceUdcdConfigDescriptor {
    SceUdcdConfigurationDescriptor *config;
    SceUdcdInterfaceSettings *settings;
    SceUdcdInterfaceDescriptor *interdesc;
    SceUdcdEndpointDescriptor *endpdesc;
} SceUdcdConfigDescriptor;

typedef struct SceUdcdInterface {
    SceInt32 expectNumber;
    SceInt32 interfaceNumber;
    SceInt32 numInterfaces;
} SceUdcdInterface;

typedef struct SceUdcdStringDescriptor {
    SceUInt8 bLength;
    SceUInt8 bDescriptorType;
    SceUInt16 bString[31];
} SceUdcdStringDescriptor;

typedef struct SceUdcdDeviceRequest {
    SceUdcdEndpoint *endpoint;
    void *data;
    SceUInt32 attributes;
    SceInt32 size;
    SceInt32 isControlRequest;
    void (*onComplete)(struct SceUdcdDeviceRequest *req);
    SceInt32 transmitted;
    SceInt32 returnCode;
    struct SceUdcdDeviceRequest *next;
    void *unused;
    SceUInt8 physicalAddress[24];
} SceUdcdDeviceRequest;

typedef struct SceUdcdDriver {
    const char *driverName;
    SceInt32 numEndpoints;
    SceUdcdEndpoint *endpoints;
    SceUdcdInterface *interface;
    SceUdcdDeviceDescriptor *descriptorHi;
    SceUdcdConfigDescriptor *configurationHi;
    SceUdcdDeviceDescriptor *descriptor;
    SceUdcdConfigDescriptor *configuration;
    SceUdcdStringDescriptor *stringDescriptors;
    SceUdcdStringDescriptor *stringDescriptorsHi;
    SceUdcdStringDescriptor *stringDescriptorsExtra;
    int (*processRequest)(int recipient, int arg, SceUdcdEP0DeviceRequest *req, void *userData);
    int (*changeSetting)(int interfaceNumber, int alternateSetting, int bus);
    int (*attach)(int usbVersion, void *userData);
    void (*detach)(void *userData);
    void (*configure)(int usbVersion, int descCount, SceUdcdInterfaceSettings *settings, void *userData);
    int (*start)(int size, void *args, void *userData);
    int (*stop)(int size, void *args, void *userData);
    void *userData;
    SceInt32 bus;
    struct SceUdcdDriver *link;
} SceUdcdDriver;

typedef struct SceUdcdSpeedDescriptors {
    SceUdcdDeviceDescriptor device;
    SceUdcdConfigDescriptor configWrap;
    SceUdcdConfigurationDescriptor config;
    SceUdcdInterfaceSettings settings;
    SceUdcdInterfaceDescriptor interfaces[2];
    SceUdcdEndpointDescriptor endpoints[3];
} SceUdcdSpeedDescriptors;

typedef struct SceUdcdDescriptorBlock {
    SceUdcdSpeedDescriptors hi;
    SceUdcdSpeedDescriptors full;
} SceUdcdDescriptorBlock;

typedef struct SceUdcdEvalContext {
    SceUdcdDeviceRequest ep0Req;
    SceUdcdDeviceRequest sendReq;
    SceUdcdDeviceRequest recvReq;
    void *ep0Buf;
    void *sendBuf;
    void *recvBuf;
    SceUID memBlockId;
} SceUdcdEvalContext;

/* Imported kernel functions */
extern SceUID sceKernelAllocMemBlockForKernel(const char *name, SceUInt32 type, SceSize size, SceKernelAllocMemBlockKernelOpt *opt);
extern int sceKernelGetMemBlockBase(SceUID uid, void **basep);
extern int sceKernelFreeMemBlock(SceUID uid);
extern int sceKernelDcacheCleanRange(void *ptr, SceSize len);
extern int sceKernelDcacheCleanInvalidateRange(void *ptr, SceSize len);
extern int sceKernelPrintfWithInfo(int level, const SceKernelPrintfInfo *info, const char *fmt, ...);
extern int SceDebugForDriver_391B74B7(const char *fmt, ...);
extern SceSize strnlen(const char *s, SceSize maxlen);
extern SceUID sceKernelCreateMutex(const char *name, SceUInt32 attr, int initCount, void *opt);
extern int sceKernelLockMutex(SceUID mutexId, int lockCount, SceUInt32 *timeout);
extern int sceKernelUnlockMutex(SceUID mutexId, int unlockCount);
extern SceUID sceKernelCreateEventFlag(const char *name, SceUInt32 attr, SceUInt32 initPattern, void *opt);
extern int sceKernelDeleteEventFlag(SceUID evfId);
extern int sceKernelSetEventFlag(SceUID evfId, SceUInt32 bitPattern);
extern int sceKernelClearEventFlag(SceUID evfId, SceUInt32 bitPattern);
extern int sceKernelWaitEventFlag(SceUID evfId, SceUInt32 bitPattern, SceUInt32 waitMode, SceUInt32 *resultPat, SceUInt32 *timeout);
extern SceUID sceKernelCreateThread(const char *name, int (*entry)(SceSize, void *), int initPriority, SceSize stackSize, SceUInt32 attr, int cpuAffinityMask, void *opt);
extern int sceKernelStartThread(SceUID thid, SceSize arglen, void *argp);
extern int sceKernelWaitThreadEnd(SceUID thid, int *stat, SceUInt32 *timeout);
extern int sceKernelDeleteThread(SceUID thid);
extern int sceKernelDelayThread(SceUInt32 delay);
extern int ScePervasiveForDriver_4AF7A01E(int port, int mode);
extern int ScePervasiveForDriver_AD1E81EB(int port, int mode);
extern int sceUsbdSuspend(void);
extern int SceUdcdForDriver_150FD3BB(const char *driverName, SceSize size, void *args, int bus);
extern int sceUdcdReqRecvInternal(SceUdcdDeviceRequest *req, int bus);
extern int sceUdcdReqSendInternal(SceUdcdDeviceRequest *req, int bus);
extern int SceUdcdForDriver_409DD196(int bus);
extern int SceUdcdForDriver_64675918(SceUdcdDriver *drv, int bus);
extern int SceUdcdForDriver_6CCD152E(SceUdcdDriver *drv, int bus);
extern int SceUdcdForDriver_90F8BCAE(const char *driverName, SceSize size, void *args, int bus);
extern int SceUdcdForDriver_9119247B(int productId, int speedMode, int bus);
extern int SceUdcdForDriver_D01CFD22(void);
extern int SceUdcdForDriver_FDC10F93(int bus);
extern int sceUsbServMacSelect(int port, int mode);
extern int SceUsbServForDriver_F0553A69(int port);

static const SceUdcdDeviceDescriptor g_devDescTemplate = {
    18, 1, 0x0200, 0, 0, 0, 0, 0, 0, 0x0100, 0, 0, 0, 1, { 0, 0 }
};

static const SceUdcdConfigurationDescriptor g_confDescTemplate = {
    9, 2, 0x0020, 1, 1, 0, 0xC0, 0, { 0, 0, 0 }, NULL, NULL, 0
};

static const SceUdcdInterfaceSettings g_ifSettingsTemplate = {
    NULL, 0, 1
};

static const SceUdcdInterfaceDescriptor g_ifDescTemplate[2] = {
    { 9, 4, 0, 0, 2, 0xFF, 0, 0, 0, { 0, 0, 0 }, NULL, NULL, 0 },
    { 0, 0, 0, 0, 0, 0, 0, 0, 0, { 0, 0, 0 }, NULL, NULL, 0 }
};

static const SceUdcdEndpointDescriptor g_epDescTemplate[3] = {
    { 7, 5, 0x81, 2, 0, 0, 0, NULL, 0 },
    { 7, 5, 0x02, 2, 0, 0, 0, NULL, 0 },
    { 0, 0, 0, 0, 0, 0, 0, NULL, 0 }
};

static const SceKernelPrintfInfo g_printfInfoUsbdSuspend = {
    { 0x4BEE3983U, 0x11C9D22AU, 0xF111A514U, 0U, 0U }
};

static const SceKernelPrintfInfo g_printfInfoUdcdSuspend = {
    { 0x4BEE3983U, 0xEE6E76BCU, 0xF111A514U, 0U, 0U }
};

static int g_sendRetries = 5;
static SceUdcdStringDescriptor g_stringDescs[2] = {
    { 16, 3, { 'U', 'S', 'B', 'B', 'u', 'l', 'k', 0 } },
    { 0, 0, { 0 } }
};
static int g_udcdBus = 2;
static SceUID g_recvMutexId = -1;
static SceUdcdEndpoint g_endpoints[3] = {
    { 0x00, 0, 0, 0 },
    { 0x80, 1, 0, 0 },
    { 0x00, 2, 0, 0 }
};
static SceUID g_workerThreadId = -1;
static SceUID g_sendEvfId = -1;
static SceUID g_recvEvfId = -1;
static SceUdcdInterface g_interface = { -1, 0, 1 };
static int g_recvRetries = 5;
static SceUID g_sendMutexId = -1;
static SceUID g_mainEvfId = -1;

static SceUdcdEvalContext g_ctx;
static int g_recvLastError;
static int g_sendLastError;
static int g_driverStarted;

static int udcdEvalProcessRequest(int recipient, int arg, SceUdcdEP0DeviceRequest *req, void *userData)
{
    if (arg < 0)
        return SCE_UDCD_ERROR_USBDRIVER_INVALID_ARG;
    if ((req->bmRequestType & 0x60) != 0)
        return 0;
    return SCE_UDCD_ERROR_USBDRIVER_INVALID_ARG;
}

static int udcdEvalChangeSetting(int interfaceNumber, int alternateSetting, int bus)
{
    return 0;
}

static void udcdEvalEp0Complete(SceUdcdDeviceRequest *req)
{
}

static void udcdEvalDetach(void *userData)
{
    sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_DETACHED);
    sceKernelSetEventFlag(g_recvEvfId, UDCD_EVF_DETACHED);
    sceKernelSetEventFlag(g_sendEvfId, UDCD_EVF_DETACHED);
}

static int udcdEvalStop(int size, void *args, void *userData)
{
    if (g_workerThreadId >= 0) {
        sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_STOP);
        sceKernelWaitThreadEnd(g_workerThreadId, NULL, NULL);
        sceKernelDeleteThread(g_workerThreadId);
    }
    if (g_mainEvfId >= 0) {
        sceKernelDeleteEventFlag(g_mainEvfId);
    }
    if (g_sendEvfId >= 0) {
        sceKernelSetEventFlag(g_sendEvfId, UDCD_EVF_STOP);
        sceKernelDelayThread(1000);
        sceKernelDeleteEventFlag(g_sendEvfId);
    }
    if (g_recvEvfId >= 0) {
        sceKernelSetEventFlag(g_recvEvfId, UDCD_EVF_STOP);
        sceKernelDelayThread(1000);
        sceKernelDeleteEventFlag(g_recvEvfId);
    }
    if (g_ctx.memBlockId >= 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
    }
    g_driverStarted = 0;
    return 0;
}

static void udcdEvalRecvComplete(SceUdcdDeviceRequest *req)
{
    if (req->returnCode >= 0) {
        sceKernelSetEventFlag(g_recvEvfId, UDCD_EVF_RECV_DONE);
    }
}

static void udcdEvalSendComplete(SceUdcdDeviceRequest *req)
{
    if (req->returnCode >= 0) {
        sceKernelSetEventFlag(g_sendEvfId, UDCD_EVF_SEND_DONE);
    }
}

static void udcdEvalInitRequests(void)
{
    g_ctx.ep0Req.endpoint = &g_endpoints[0];
    g_ctx.ep0Req.data = g_ctx.ep0Buf;
    g_ctx.ep0Req.attributes = 0;
    g_ctx.ep0Req.size = 64;
    g_ctx.ep0Req.isControlRequest = 1;
    g_ctx.ep0Req.onComplete = udcdEvalEp0Complete;
    g_ctx.ep0Req.transmitted = 0;
    g_ctx.ep0Req.returnCode = 1;
    g_ctx.ep0Req.next = NULL;
    g_ctx.ep0Req.unused = NULL;
    memset(g_ctx.ep0Buf, 0, 64);

    g_ctx.sendReq.endpoint = &g_endpoints[1];
    g_ctx.sendReq.data = g_ctx.sendBuf;
    g_ctx.sendReq.attributes = 0;
    g_ctx.sendReq.size = (SceInt32)UDCD_EVAL_XFER_BUF_SIZE;
    g_ctx.sendReq.isControlRequest = 0;
    g_ctx.sendReq.onComplete = udcdEvalSendComplete;
    g_ctx.sendReq.transmitted = 0;
    g_ctx.sendReq.returnCode = 1;
    g_ctx.sendReq.next = NULL;
    g_ctx.sendReq.unused = NULL;
    memset(g_ctx.sendBuf, 0, UDCD_EVAL_XFER_BUF_SIZE);

    g_ctx.recvReq.endpoint = &g_endpoints[2];
    g_ctx.recvReq.data = g_ctx.recvBuf;
    g_ctx.recvReq.attributes = 0;
    g_ctx.recvReq.size = (SceInt32)UDCD_EVAL_XFER_BUF_SIZE;
    g_ctx.recvReq.isControlRequest = 0;
    g_ctx.recvReq.onComplete = udcdEvalRecvComplete;
    g_ctx.recvReq.transmitted = 0;
    g_ctx.recvReq.returnCode = 1;
    g_ctx.recvReq.next = NULL;
    g_ctx.recvReq.unused = NULL;
    memset(g_ctx.recvBuf, 0, UDCD_EVAL_XFER_BUF_SIZE);
}

static int udcdEvalAttach(int usbVersion, void *userData)
{
    udcdEvalInitRequests();
    return sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_ATTACHED);
}

static int udcdEvalWorkerThread(SceSize args, void *argp)
{
    SceUInt32 outBits = 0;

    if (g_mainEvfId < 0)
        return SCE_ERROR_ERRNO_EPERM;

    while (sceKernelWaitEventFlag(g_mainEvfId, UDCD_EVF_ATTACHED | UDCD_EVF_STOP, 5, &outBits, NULL) < 0) {
        sceKernelDelayThread(100000);
    }

    if ((outBits & UDCD_EVF_STOP) != 0)
        return 0;

    g_sendRetries = 5;
    g_recvRetries = 5;

    for (;;) {
        int ret;
        while (sceKernelWaitEventFlag(g_mainEvfId, 0x00FFFFFFU, 5, &outBits, NULL) < 0) {
            sceKernelDelayThread(100000);
        }

        if ((outBits & UDCD_EVF_STOP) != 0)
            return 0;

        if ((outBits & UDCD_EVF_RECV_REQ) != 0) {
            g_ctx.recvReq.transmitted = 0;
            g_ctx.recvReq.returnCode = 1;
            g_ctx.recvReq.next = NULL;
            memset(g_ctx.recvReq.data, 0, UDCD_EVAL_XFER_BUF_SIZE);
            sceKernelDcacheCleanInvalidateRange(g_ctx.recvReq.data, UDCD_EVAL_XFER_BUF_SIZE);
            ret = sceUdcdReqRecvInternal(&g_ctx.recvReq, g_udcdBus);
            if (ret != 0) {
                if (g_recvRetries > 0) {
                    sceKernelDelayThread(1000);
                    g_recvRetries--;
                    sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_RECV_REQ);
                } else {
                    g_recvLastError = ret;
                    g_recvRetries = 5;
                    sceKernelSetEventFlag(g_recvEvfId, UDCD_EVF_ERROR);
                }
            }
        }

        if ((outBits & UDCD_EVF_SEND_REQ) != 0) {
            g_ctx.sendReq.next = NULL;
            g_ctx.sendReq.transmitted = 0;
            g_ctx.sendReq.returnCode = 1;
            sceKernelDcacheCleanRange(g_ctx.sendReq.data, UDCD_EVAL_XFER_BUF_SIZE);
            ret = sceUdcdReqSendInternal(&g_ctx.sendReq, g_udcdBus);
            if (ret != 0) {
                if (g_sendRetries > 0) {
                    sceKernelDelayThread(1000);
                    g_sendRetries--;
                    sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_SEND_REQ);
                } else {
                    g_sendRetries = 5;
                    g_sendLastError = ret;
                    sceKernelSetEventFlag(g_sendEvfId, UDCD_EVF_ERROR);
                }
            }
        }
    }
}

static int udcdEvalStart(int size, void *args, void *userData);

static SceUdcdDriver g_udcdDriver = {
    "UdcdEval_Driver",
    3,
    g_endpoints,
    &g_interface,
    NULL,
    NULL,
    NULL,
    NULL,
    g_stringDescs,
    NULL,
    NULL,
    udcdEvalProcessRequest,
    udcdEvalChangeSetting,
    udcdEvalAttach,
    udcdEvalDetach,
    NULL,
    udcdEvalStart,
    udcdEvalStop,
    NULL,
    0,
    NULL
};

static int udcdEvalStart(int size, void *args, void *userData)
{
    SceKernelAllocMemBlockKernelOpt opt;
    void *base = NULL;
    SceUdcdDescriptorBlock *descs;
    SceUInt32 aligned;
    int ret;

    memset(&g_ctx, 0, sizeof(g_ctx));
    memset(&opt, 0, sizeof(opt));
    opt.size = sizeof(opt);
    opt.attr = 0x00200000U;

    ret = sceKernelAllocMemBlockForKernel("SceUsbBulkTest", 0x1020D006U, 0x23000U, &opt);
    g_ctx.memBlockId = ret;
    if (ret < 0)
        return ret;

    ret = sceKernelGetMemBlockBase(g_ctx.memBlockId, &base);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }

    descs = (SceUdcdDescriptorBlock *)base;

    /* High-speed descriptors */
    g_udcdDriver.descriptorHi = &descs->hi.device;
    g_udcdDriver.configurationHi = &descs->hi.configWrap;
    descs->hi.device = g_devDescTemplate;
    descs->hi.configWrap.config = &descs->hi.config;
    descs->hi.configWrap.settings = &descs->hi.settings;
    descs->hi.configWrap.interdesc = descs->hi.interfaces;
    descs->hi.configWrap.endpdesc = descs->hi.endpoints;
    descs->hi.config = g_confDescTemplate;
    descs->hi.settings = g_ifSettingsTemplate;
    descs->hi.interfaces[0] = g_ifDescTemplate[0];
    descs->hi.interfaces[1] = g_ifDescTemplate[1];
    descs->hi.endpoints[0] = g_epDescTemplate[0];
    descs->hi.endpoints[1] = g_epDescTemplate[1];
    descs->hi.endpoints[2] = g_epDescTemplate[2];
    descs->hi.device.bMaxPacketSize0 = 0x40;
    descs->hi.config.settings = &descs->hi.settings;
    descs->hi.settings.descriptors = descs->hi.interfaces;
    descs->hi.interfaces[0].endpoints = descs->hi.endpoints;
    descs->hi.endpoints[0].wMaxPacketSize = 0x200;
    descs->hi.endpoints[1].wMaxPacketSize = 0x200;

    /* Full-speed descriptors */
    g_udcdDriver.descriptor = &descs->full.device;
    g_udcdDriver.configuration = &descs->full.configWrap;
    descs->full.device = g_devDescTemplate;
    descs->full.configWrap.config = &descs->full.config;
    descs->full.configWrap.settings = &descs->full.settings;
    descs->full.configWrap.interdesc = descs->full.interfaces;
    descs->full.configWrap.endpdesc = descs->full.endpoints;
    descs->full.config = g_confDescTemplate;
    descs->full.settings = g_ifSettingsTemplate;
    descs->full.interfaces[0] = g_ifDescTemplate[0];
    descs->full.interfaces[1] = g_ifDescTemplate[1];
    descs->full.endpoints[0] = g_epDescTemplate[0];
    descs->full.endpoints[1] = g_epDescTemplate[1];
    descs->full.endpoints[2] = g_epDescTemplate[2];
    descs->full.device.bMaxPacketSize0 = 0x40;
    descs->full.config.settings = &descs->full.settings;
    descs->full.settings.descriptors = descs->full.interfaces;
    descs->full.interfaces[0].endpoints = descs->full.endpoints;
    descs->full.endpoints[0].wMaxPacketSize = 0x40;
    descs->full.endpoints[1].wMaxPacketSize = 0x40;

    aligned = ((SceUInt32)base + sizeof(SceUdcdDescriptorBlock) + 0x3FU) & ~0x3FU;
    g_ctx.ep0Buf = (void *)aligned;
    g_ctx.sendBuf = (void *)(aligned + 0x400U);
    g_ctx.recvBuf = (void *)(aligned + 0x10400U);

    udcdEvalInitRequests();

    ret = sceKernelCreateEventFlag("udcdEval", 0, 0, NULL);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }
    g_mainEvfId = ret;

    ret = sceKernelCreateEventFlag("udcdEvalRecvEvf", 0, 0, NULL);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }
    g_recvEvfId = ret;

    ret = sceKernelCreateEventFlag("udcdEvalSendEvf", 0, 0, NULL);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }
    g_sendEvfId = ret;

    ret = sceKernelCreateThread("udcdEvalThread", udcdEvalWorkerThread, 0x10000100, 0x2000, 0, 0x00080000, NULL);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }
    g_workerThreadId = ret;

    ret = sceKernelStartThread(g_workerThreadId, 0, NULL);
    if (ret < 0) {
        sceKernelFreeMemBlock(g_ctx.memBlockId);
        return ret;
    }

    g_driverStarted = 1;
    return 0;
}

int module_start(SceSize arglen, const void *argp)
{
    const char *argv[7];
    int argc = 1;
    SceUID mutexId;
    int ret;

    if (arglen != 0) {
        const char *base = (const char *)argp;
        SceSize pos = strnlen(base, 256) + 1;
        while (pos < arglen && argc < 7) {
            argv[argc++] = base + pos;
            pos += strnlen(base + pos, 256) + 1;
        }
        if (argc > 1) {
            int i;
            for (i = 1; i < argc; i++) {
                if (strncmp(argv[i], "1", 2) == 0) {
                    g_udcdBus = 1;
                } else if (strncmp(argv[i], "2", 2) == 0) {
                    g_udcdBus = 2;
                } else {
                    return SCE_KERNEL_START_NO_RESIDENT;
                }
            }
        }
    }

    mutexId = sceKernelCreateMutex("udcdRecvMutex", 0x2000, 0, NULL);
    if (mutexId < 0)
        return SCE_KERNEL_START_NO_RESIDENT;
    g_recvMutexId = mutexId;

    mutexId = sceKernelCreateMutex("udcdSendMutex", 0x2000, 0, NULL);
    if (mutexId < 0)
        return SCE_KERNEL_START_NO_RESIDENT;
    g_sendMutexId = mutexId;

    ret = SceUdcdForDriver_64675918(&g_udcdDriver, g_udcdBus);
    if (ret < 0)
        return SCE_KERNEL_START_NO_RESIDENT;

    g_udcdDriver.userData = NULL;
    return ret;
}

int module_stop(SceSize arglen, const void *argp)
{
    int ret = SceUdcdForDriver_6CCD152E(&g_udcdDriver, g_udcdBus);
    return (ret < 0) ? SCE_KERNEL_STOP_CANCEL : SCE_KERNEL_STOP_SUCCESS;
}

int ScePdUdcdEval_0BBA077F(unsigned int speedMode)
{
    SceUInt32 state = sceSyscallEnter();
    int ret;

    if (g_driverStarted != 0) {
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_EALREADY;
    }

    if (speedMode > 1U) {
        sceSyscallLeave(state);
        return SCE_UDCD_ERROR_INVALID_SPEED;
    }

    ret = SceUdcdForDriver_90F8BCAE("USBDeviceControllerDriver", 0, NULL, g_udcdBus);
    if (ret >= 0) {
        ret = SceUdcdForDriver_90F8BCAE("UdcdEval_Driver", 0, NULL, g_udcdBus);
        if (ret >= 0) {
            ret = SceUdcdForDriver_9119247B(UDCD_EVAL_PID, (int)speedMode, g_udcdBus);
            if (ret < 0) {
                SceUdcdForDriver_150FD3BB("UdcdEval_Driver", 0, NULL, g_udcdBus);
                SceUdcdForDriver_150FD3BB("USBDeviceControllerDriver", 0, NULL, g_udcdBus);
            }
        } else {
            SceUdcdForDriver_150FD3BB("USBDeviceControllerDriver", 0, NULL, g_udcdBus);
        }
    }

    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_FE85C640(void)
{
    SceUInt32 state = sceSyscallEnter();
    int r1, r2;

    SceUdcdForDriver_FDC10F93(g_udcdBus);
    r1 = SceUdcdForDriver_150FD3BB("UdcdEval_Driver", 0, NULL, g_udcdBus);
    r2 = SceUdcdForDriver_150FD3BB("USBDeviceControllerDriver", 0, NULL, g_udcdBus);

    sceSyscallLeave(state);
    if (r2 < 0)
        return 1;
    return (r1 < 0) ? 1 : 0;
}

int ScePdUdcdEval_16B75FB8(void *userBuf, SceUInt32 size, const SceUInt32 *userTimeout)
{
    SceUInt32 state = sceSyscallEnter();
    SceUInt32 timeoutVal = 0;
    SceUInt32 *timeoutPtr = NULL;
    SceUInt32 outBits = 0;
    int ret;

    sceKernelLockMutex(g_recvMutexId, 1, NULL);

    if (userTimeout != NULL) {
        ret = sceKernelCopyFromUser(&timeoutVal, userTimeout, sizeof(timeoutVal));
        if (ret < 0) {
            sceKernelUnlockMutex(g_recvMutexId, 1);
            sceSyscallLeave(state);
            return ret;
        }
        timeoutPtr = &timeoutVal;
    }

    for (;;) {
        int restart = 0;
        sceKernelClearEventFlag(g_recvEvfId, 0xFF000000U);
        g_ctx.recvReq.size = (SceInt32)size;
        sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_RECV_REQ);

        for (;;) {
            ret = sceKernelWaitEventFlag(
                g_recvEvfId,
                UDCD_EVF_ERROR | UDCD_EVF_STOP | UDCD_EVF_RECV_DONE | UDCD_EVF_DETACHED,
                5, &outBits, timeoutPtr);
            if (ret < 0) {
                ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                break;
            }
            if ((outBits & UDCD_EVF_DETACHED) != 0) {
                if ((SceUdcdForDriver_409DD196(g_udcdBus) & 2) == 0) {
                    ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                    break;
                }
                if (g_ctx.recvReq.returnCode < 0) {
                    restart = 1;
                    break;
                }
                continue;
            }
            if ((outBits & UDCD_EVF_STOP) != 0) {
                ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                break;
            }
            if ((outBits & UDCD_EVF_ERROR) != 0) {
                ret = g_recvLastError;
                break;
            }
            if ((outBits & UDCD_EVF_RECV_DONE) != 0) {
                SceUInt32 copyLen = (SceUInt32)g_ctx.recvReq.transmitted;
                int copyRet;
                if (size < copyLen)
                    copyLen = size;
                copyRet = sceKernelCopyToUser(userBuf, g_ctx.recvBuf, copyLen);
                ret = (copyRet != 0) ? copyRet : (int)copyLen;
                break;
            }
        }
        if (!restart)
            break;
    }

    sceKernelUnlockMutex(g_recvMutexId, 1);
    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_8664EF22(const void *userBuf, SceUInt32 size, const SceUInt32 *userTimeout)
{
    SceUInt32 state = sceSyscallEnter();
    SceUInt32 timeoutVal = 0;
    SceUInt32 *timeoutPtr = NULL;
    SceUInt32 outBits = 0;
    int ret;

    sceKernelLockMutex(g_sendMutexId, 1, NULL);

    if (userTimeout != NULL) {
        ret = sceKernelCopyFromUser(&timeoutVal, userTimeout, sizeof(timeoutVal));
        if (ret < 0) {
            sceKernelUnlockMutex(g_sendMutexId, 1);
            sceSyscallLeave(state);
            return ret;
        }
        timeoutPtr = &timeoutVal;
    }

    if (g_ctx.sendBuf == NULL) {
        sceKernelUnlockMutex(g_sendMutexId, 1);
        sceSyscallLeave(state);
        return SCE_ERROR_ERRNO_ENOBUFS;
    }

    ret = sceKernelCopyFromUser(g_ctx.sendBuf, userBuf, size);
    if (ret >= 0) {
        for (;;) {
            int restart = 0;
            sceKernelClearEventFlag(g_sendEvfId, 0xFF000000U);
            g_ctx.sendReq.size = (SceInt32)size;
            sceKernelSetEventFlag(g_mainEvfId, UDCD_EVF_SEND_REQ);

            for (;;) {
                ret = sceKernelWaitEventFlag(
                    g_sendEvfId,
                    UDCD_EVF_ERROR | UDCD_EVF_STOP | UDCD_EVF_SEND_DONE | UDCD_EVF_DETACHED,
                    5, &outBits, timeoutPtr);
                if (ret < 0) {
                    ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                    break;
                }
                if ((outBits & UDCD_EVF_DETACHED) != 0) {
                    if ((SceUdcdForDriver_409DD196(g_udcdBus) & 2) == 0) {
                        ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                        break;
                    }
                    if (g_ctx.sendReq.returnCode < 0) {
                        restart = 1;
                        break;
                    }
                    continue;
                }
                if ((outBits & UDCD_EVF_STOP) != 0) {
                    ret = SCE_UDCD_ERROR_USBDRIVER_CANCELED;
                    break;
                }
                if ((outBits & UDCD_EVF_ERROR) != 0) {
                    ret = g_sendLastError;
                    break;
                }
                if ((outBits & UDCD_EVF_SEND_DONE) != 0) {
                    ret = g_ctx.sendReq.transmitted;
                }
                break;
            }
            if (!restart)
                break;
        }
    }

    sceKernelUnlockMutex(g_sendMutexId, 1);
    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_238FD7A2(void)
{
    SceUInt32 state = sceSyscallEnter();
    int ret = SceUdcdForDriver_409DD196(g_udcdBus);
    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_D759499E(unsigned int port)
{
    SceUInt32 state;
    int ret;

    if (port > 2U)
        return -1;

    state = sceSyscallEnter();
    ret = SceUsbServForDriver_F0553A69((int)port);
    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_821DB78C(unsigned int port, int mode)
{
    SceUInt32 state;
    int ret;

    if (port > 2U)
        return -1;

    state = sceSyscallEnter();
    ret = sceUsbServMacSelect((int)port, mode);
    sceSyscallLeave(state);
    return ret;
}

int ScePdUdcdEval_5F36B037(void)
{
    SceUInt32 state = sceSyscallEnter();
    int ret;
    int port;

    ret = sceUsbdSuspend();
    if (ret < 0) {
        sceKernelPrintfWithInfo(6, &g_printfInfoUsbdSuspend, "ret=0x%x\n", ret);
    }

    ret = SceUdcdForDriver_D01CFD22();
    if (ret < 0) {
        sceKernelPrintfWithInfo(6, &g_printfInfoUdcdSuspend, "ret=0x%x\n", ret);
    }

    for (port = 0; port < 3; port++) {
        ScePervasiveForDriver_4AF7A01E(port, 11);
        ScePervasiveForDriver_AD1E81EB(port, 11);
        SceDebugForDriver_391B74B7("@@@ USB disabled #%d\n", port);
    }

    sceSyscallLeave(state);
    return 0;
}
