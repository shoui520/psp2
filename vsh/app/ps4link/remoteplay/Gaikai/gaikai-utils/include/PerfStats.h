#ifndef GAIKAI_UTILS_PERF_STATS_H
#define GAIKAI_UTILS_PERF_STATS_H

#include <stdint.h>
#include <string>
#include <vector>

struct cJSON;

class SystemInfoInterface {
public:
	virtual ~SystemInfoInterface() {}
	virtual void queryOsName() {}
	virtual void queryOsVersion() {}
	virtual void queryOsArch() {}
	virtual void querySystemRam() {}
	virtual void queryCpuName() {}
	virtual void queryCpuLogicalCores() {}
	virtual void queryCpuSpeed() {}
	virtual void queryCpuScore() {}
	virtual void queryGpuName() {}
	virtual void queryGpuDedicatedRam() {}
	virtual void queryGpuTotalRam() {}
	virtual void getCpuUsage(double *samples) = 0;
	virtual void getMemUsage(double *samples) = 0;

	void sampleUsage();
	void toJson(cJSON *obj) const;

	bool m_initialized;
	bool m_hasCpuInfo;
	bool m_is64BitOs;
	std::string m_osName;
	std::string m_osVersion;
	uint32_t m_cpuPhysicalCores;
	uint32_t m_cpuLogicalCores;
	double m_cpuBaseSpeed;
	double m_cpuReportedSpeed;
	std::string m_cpuName;
	uint32_t m_gpuDedicatedRam;
	uint32_t m_gpuSharedRam;
	uint32_t m_gpuTotalRam;
	std::string m_gpuName;
	uint32_t m_systemRam;
	uint32_t m_reservedStats[11];
	double m_cpuScore;
	double m_gpuScore;
};

class PerfStats {
public:
	PerfStats(unsigned int reserveCount);

	void reserve(unsigned int count);
	void reset();
	void recordSample(SystemInfoInterface *info);
	void compute();

	std::vector<double> m_samples0;
	std::vector<double> m_samples1;
	std::vector<double> m_samples2;
	std::vector<double> m_samples3;
	double m_min0;
	double m_max0;
	double m_avg0;
	double m_min1;
	double m_max1;
	double m_avg1;
	double m_min2;
	double m_max2;
	double m_avg2;
	double m_min3;
	double m_max3;
	double m_avg3;
};

std::string gk_getDeviceId();

#endif
