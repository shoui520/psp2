#include "wp_bpm_archive.h"
#include "wp_bpm_path.h"

#include <math.h>
#include <string.h>

static const size_t kPrimeBucketCounts[28] = {
	5, 11, 17, 29,
	37, 53, 67, 79,
	97, 131, 193, 257,
	389, 521, 769, 1031,
	1543, 2053, 3079, 6151,
	12289, 24593, 49157, 98317,
	196613, 393241, 786433, 1572869
};

static inline size_t bpmNextPrimeBucketCount(size_t n)
{
	const size_t *first = kPrimeBucketCounts;
	ptrdiff_t count = 28;
	do {
		ptrdiff_t step = count / 2;
		if (first[step] >= n) {
			count = step;
		} else {
			first += step + 1;
			count -= step + 1;
		}
	} while (count > 0);
	if (first == kPrimeBucketCounts + 28)
		--first;
	return *first;
}

inline BpmAliasMap::BpmAliasMap()
	: m_size(0)
	, m_maxLoadFactor(1.0f)
	, m_buckets(0)
{
	size_t bucketCount = bpmNextPrimeBucketCount(50);
	m_bucketCount = bucketCount;
	m_beginBucket = 0;
	m_tail = 0;
	BpmAliasNode **buckets = static_cast<BpmAliasNode **>(::operator new(sizeof(BpmAliasNode *) * (bucketCount + 1)));
	for (BpmAliasNode **it = buckets; it != buckets + bucketCount + 1; ++it)
		::new (it) BpmAliasNode *();
	BpmAliasNode **endBucket = &buckets[bucketCount];
	m_beginBucket = endBucket;
	*endBucket = reinterpret_cast<BpmAliasNode *>(endBucket);
	m_buckets = buckets;
	double maxLoad = ceil(static_cast<double>(m_maxLoadFactor) * static_cast<double>(bucketCount));
	if (maxLoad >= 4294967295.0)
		m_maxLoad = 0xFFFFFFFFu;
	else
		m_maxLoad = static_cast<size_t>(maxLoad);
}

inline BpmAliasMap::~BpmAliasMap()
{
	if (m_buckets != 0) {
		BpmAliasNode **endBucket = m_buckets + m_bucketCount;
		BpmAliasNode **cur = m_beginBucket;
		while (cur != endBucket) {
			BpmAliasNode *node = *cur;
			*cur = 0;
			while (node != 0) {
				BpmAliasNode *next = node->m_next;
				node->m_value.~pair();
				::operator delete(node);
				node = next;
			}
			++cur;
		}
		::operator delete(m_buckets);
	}
}

BpmLocale::BpmLocale()
	: m_str0("")
	, m_str1("")
	, m_suffix("")
	, m_initialized(false)
{
	m_aliasMap = new BpmAliasMap();
}

BpmLocale::~BpmLocale()
{
	delete m_aliasMap;
	m_aliasMap = 0;
}

int BpmLocale::applySuffix(char *out, const char *path) const
{
	if (m_suffix.empty()) {
		bpmCopyPath(out, path, 256);
		return 0;
	}

	const char *dot = strrchr(path, '.');
	if (dot == 0) {
		bpmCopyPath(out, path, 256);
		bpmAppendPath(out, m_suffix.c_str(), 256);
	} else {
		ptrdiff_t stemLen = dot - path;
		if (stemLen >= 256)
			stemLen = 255;
		strncpy(out, path, static_cast<size_t>(stemLen));
		out[stemLen] = '\0';
		bpmAppendPath(out, m_suffix.c_str(), 256);
		bpmAppendPath(out, dot, 256);
	}
	return 1;
}
