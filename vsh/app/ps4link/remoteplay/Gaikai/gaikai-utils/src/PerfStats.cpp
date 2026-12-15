#include "PerfStats.h"
#include "JsonUtil.h"

#include <algorithm>
#include <cJSON.h>
#include <string.h>

void SystemInfoInterface::sampleUsage()
{
	double vals[4];
	memset(vals, 0, sizeof(vals));
	getMemUsage(vals);
	getCpuUsage(vals);
}

void SystemInfoInterface::toJson(cJSON *obj) const
{
	if (!obj)
		return;
	cJSON_AddItemToObject(obj, "OS", cJSON_CreateString(m_osName.c_str()));
	cJSON_AddItemToObject(obj, "OS Version", cJSON_CreateString(m_osVersion.c_str()));
	gk_cJSON_AddBoolToObject(obj, "64-bit OS", m_is64BitOs);
	cJSON_AddItemToObject(obj, "System RAM", cJSON_CreateNumber((double)m_systemRam));
	cJSON_AddItemToObject(obj, "CPU", cJSON_CreateString(m_cpuName.c_str()));
	cJSON_AddItemToObject(obj, "CPU Logical Cores", cJSON_CreateNumber((double)m_cpuLogicalCores));
	cJSON_AddItemToObject(obj, "CPU Reported Speed", cJSON_CreateNumber((double)m_cpuReportedSpeed));
	cJSON_AddItemToObject(obj, "CPU Score", cJSON_CreateNumber((double)m_cpuScore));
	cJSON_AddItemToObject(obj, "GPU", cJSON_CreateString(m_gpuName.c_str()));
	cJSON_AddItemToObject(obj, "GPU Dedicated RAM", cJSON_CreateNumber((double)m_gpuDedicatedRam));
	cJSON_AddItemToObject(obj, "GPU Total RAM", cJSON_CreateNumber((double)m_gpuTotalRam));
	cJSON_AddItemToObject(obj, "GPU Score", cJSON_CreateNumber((double)m_gpuScore));
}

void PerfStats::reserve(unsigned int count)
{
	m_samples0.reserve(count);
	m_samples1.reserve(count);
	m_samples2.reserve(count);
	m_samples3.reserve(count);
}

PerfStats::PerfStats(unsigned int reserveCount)
	: m_min0(0.0)
	, m_max0(0.0)
	, m_avg0(0.0)
	, m_min1(0.0)
	, m_max1(0.0)
	, m_avg1(0.0)
	, m_min2(0.0)
	, m_max2(0.0)
	, m_avg2(0.0)
	, m_min3(0.0)
	, m_max3(0.0)
	, m_avg3(0.0)
{
	if (reserveCount != 0) {
		reserve(reserveCount);
	}
}

void PerfStats::reset()
{
	m_samples0.clear();
	m_samples1.clear();
	m_samples2.clear();
	m_samples3.clear();
	m_min0 = 0.0;
	m_max0 = 0.0;
	m_avg0 = 0.0;
	m_min1 = 0.0;
	m_max1 = 0.0;
	m_avg1 = 0.0;
	m_min2 = 0.0;
	m_max2 = 0.0;
	m_avg2 = 0.0;
	m_min3 = 0.0;
	m_max3 = 0.0;
	m_avg3 = 0.0;
}

void PerfStats::recordSample(SystemInfoInterface *info)
{
	double vals[4] = { 0.0, 0.0, 0.0, 0.0 };
	info->getMemUsage(vals);
	info->getCpuUsage(vals);
	double cpuSys = vals[0];
	double cpuProc = vals[1];
	double memSys = vals[2];
	double memProc = vals[3];
	m_samples2.push_back(memSys);
	m_samples3.push_back(memProc);
	m_samples0.push_back(cpuSys);
	m_samples1.push_back(cpuProc);
}

void PerfStats::compute()
{
	if (!m_samples2.empty()) {
		std::sort(m_samples2.begin(), m_samples2.end());
		m_min2 = m_samples2.front();
		m_max2 = m_samples2.back();
		for (std::vector<double>::iterator it = m_samples2.begin(); it != m_samples2.end(); ++it) {
			m_avg2 += *it;
		}
		m_avg2 /= (double)m_samples2.size();
	}
	if (!m_samples3.empty()) {
		std::sort(m_samples3.begin(), m_samples3.end());
		m_min3 = m_samples3.front();
		m_max3 = m_samples3.back();
		for (std::vector<double>::iterator it = m_samples3.begin(); it != m_samples3.end(); ++it) {
			m_avg3 += *it;
		}
		m_avg3 /= (double)m_samples3.size();
	}
	if (!m_samples0.empty()) {
		std::sort(m_samples0.begin(), m_samples0.end());
		m_min0 = m_samples0.front();
		m_max0 = m_samples0.back();
		for (std::vector<double>::iterator it = m_samples0.begin(); it != m_samples0.end(); ++it) {
			m_avg0 += *it;
		}
		m_avg0 /= (double)m_samples0.size();
	}
	if (!m_samples1.empty()) {
		std::sort(m_samples1.begin(), m_samples1.end());
		m_min1 = m_samples1.front();
		m_max1 = m_samples1.back();
		for (std::vector<double>::iterator it = m_samples1.begin(); it != m_samples1.end(); ++it) {
			m_avg1 += *it;
		}
		m_avg1 /= (double)m_samples1.size();
	}
}
