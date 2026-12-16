/*
 * psp_spi.cpp: Sony PSP2 platform SPI wrappers for GPS, HTTP, NetCtl, BBMC,
 * Motion, Power, and File I/O (0x81008B80-0x8100B326).
 */
#define PROVIDER_EMIT_LSDB_KEYS_INIT
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <liblocation.h>
#include <rtc.h>
#include <libhttp.h>
#include <libnetctl.h>
#include <libnetctl/netctl_inet_ext.h>
#include <motion.h>
#include <kernel/iofilemgr.h>
#include <kernel/iofilemgr_common.h>
extern "C" {
#include <kernel/openpsid.h>
}
#include <kernel/processmgr.h>
#include <std/stdio.h>
#include <std/string.h>
#include "provider_internal.h"
extern "C" {
int scePowerIsPowerOnline(void);
int scePowerIsLowBattery(void);
int SceNetCtl_C33D7374(int code, SceNetCtlInfo *info);
int SceMotion_AD0B62B7(SceMotionState *state);
SceUInt64 sceRtcGetAccumulativeTime(void);
}

static int s_netCtlCid = -1;
static unsigned char s_wifiBssids[16][6];

static void netCtlIpcEventCallback(int eventType, void *arg);

/* (0x810059E0) */
__attribute__((noinline))
int locationLogNmea(const char *sentence)
{
	if (g_locationLogger != NULL)
		return g_locationLogger->Log(4, sentence);
	return 0;
}

static inline void appendNmeaChecksum(char *buf)
{
	char *p = buf;

	while (*p != '$') {
		if (*p == '\0')
			return;
		p++;
	}

	char *q = p;
	unsigned char sum = 0;

	while (q[1] != '*') {
		q++;
		if (*q == '\0')
			return;
		sum ^= (unsigned char)*q;
	}

	char *dst = q + 2;
	unsigned int offset = (unsigned int)(dst - buf);

	if (offset < 1024)
		sce_paf_snprintf(dst, 1024 - offset, "%02X", (unsigned int)sum);
}

struct NmeaSatInfo {
	int prn;
	int elevation;
	int azimuth;
	int snr;
};

struct NmeaGpsInfo {
	SceDateTime time;
	float latitude;
	float longitude;
	float altitude;
	int fixQuality;
	int fixType;
	unsigned int satCount;
	float pdop;
	float hdop;
	float vdop;
	NmeaSatInfo sats[12];
	int usedPrns[12];
};

struct NmeaGsaInfo {
	int mode;
	int fixType;
	int usedPrns[12];
};

struct NmeaGsvInfo {
	unsigned int totalMsgs;
	unsigned int msgNum;
	unsigned int totalSats;
	NmeaSatInfo sats[4];
};

extern "C" {

/* (0x81008B80) */
int scePosNetCtlInetRegisterCallback(SceNetCtlCallback func, void *arg, int *cid)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetRegisterCallback\n");

	int ret = SceNetCtl_AC326DB7(func, arg, cid);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[WIFI] scePosNetCtlInetRegisterCallback result:0x%x cid[0x%x]\n",
				      ret, *cid);
	return ret;
}

} /* extern "C" */

/* (0x81008BD6) */
int Skyhook_open(void)
{
	int ret = 0;

	sce_paf_memset(s_wifiBssids, 0, sizeof(s_wifiBssids));
	if (g_locationLogger != NULL && s_netCtlCid == -1) {
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetRegisterCallback\n");
		ret = SceNetCtl_AC326DB7(netCtlIpcEventCallback, NULL, &s_netCtlCid);
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[WIFI] scePosNetCtlInetRegisterCallback result:0x%x cid[0x%x]\n",
					      ret, s_netCtlCid);
	}
	return ret;
}

/* (0x81008C60) */
int Skyhook_close(void)
{
	int ret = 0;

	if (s_netCtlCid >= 0) {
		ret = SceNetCtl_229EAA64(s_netCtlCid);
		s_netCtlCid = -1;
	}
	return ret;
}

extern "C" {

/* (0x81008C8A) */
int sceLocationGetDeviceUniqueId(char *outId)
{
	SceKernelOpenPsId psid;

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] sceLocationGetDeviceUniqueId\n");

	int ret = sceKernelGetOpenPsId(&psid);

	if (ret >= 0) {
		for (int i = 0; i < 16; i++)
			sce_paf_snprintf(&outId[i * 2], 3, "%02x", psid.id[i]);
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[ENV] sceLocationGetDeviceUniqueId result:0x%x UniqueId[%s]\n",
				      ret, outId);
	return ret;
}

/* (0x81008D22) */
int sceLocationGetPowerSupply(int *outSupply)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] sceLocationGetPowerSupply\n");

	int online = scePowerIsPowerOnline();
	int lowBat = scePowerIsLowBattery();
	int supply = 2;

	if (online == 0)
		supply = (lowBat != 0) ? 1 : 0;
	*outSupply = supply;

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] sceLocationGetPowerSupply PowerSupply[%d]\n", supply);
	return 0;
}

/* (0x81008D78) */
int sceLocationGetNetworkType(int *outType)
{
	int state;
	SceNetCtlInfo info;

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] sceLocationGetNetworkType\n");

	int ret = sceNetCtlInetGetState(&state);

	if (ret != 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[ENV] sceLocationGetNetworkType GetState Error:0x%x\n",
					      ret);
		return ret;
	}

	ret = SceNetCtl_C33D7374(SCE_NET_CTL_INFO_DEVICE, &info);
	if (ret != 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[ENV] sceLocationGetNetworkType GetInfo Error:0x%x\n",
					      ret);
		return ret;
	}

	int netType = 0;

	if (state == SCE_NET_CTL_STATE_IPOBTAINED) {
		if (info.device == SCE_NET_CTL_DEVICE_WIRELESS)
			netType = 1;
		else if (info.device == SCE_NET_CTL_DEVICE_PHONE)
			netType = 2;
		else
			netType = 3;
	}
	*outType = netType;

	if (netType == 1) {
		if (g_locationLogger == NULL)
			return ret;
		if (g_locationLogger->GetFakeWifiAs3g() != 0) {
			*outType = 2;
			if (g_locationLogger == NULL)
				return ret;
			g_locationLogger->Log(2, "[ENV] Fake WiFi connection as 3G\n");
		}
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[ENV] sceLocationGetNetworkType result:0x%x type[%d]\n",
				      ret, *outType);
	return ret;
}

/* (0x81008E72) */
SceUInt64 sceLocationGetAccumulativeTime(void)
{
	return sceRtcGetAccumulativeTime();
}

/* (0x81008E7A) */
int scePosGpsOpen(SceUID cbId)
{
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsOpen cbid[0x%x]\n", cbId);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->GpsOpen(cbId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsOpen result:0x%x\n", ret);
	return ret;
}

/* (0x81008ED6) */
int scePosGpsStart(int mode)
{
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsStart mode[%d]\n", mode);

	if (g_locationDevice != NULL) {
		ret = g_locationDevice->GpsStart(mode);
		if (g_locationLogger != NULL)
			providerStatsStartTtff(
				reinterpret_cast<LocationStatsBlock *>(&g_locationLogger->m_timeoutTask.m_startTime));
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsStart result:0x%x\n", ret);
	return ret;
}

/* (0x81008F46) */
int scePosGpsStop(void)
{
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsStop\n");

	if (g_locationDevice != NULL)
		ret = g_locationDevice->GpsStop();

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		logger->SetGpsSnapshot(NULL, NULL);
		providerStatsCancelTtff(
			reinterpret_cast<LocationStatsBlock *>(&logger->m_timeoutTask.m_startTime));
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsStop result:0x%x\n", ret);
	return ret;
}

/* (0x81008FBC) */
int scePosGpsClose(void)
{
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsClose\n");

	if (g_locationDevice != NULL)
		ret = g_locationDevice->GpsClose();

	if (g_locationLogger != NULL)
		g_locationLogger->SetGpsSatelliteCount(0);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsClose result:0x%x\n", ret);
	return ret;
}

/* (0x81009024) */
int scePosGpsGetState(int *outState)
{
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsGetState\n");

	if (g_locationDevice != NULL)
		ret = g_locationDevice->GpsGetSatellites(outState);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[GPS] scePosGpsGetState result:0x%x status(0x%x)\n",
				      ret, *outState);
	return ret;
}

/* (0x81009086) */
int scePosGpsGetData(GpsLocation *outData, GpsSatellites *outSats)
{
	GpsLocation loc;
	GpsSatellites sats;
	int ret = -2143748061; /* 0x80390023 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsGetData\n");

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL)
		logger->AddSensorActiveMask(1);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->GpsGetData(&loc, &sats);

	sce_paf_memset(outData, 0, sizeof(GpsLocation));
	outData->time = loc.time;
	outData->hdop = loc.hdop;
	outData->vdop = loc.vdop;
	outData->pdop = loc.pdop;
	outData->fixQuality = loc.fixQuality;
	outData->fixType = loc.fixType;
	outData->noClock = loc.noClock;
	outData->latitude = loc.latitude;
	outData->longitude = loc.longitude;
	outData->altitude = loc.altitude;
	outData->geoidSeparation = loc.geoidSeparation;
	outData->speed = loc.speed;
	outData->course = loc.course;
	outData->magneticCourse = loc.magneticCourse;

	sce_paf_memset(outSats, 0, sizeof(GpsSatellites));
	outSats->count = sats.count;
	for (int i = 0; i < GPS_SATELLITES_MAX; i++) {
		sce_paf_memset(&outSats->satellite[i], 0, sizeof(GpsSatellite));
		outSats->satellite[i].prn = sats.satellite[i].prn;
		outSats->satellite[i].elevation = sats.satellite[i].elevation;
		outSats->satellite[i].azimuth = sats.satellite[i].azimuth;
		outSats->satellite[i].snr = sats.satellite[i].snr;
		outSats->satellite[i].used = sats.satellite[i].used;
	}

	if (ret == 0 && outData->fixType == 1)
		outData->fixType = 2;

	if (logger != NULL) {
		if (outData->noClock == 0)
			providerStatsRecordTtff(
				reinterpret_cast<LocationStatsBlock *>(&logger->m_timeoutTask.m_startTime));

		if (logger->CheckLogMask(4) == 4) {
			NmeaGpsInfo info;

			info.time = outData->time;
			info.latitude = outData->latitude;
			info.longitude = outData->longitude;
			info.altitude = outData->altitude;
			info.fixQuality = outData->fixQuality;
			info.fixType = outData->fixType;
			info.satCount = outSats->count;
			info.pdop = 0.0f;
			info.hdop = outData->hdop;
			info.vdop = 0.0f;

			for (unsigned int i = 0; i < 12; i++) {
				info.sats[i].prn = outSats->satellite[i].prn;
				info.sats[i].elevation = outSats->satellite[i].elevation;
				info.sats[i].azimuth = outSats->satellite[i].azimuth;
				info.sats[i].snr = outSats->satellite[i].snr;
				info.usedPrns[i] = (outSats->satellite[i].used != 0)
							   ? outSats->satellite[i].prn
							   : 0;
			}

			char nmea[1024];

			/* $GPGGA */
			sce_paf_memset(nmea, 0, sizeof(nmea));
			char latDir = (info.latitude >= 0.0f) ? 'N' : 'S';
			float absLat = (info.latitude >= 0.0f) ? info.latitude : (float)(-(double)info.latitude);
			float latMin = (absLat - (float)(int)absLat) * 60.0f;
			char lonDir = (info.longitude >= 0.0f) ? 'E' : 'W';
			float absLon = (info.longitude >= 0.0f) ? info.longitude : (float)(-(double)info.longitude);
			float lonMin = (absLon - (float)(int)absLon) * 60.0f;

			sce_paf_snprintf(
				nmea, sizeof(nmea),
				"$GPGGA,%02d%02d%02d.%02d,%02d%07.4f,%c,%03d%07.4f,%c,%d,%02d,%01.1f,%.1f,M,,,,0000*",
				info.time.hour, info.time.minute, info.time.second,
				info.time.microsecond / 10000U,
				(unsigned int)absLat, (double)latMin, latDir,
				(unsigned int)absLon, (double)lonMin, lonDir,
				info.fixQuality, info.satCount,
				(double)info.hdop, (double)info.altitude);
			appendNmeaChecksum(nmea);
			nmea[sce_paf_strlen(nmea)] = '\n';
			locationLogNmea(nmea);

			/* $GPGSA */
			sce_paf_memset(nmea, 0, sizeof(nmea));
			NmeaGsaInfo gsa;

			gsa.mode = 0;
			gsa.fixType = info.fixType;
			for (int i = 0; i < 12; i++)
				gsa.usedPrns[i] = info.usedPrns[i];

			sce_paf_snprintf(nmea, sizeof(nmea), "$GPGSA,A,%1d", gsa.fixType);
			char *cursor = nmea;

			while (*cursor != '\0')
				cursor++;
			unsigned int remain = (unsigned int)(sizeof(nmea) - (size_t)(cursor - nmea));

			for (unsigned int i = 0; i < 12; i++) {
				if (gsa.usedPrns[i] != 0)
					sce_paf_snprintf(cursor, remain, ",%02d", gsa.usedPrns[i]);
				else
					sce_paf_snprintf(cursor, remain, ",");
				char *prev = cursor;

				while (*cursor != '\0')
					cursor++;
				remain -= (unsigned int)(cursor - prev);
			}
			sce_paf_snprintf(cursor, remain, ",%01.1f,%01.1f,%01.1f*",
					 (double)info.pdop, (double)info.hdop, (double)info.vdop);
			appendNmeaChecksum(nmea);
			nmea[sce_paf_strlen(nmea)] = '\n';
			locationLogNmea(nmea);

			/* $GPGSV */
			unsigned int msgTotal = (info.satCount >> 2) + ((info.satCount & 3) ? 1U : 0U);

			for (unsigned int msgIdx = 0; msgIdx < msgTotal; msgIdx++) {
				sce_paf_memset(nmea, 0, sizeof(nmea));
				NmeaGsvInfo gsv;

				gsv.totalMsgs = msgTotal;
				gsv.msgNum = msgIdx + 1;
				gsv.totalSats = info.satCount;
				for (int j = 0; j < 4; j++)
					gsv.sats[j] = info.sats[msgIdx * 4 + j];

				sce_paf_snprintf(nmea, sizeof(nmea), "$GPGSV,%1d,%1d,%02d",
						 gsv.totalMsgs, gsv.msgNum, gsv.totalSats);

				unsigned int countInMsg = 4;

				if (4 * gsv.msgNum >= gsv.totalSats)
					countInMsg = gsv.totalSats - 4 * gsv.msgNum + 4;

				char *p = nmea;

				while (*p != '\0')
					p++;
				unsigned int rem = (unsigned int)(sizeof(nmea) - (size_t)(p - nmea));

				for (unsigned int j = 0; j < countInMsg; j++) {
					sce_paf_snprintf(p, rem, ",%02d,%02d,%03d,%02d",
							 gsv.sats[j].prn, gsv.sats[j].elevation,
							 gsv.sats[j].azimuth, gsv.sats[j].snr);
					char *prev = p;

					while (*p != '\0')
						p++;
					rem -= (unsigned int)(p - prev);
				}
				sce_paf_snprintf(p, rem, "*");
				appendNmeaChecksum(nmea);
				nmea[sce_paf_strlen(nmea)] = '\n';
				locationLogNmea(nmea);
			}
		}
	}

	if (g_locationLogger != NULL) {
		g_locationLogger->Log(
			2,
			"[GPS] scePosGpsGetData datetime[%d/%02d/%02d %02d:%02d:%02d.%03d]\n",
			outData->time.year, outData->time.month, outData->time.day,
			outData->time.hour, outData->time.minute, outData->time.second,
			outData->time.microsecond / 1000U);
		if (g_locationLogger != NULL) {
			g_locationLogger->Log(
				2,
				"[GPS] scePosGpsGetData latitude[%f] longitude[%f] altitude[%f] altitude_WGS84[%f] quality[%d] mode[%d] hdop[%f] vdop[%f] pdop[%f] speed[%f] status[%d] trueHeading[%f] magnHeading[%f]\n",
				(double)outData->latitude, (double)outData->longitude,
				(double)outData->altitude, (double)outData->geoidSeparation,
				outData->fixQuality, outData->fixType,
				(double)outData->hdop, (double)outData->vdop,
				(double)outData->pdop, (double)outData->speed,
				outData->noClock,
				(double)outData->course, (double)outData->magneticCourse);
		}
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsGetData Satellite Num [%d]\n", outSats->count);

	for (unsigned char i = 0; i < outSats->count; i++) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(
				2,
				"[GPS] scePosGpsGetData Sattellite[%d] used[%d] id[%d] elev[%d] azimuth[%d] snr[%d]\n",
				i, outSats->satellite[i].used, outSats->satellite[i].prn,
				outSats->satellite[i].elevation, outSats->satellite[i].azimuth,
				outSats->satellite[i].snr);
	}

	if (logger != NULL) {
		logger->SetGpsSatelliteCount(outSats->count);
		logger->SetGpsSnapshot(reinterpret_cast<const LocationGpsFixData *>(outData), outSats);
	}

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[GPS] scePosGpsGetData result:0x%x\n", ret);
	return ret;
}

/* (0x81009AFC) */
int scePosHttpCreateTemplate(const char *userAgent, int httpVer, int autoProxyConf)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpCreateTemplate agent[%s] httpVer[%d] autoProxy[%d]\n",
				      userAgent, httpVer, autoProxyConf);

	int ret = sceHttpCreateTemplate(userAgent, httpVer, autoProxyConf);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpCreateTemplate result:0x%x\n", ret);
	return ret;
}

/* (0x81009B54) */
int scePosHttpDeleteTemplate(int tmplId)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpDeleteTemplate tmplId[0x%x]\n", tmplId);

	int ret = sceHttpDeleteTemplate(tmplId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpDeleteTemplate tmplId[0x%x] result:0x%x\n",
				      tmplId, ret);
	return ret;
}

/* (0x81009BA2) */
int scePosHttpCreateConnectionWithURL(int tmplId, const char *url, int enableKeepalive)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpCreateConnectionWithURL tmplId[0x%x] url[%s] keepalive[%d]\n",
				      tmplId, url, enableKeepalive);

	int ret = sceHttpCreateConnectionWithURL(tmplId, url, enableKeepalive);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpCreateConnectionWithURL tmplId[0x%x] result:0x%x\n",
				      tmplId, ret);
	return ret;
}

/* (0x81009BFC) */
int scePosHttpDeleteConnection(int connId)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpDeleteConnection connectionId[0x%x]\n", connId);

	int ret = sceHttpDeleteConnection(connId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpDeleteConnection connectionId[0x%x] result:0x%x\n",
				      connId, ret);
	return ret;
}

/* (0x81009C4A) */
int scePosHttpCreateRequestWithURL(int connId, int method, const char *url, SceULong64 contentLength)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpCreateRequestWithURL connectionId[0x%x] method[%d] url[%s] length[%d]\n",
				      connId, method, url, contentLength);

	int ret = sceHttpCreateRequestWithURL(connId, method, url, contentLength);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpCreateRequestWithURL connectionId[0x%x] result:0x%x\n",
				      connId, ret);
	return ret;
}

/* (0x81009CB8) */
int scePosHttpDeleteRequest(int reqId)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpDeleteRequest requestId[0x%x]\n", reqId);

	int ret = sceHttpDeleteRequest(reqId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpDeleteRequest requestId[0x%x] result:0x%x\n",
				      reqId, ret);
	return ret;
}

/* (0x81009D06) */
int scePosHttpSetAutoRedirect(int id, int enable)
{
	(void)id;
	(void)enable;
	return 0;
}

/* (0x81009D0A) */
int scePosHttpSendRequest(int reqId, const void *postData, SceSize size)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpSendRequest request[0x%x] size[%d]\n",
				      reqId, size);

	SceHttpMemoryPoolStats stats;

	memset(&stats, 0, sizeof(stats));
	if (g_locationLogger != NULL) {
		sceHttpGetMemoryPoolStats(&stats);
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[HTTP] Pool Size[%d] Current Inuse[%d] Max Inuse[%d]\n",
					      stats.poolSize, stats.currentInuseSize,
					      stats.maxInuseSize);
	}

	int ret;

	if (g_locationConfig != NULL && (g_locationConfig->GetMethodState()->m_flags & 0x100) != 0)
		ret = -2143088510; /* 0x80431082 */
	else
		ret = sceHttpSendRequest(reqId, postData, size);

	if (g_locationLogger != NULL) {
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpSendRequest request[0x%x] result:0x%x\n",
				      reqId, ret);
		if (g_locationLogger != NULL) {
			SceHttpMemoryPoolStats afterStats;

			memset(&afterStats, 0, sizeof(afterStats));
			sceHttpGetMemoryPoolStats(&afterStats);
			if (g_locationLogger != NULL)
				g_locationLogger->Log(2,
						      "[HTTP] Pool Size[%d] Current Inuse[%d] Max Inuse[%d]\n",
						      afterStats.poolSize,
						      afterStats.currentInuseSize,
						      afterStats.maxInuseSize);
		}
	}
	return ret;
}

/* (0x81009E2A) */
int scePosHttpAbortRequest(int reqId)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpAbortRequest request[0x%x]\n", reqId);

	int ret = sceHttpAbortRequest(reqId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpAbortRequest request[0x%x] result:0x%x\n",
				      reqId, ret);
	return ret;
}

/* (0x81009E78) */
int scePosHttpGetStatusCode(int reqId, int *statusCode)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpGetStatusCode request[0x%x]\n", reqId);

	int ret = sceHttpGetStatusCode(reqId, statusCode);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpGetStatusCode result:0x%x statusCode[0x%x]\n",
				      ret, *statusCode);
	return ret;
}

/* (0x81009ECC) */
int scePosHttpGetAllResponseHeaders(int reqId, char **header, SceSize *headerSize)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpGetAllResponseHeaders request[0x%x]\n",
				      reqId);

	int ret = sceHttpGetAllResponseHeaders(reqId, header, headerSize);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpGetAllResponseHeaders request[0x%x] result:0x%x headerSize[%d]\n",
				      reqId, ret, *headerSize);
	return ret;
}

/* (0x81009F26) */
int scePosHttpReadData(int reqId, void *data, SceSize size)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[HTTP] scePosHttpReadData request[0x%x] size[%d]\n",
				      reqId, size);

	SceHttpMemoryPoolStats stats;

	memset(&stats, 0, sizeof(stats));
	if (g_locationLogger != NULL) {
		sceHttpGetMemoryPoolStats(&stats);
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[HTTP] Pool Size[%d] Current Inuse[%d] Max Inuse[%d]\n",
					      stats.poolSize, stats.currentInuseSize,
					      stats.maxInuseSize);
	}

	int ret = sceHttpReadData(reqId, data, size);

	if (ret < 0) {
		if (g_locationLogger == NULL)
			return ret;
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpReadData request[0x%x] error[0x%x]\n",
				      reqId, ret);
	} else {
		if (g_locationLogger == NULL)
			return ret;
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpReadData request[0x%x] resultSize[%d]\n",
				      reqId, ret);
	}

	if (g_locationLogger != NULL) {
		SceHttpMemoryPoolStats afterStats;

		memset(&afterStats, 0, sizeof(afterStats));
		sceHttpGetMemoryPoolStats(&afterStats);
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[HTTP] Pool Size[%d] Current Inuse[%d] Max Inuse[%d]\n",
					      afterStats.poolSize,
					      afterStats.currentInuseSize,
					      afterStats.maxInuseSize);
	}
	return ret;
}

/* (0x8100A068) */
int scePosHttpAddRequestHeader(int id, const char *name, const char *value, SceUInt32 mode)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpAddRequestHeader id[0x%08x] name[%s] value[%s] mode[0x%08x])\n",
				      id, name, value, mode);

	int ret = sceHttpAddRequestHeader(id, name, value, mode);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpAddRequestHeader id[0x%08x] result:0x%x\n",
				      id, ret);
	return ret;
}

/* (0x8100A0C8) */
int scePosHttpRemoveRequestHeader(int id, const char *name)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpRemoveRequestHeader id[0x%08x] name[%s]\n",
				      id, name);

	int ret = sceHttpRemoveRequestHeader(id, name);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[HTTP] scePosHttpRemoveRequestHeader id[0x%08x] result:0x%x\n",
				      id, ret);
	return ret;
}

/* (0x8100A11E) */
int scePosNetCtlInetGetResult(int eventType, int *errorCode)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[WIFI] scePosNetCtlInetGetResult eventType[0x%x]\n",
				      eventType);

	int ret = SceNetCtl_300E8877(eventType, errorCode);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[WIFI] scePosNetCtlInetGetResult result:0x%x errorCode[0x%x]\n",
				      ret, *errorCode);
	return ret;
}

/* (0x8100A172) */
int scePosNetCtlInetUnregisterCallback(int cid)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[WIFI] scePosNetCtlInetUnregisterCallback cid[0x%x]\n",
				      cid);

	int ret = SceNetCtl_229EAA64(cid);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[WIFI] scePosNetCtlInetUnregisterCallback result:0x%x\n",
				      ret);
	return ret;
}

/* (0x8100A1BA) */
int scePosNetCtlInetScan(int ssids, int ssidsNum)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetScan ssidsNum[%d]\n", ssidsNum);

	int ret = -2146430209; /* 0x801012FF */

	if (g_locationLogger != NULL)
		g_locationLogger->AddSensorActiveMask(4);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->WifiScanStart(ssids, ssidsNum);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetScan result:0x%x\n", ret);
	return ret;
}

/* (0x8100A22E) */
int scePosNetCtlInetGetScanInfoNum(void)
{
	if (g_locationLogger != NULL) {
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetGetScanInfoNum\n");
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[WIFI] scePosNetCtlInetGetScanInfoBssid numBssid[%d]\n",
					      16);
	}

	int ret = -2146430209; /* 0x801012FF */

	if (g_locationDevice != NULL)
		ret = g_locationDevice->WifiGetScanInfo(reinterpret_cast<int>(s_wifiBssids), 16);

	if (g_locationLogger != NULL) {
		g_locationLogger->Log(
			2,
			"[WIFI] scePosNetCtlInetGetScanInfoBssid result:0x%x pBssids[0x%02x%02x%02x%02x%02x%02x]\n",
			ret, s_wifiBssids[0][0], s_wifiBssids[0][1], s_wifiBssids[0][2],
			s_wifiBssids[0][3], s_wifiBssids[0][4], s_wifiBssids[0][5]);
		if (g_locationLogger != NULL) {
			g_locationLogger->SetWifiApCount(ret);
			if (g_locationLogger != NULL)
				g_locationLogger->Log(2,
						      "[WIFI] scePosNetCtlInetGetScanInfoNum result:0x%x\n",
						      ret);
		}
	}
	return ret;
}

/* (0x8100A30A) */
int scePosNetCtlInetGetScanInfoByBssid(const unsigned char *bssid, ScePosWifiScanInfo *outInfo)
{
	ScePosWifiScanInfo tmp;
	int ret = -2146430209; /* 0x801012FF */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(
			2,
			"[WIFI] scePosNetCtlInetGetScanInfoByBssid pBssids[0x%02x%02x%02x%02x%02x%02x]\n",
			bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->WifiGetScanInfoByBssid(const_cast<unsigned char *>(bssid),
							       &tmp);

	if (ret != 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[WIFI] scePosNetCtlInetGetScanInfoByBssid result:0x%x\n",
					      ret);
	} else {
		sce_paf_memset(outInfo, 0, sizeof(ScePosWifiScanInfo));
		outInfo->status = tmp.status;
		outInfo->scannedTime = tmp.scannedTime;
		sce_paf_memcpy(outInfo->bssid, tmp.bssid, 6);
		sce_paf_strncpy(outInfo->ssid, tmp.ssid, 33);
		outInfo->ssidLen = tmp.ssidLen;
		outInfo->wifiSecurity = tmp.wifiSecurity;
		outInfo->rssiDbm = tmp.rssiDbm;
		outInfo->rssiPercentage = tmp.rssiPercentage;
		outInfo->channel = tmp.channel;
		outInfo->scannedAccumulativeTime = tmp.scannedAccumulativeTime;

		if (g_locationLogger != NULL)
			g_locationLogger->Log(
				2,
				"[WIFI] scePosNetCtlInetGetScanInfoByBssid result:0x%x scennedTime[%lld] bssid[0x%02x%02x%02x%02x%02x%02x] ssid[%s] ssidlen[%d] wifi_security[%d] rssiDbm[%d] rssiPercentage[%d] channel[%d] scannedAccumulativeTime[%llu]\n",
				ret, outInfo->scannedTime,
				outInfo->bssid[0], outInfo->bssid[1], outInfo->bssid[2],
				outInfo->bssid[3], outInfo->bssid[4], outInfo->bssid[5],
				outInfo->ssid, outInfo->ssidLen, outInfo->wifiSecurity,
				outInfo->rssiDbm, outInfo->rssiPercentage, outInfo->channel,
				outInfo->scannedAccumulativeTime);
	}
	return ret;
}

/* (0x8100A476) */
int scePosNetCtlInetGetScanInfo(int idx, ScePosWifiScanInfo *outInfo)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[WIFI] scePosNetCtlInetGetScanInfo idx[%d]\n", idx);

	int ret = scePosNetCtlInetGetScanInfoByBssid(s_wifiBssids[idx], outInfo);

	if (ret != 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[WIFI] scePosNetCtlInetGetScanInfo idx[%d] result:0x%x\n",
					      idx, ret);
	} else if (g_locationLogger != NULL) {
		g_locationLogger->Log(
			2,
			"[WIFI] scePosNetCtlInetGetScanInfo idx[%d] result:0x%x scennedTime[%lld] bssid[0x%02x%02x%02x%02x%02x%02x] ssid[%s] ssidlen[%d] wifi_security[%d] rssiDbm[%d] rssiPercentage[%d] channel[%d] scannedAccumulativeTime[%llu]\n",
			idx, ret, outInfo->scannedTime,
			outInfo->bssid[0], outInfo->bssid[1], outInfo->bssid[2],
			outInfo->bssid[3], outInfo->bssid[4], outInfo->bssid[5],
			outInfo->ssid, outInfo->ssidLen, outInfo->wifiSecurity,
			outInfo->rssiDbm, outInfo->rssiPercentage, outInfo->channel,
			outInfo->scannedAccumulativeTime);
	}
	return ret;
}

/* (0x8100A554) */
int scePosBbmcSubscribeFeatureId(int cbId)
{
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcSubscribeFeatureId cbId[0x%08x]\n", cbId);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->BbmcSubscribe(cbId);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcSubscribeFeatureId result:0x%x\n", ret);
	return ret;
}

/* (0x8100A5B0) */
int scePosBbmcUnsubscribeFeature(int id)
{
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcUnsubscribeFeature id[0x%08x]\n", id);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->BbmcUnsubscribe(id);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcUnsubscribeFeature result:0x%x\n", ret);
	return ret;
}

/* (0x8100A60C) */
int scePosBbmcClearEvent(int id, int eventToClear)
{
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[3G] scePosBbmcClearEvent id[0x%08x] eventToClear[0x%x]\n",
				      id, eventToClear);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->BbmcClearEvent(id, eventToClear);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcClearEvent result:0x%x\n", ret);
	return ret;
}

/* (0x8100A672) */
int scePosBbmcResumeSubscriberCallback(int id)
{
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[3G] scePosBbmcResumeSubscriberCallback id[0x%08x]\n",
				      id);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->BbmcResumeCallback(id);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2,
				      "[3G] scePosBbmcResumeSubscriberCallback result:0x%x\n",
				      ret);
	return ret;
}

/* (0x8100A6CE) */
int scePosBbmcReqCellLocationInfo(int id)
{
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcReqCellLocationInfo id[0x%08x]\n", id);

	if (g_locationLogger != NULL)
		g_locationLogger->AddSensorActiveMask(2);

	if (g_locationDevice != NULL)
		ret = g_locationDevice->BbmcGetCellStart(id);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcReqCellLocationInfo result:0x%x\n", ret);
	return ret;
}

/* (0x8100A73C) */
int scePosBbmcGetCellLocationInfo(BbmcCellLocationInfo *outInfo)
{
	BbmcCellLocationInfo tmp;
	int ret = -2144141311; /* 0x80330001 */

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[3G] scePosBbmcGetCellLocationInfo\n");

	sce_paf_memset(&tmp, 0, sizeof(tmp));
	if (g_locationDevice != NULL) {
		ret = g_locationDevice->BbmcGetCellDone(&tmp);
		if (ret == 0) {
			sce_paf_memset(outInfo, 0, sizeof(BbmcCellLocationInfo));
			outInfo->radioIf = tmp.radioIf;
			outInfo->validFlag = tmp.validFlag;
			outInfo->numCell = tmp.numCell;
			for (int i = 0; i < outInfo->numCell; i++) {
				outInfo->cells[i].cellId = tmp.cells[i].cellId;
				outInfo->cells[i].timing = tmp.cells[i].timing;
				outInfo->cells[i].lac = tmp.cells[i].lac;
				outInfo->cells[i].mcc = tmp.cells[i].mcc;
				outInfo->cells[i].mnc = tmp.cells[i].mnc;
				outInfo->cells[i].rssi = tmp.cells[i].rssi;
				outInfo->cells[i].psc = tmp.cells[i].psc;
			}
		}
	}

	if (g_locationLogger != NULL) {
		if (outInfo->numCell != 0 && outInfo->validFlag != 0) {
			g_locationLogger->SetCellInfo(outInfo->numCell, &outInfo->cells[0]);
		} else if (g_locationLogger->m_debugInfo != NULL) {
			g_locationLogger->m_debugInfo->cellRadioIf = 0;
			sce_paf_memset(g_locationLogger->m_debugInfo->cellInfo, 0,
				       sizeof(g_locationLogger->m_debugInfo->cellInfo));
		}
	}

	if (ret == 0) {
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[3G] -------- CellLocationInfo Disp Start ---------\n");
		if (g_locationLogger != NULL)
			g_locationLogger->Log(
				2,
				"[3G]  CellLocationInfo radioIF:%d valid_flag:%d numCell:%d\n",
				outInfo->radioIf, outInfo->validFlag, outInfo->numCell);
		if (outInfo->numCell > 0 && outInfo->numCell <= 16) {
			for (int i = 0; i < outInfo->numCell; i++) {
				if (g_locationLogger != NULL)
					g_locationLogger->Log(
						2,
						"[3G] CellInfo[%d/%d] cell_id[0x%x] timing[0x%x] lac[0x%x] mcc[0x%x] mnc[0x%x] rssi[%d] psc[0x%x]\n",
						i, outInfo->numCell,
						outInfo->cells[i].cellId,
						outInfo->cells[i].timing,
						outInfo->cells[i].lac,
						outInfo->cells[i].mcc,
						outInfo->cells[i].mnc,
						outInfo->cells[i].rssi,
						outInfo->cells[i].psc);
			}
		}
		if (g_locationLogger != NULL)
			g_locationLogger->Log(2,
					      "[3G] -------- CellLocationInfo Disp End ---------\n");
	}
	return ret;
}

/* (0x8100A8FC) */
int scePosMotionGetState(ScePosMotionState *outState)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] scePosMotionGetState\n");

	SceMotionState state = { 0 };
	int ret = SceMotion_AD0B62B7(&state);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[ENV] sceMotionGetStateInternal() returns 0x%x\n");

	if (ret == 0) {
		outState->timestamp = state.timestamp;
		outState->acceleration = state.acceleration;
		outState->angularVelocity = state.angularVelocity;
		outState->deviceQuat = state.deviceQuat;

		const double *rotSrc = reinterpret_cast<const double *>(&state.rotationMatrix);
		const double *nedSrc = reinterpret_cast<const double *>(&state.nedMatrix);

		outState->rotationMatrix[0] = rotSrc[0];
		outState->rotationMatrix[1] = rotSrc[1];
		outState->rotationMatrix[2] = rotSrc[2];
		outState->rotationMatrix[3] = rotSrc[3];
		outState->rotationMatrix[4] = rotSrc[4];
		outState->rotationMatrix[5] = rotSrc[5];
		outState->rotationMatrix[6] = rotSrc[6];
		outState->rotationMatrix[7] = rotSrc[7];
		outState->nedMatrix[0] = nedSrc[0];
		outState->nedMatrix[1] = nedSrc[1];
		outState->nedMatrix[2] = nedSrc[2];
		outState->nedMatrix[3] = nedSrc[3];
		outState->nedMatrix[4] = nedSrc[4];
		outState->nedMatrix[5] = nedSrc[5];
		outState->nedMatrix[6] = nedSrc[6];
		outState->nedMatrix[7] = nedSrc[7];
		outState->basicOrientation = state.basicOrientation;
		outState->hostTimestamp = state.hostTimestamp;
		outState->magnFieldStability = state.magnFieldStability;
	}
	return ret;
}

/* (0x8100AA6C) */
SceUID sceLocationIoOpen(const char *file, int flags, SceMode mode)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoOpen(%s, %d, %d) start\n",
				      file, flags, mode);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	SceUID fd = sceIoOpen(file, flags, mode);

	if (fd >= 0) {
		VfsBuffCtlIoctlArg ioctlArg;

		sce_paf_memset(&ioctlArg, 0, sizeof(ioctlArg));
		ioctlArg.ioCacheSize = 4096;
		ioctlArg.mask = 8;
		int ioctlRet = sceIoIoctl(fd, 0x1001, &ioctlArg, sizeof(ioctlArg), NULL, 0);

		if (ioctlRet < 0 && g_locationLogger != NULL)
			g_locationLogger->Log(2, "[IO] sceIoIoctl() failed [0x%x]\n", ioctlRet);
	}

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoOpen() returns [0x%x] ellapse [%f] msec\n",
			    fd, (double)(endUs - startUs) / 1000.0);
		if ((flags & SCE_O_WRONLY) != 0) {
			if (g_locationLogger != NULL)
				g_locationLogger->Log(2, "Opening file[%s]\n", file);

			paf::memory::HeapAllocator *heap = g_locationHeap;

			if (g_locationLogger != NULL)
				g_locationLogger->Log(2, "HeapAlloc = 0x%x\n", heap);

			void *membase;
			size_t memsize;

			heap->GetRange(&membase, &memsize);
			if (g_locationLogger != NULL) {
				g_locationLogger->Log(2, "allocator type = %d\n", heap->GetType());
				if (g_locationLogger != NULL) {
					g_locationLogger->Log(2, "allocator name = %s\n",
							      heap->GetName());
					if (g_locationLogger != NULL)
						g_locationLogger->Log(
							2,
							"allocator range = addr:0x%p, size:%d bytes\n",
							membase, memsize);
				}
			}

			size_t freeSize = heap->GetFreeSize();

			if (g_locationLogger != NULL)
				g_locationLogger->Log(2, "allocator free size = %d bytes\n",
						      freeSize);
		}
	}
	return fd;
}

/* (0x8100AC6E) */
int sceLocationIoClose(SceUID fd)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoClose(0x%x) start\n", fd);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	int ret = sceIoClose(fd);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoClose() returns [0x%x] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100ACEC) */
SceSSize sceLocationIoRead(SceUID fd, void *buf, SceSize size)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoRead(0x%x, %d) start\n", fd, size);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	SceSSize ret = sceIoRead(fd, buf, size);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoRead() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100AD76) */
SceSSize sceLocationIoWrite(SceUID fd, const void *buf, SceSize size)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoWrite(0x%x, %u) start\n", fd, size);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	SceSSize ret = sceIoWrite(fd, buf, size);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoWrite() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100AE00) */
int sceLocationIoRemove(const char *file)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoRemove(%s) start\n", file);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	int ret = sceIoRemove(file);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoRemove() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100AE7E) */
int sceLocationIoMkdir(const char *dir, SceMode mode)
{
	int ret = sceIoMkdir(dir, mode);

	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoMkdir(%s, %d) returns [0x%x]\n",
				      dir, mode, ret);
	return ret;
}

/* (0x8100AEB2) */
SceUID sceLocationIoDopen(const char *dirname)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoDopen(%s) start\n", dirname);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	SceUID ret = sceIoDopen(dirname);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoDopen() returns [0x%x] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100AF30) */
int sceLocationIoDclose(SceUID fd)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoDclose(0x%x) start\n", fd);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	int ret = sceIoDclose(fd);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoDclose() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100AFAE) */
int sceLocationIoDread(SceUID fd, SceIoDirent *dir)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoDread(0x%x) start\n", fd);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	int ret = sceIoDread(fd, dir);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoDread() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100B032) */
int sceLocationIoGetstat(const char *file, SceIoStat *stat)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoGetstat(%s) start\n", file);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	int ret = sceIoGetstat(file, stat);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoGetstat() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

/* (0x8100B0B6) */
SceSSize sceLocationIoPread(SceUID fd, void *data, SceSize size, SceOff offset)
{
	if (g_locationLogger != NULL)
		g_locationLogger->Log(2, "[IO] sceLocationIoPread(0x%x, %d, %lld) start\n",
				      fd, size, offset);

	SceUInt32 startUs = sceKernelGetProcessTimeLow();
	SceSSize ret = sceIoPread(fd, data, size, offset);

	LocationLogger *logger = g_locationLogger;

	if (logger != NULL) {
		SceUInt32 endUs = sceKernelGetProcessTimeLow();

		logger->Log(2,
			    "[IO] sceLocationIoPread() returns [%d] ellapse [%f] msec\n",
			    ret, (double)(endUs - startUs) / 1000.0);
	}
	return ret;
}

} /* extern "C" */

/* (0x8100B158) */
static void netCtlIpcEventCallback(int eventType, void *arg)
{
	(void)arg;
	SceDateTime time;

	sceRtcGetCurrentClock(&time, 0);
	if (g_locationLogger == NULL)
		return;

	int errCode = 0;
	int ret;

	switch (eventType) {
	case 1:
		ret = SceNetCtl_300E8877(eventType, &errCode);
		if (g_locationLogger != NULL) {
			g_locationLogger->Log(
				2,
				"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_DISCONNECTED event received\n");
			if (g_locationLogger != NULL)
				g_locationLogger->Log(
					2,
					"[NETCTL] sceNetCtlInetGetResultIpcInt() returns 0x%x, ErrorCode[0x%x]\n",
					ret, errCode);
		}
		break;
	case 2:
		ret = SceNetCtl_300E8877(eventType, &errCode);
		if (g_locationLogger != NULL) {
			g_locationLogger->Log(
				2,
				"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_CONNECT_REQ_FINISHED event received\n");
			if (g_locationLogger != NULL)
				g_locationLogger->Log(
					2,
					"[NETCTL] sceNetCtlInetGetResultIpcInt() returns 0x%x, ErrorCode[0x%x]\n",
					ret, errCode);
		}
		break;
	case 3:
		g_locationLogger->Log(
			2,
			"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_DISCONNECT_REQ_FINISHED event received\n");
		break;
	case 4:
		ret = SceNetCtl_300E8877(eventType, &errCode);
		if (g_locationLogger != NULL) {
			g_locationLogger->Log(
				2,
				"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_SCAN_REQ_FINISHED event received\n");
			if (g_locationLogger != NULL)
				g_locationLogger->Log(
					2,
					"[NETCTL] sceNetCtlInetGetResultIpcInt() returns 0x%x, ErrorCode[0x%x]\n",
					ret, errCode);
		}
		break;
	case 5:
		g_locationLogger->Log(
			2,
			"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_IPOBTAINING event received\n");
		break;
	case 6:
		g_locationLogger->Log(
			2,
			"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_IPOBTAINED event received\n");
		break;
	case 7:
		ret = SceNetCtl_300E8877(eventType, &errCode);
		if (g_locationLogger != NULL) {
			g_locationLogger->Log(
				2,
				"[NETCTL] SCE_NET_CTL_IPCINT_EVENT_TYPE_AUTO_CONNECT_FINISHED event received\n");
			if (g_locationLogger != NULL)
				g_locationLogger->Log(
					2,
					"[NETCTL] sceNetCtlInetGetResultIpcInt() returns 0x%x, ErrorCode[0x%x]\n",
					ret, errCode);
		}
		break;
	default:
		g_locationLogger->Log(2, "[NETCTL] ### UNEXPECTED ### event received\n");
		break;
	}
}
