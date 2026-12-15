#ifndef GAIKAI_UTILS_PERF_STATS_H
#define GAIKAI_UTILS_PERF_STATS_H

#include <string>
#include <vector>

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
