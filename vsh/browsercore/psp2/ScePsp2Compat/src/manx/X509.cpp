#include <manx/X509.h>

#include <string.h>
#include <rtc.h>
#include <openssl/x509.h>
#include <openssl/x509_vfy.h>
#include <openssl/asn1.h>
#include <openssl/objects.h>

namespace Manx {

static int mapX509NameType(X509name::X509NameType type)
{
	switch (type) {
	case X509name::CommonName:
		return NID_commonName;
	case X509name::CountryName:
		return NID_countryName;
	case X509name::LocalityName:
		return NID_localityName;
	case X509name::StateOrProvinceName:
		return NID_stateOrProvinceName;
	case X509name::OrganizationName:
		return NID_organizationName;
	case X509name::OrganizationalUnitName:
		return NID_organizationalUnitName;
	default:
		return -1;
	}
}

X509name::X509name(void *name)
	: m_name(name)
{
}

X509name::~X509name()
{
}

X509name::X509name(const X509name *other)
	: m_name(0)
{
	if (other)
		m_name = other->m_name;
}

char *X509name::oneline(char *buf, unsigned int size)
{
	if (!m_name)
		return 0;
	return X509_NAME_oneline(static_cast<X509_NAME *>(m_name), buf, size);
}

int X509name::getNumOfItems(X509NameType type)
{
	X509_NAME *name = static_cast<X509_NAME *>(m_name);
	int count = 0;
	int nid = mapX509NameType(type);
	if (nid == -1)
		return count;
	int pos = -1;
	while ((pos = X509_NAME_get_index_by_NID(name, nid, pos)) != -1)
		++count;
	return count;
}

int X509name::getItem(X509NameType type, int index, char *buf, unsigned int size)
{
	if (!buf)
		return 0;
	int count = getNumOfItems(type);
	if (count == 0)
		return 0;
	X509_NAME *name = static_cast<X509_NAME *>(m_name);
	int nid = mapX509NameType(type);
	if (nid == -1)
		return 0;
	int pos = -1;
	for (int i = 0; i < count; ++i) {
		pos = X509_NAME_get_index_by_NID(name, nid, pos);
		if (pos == -1)
			break;
		if (index == i) {
			X509_NAME_ENTRY *entry = X509_NAME_get_entry(name, pos);
			ASN1_STRING *data = X509_NAME_ENTRY_get_data(entry);
			strncpy(buf, reinterpret_cast<const char *>(data->data), size);
			return 0;
		}
	}
	return 0;
}

X509cinf::X509cinf(void *cert)
	: m_x509(cert)
	, m_issuer(0)
	, m_subject(0)
{
}

X509cinf::~X509cinf()
{
	delete m_issuer;
	delete m_subject;
	if (m_x509)
		X509_free(static_cast<X509 *>(m_x509));
}

X509cinf::X509cinf(const X509cinf *other)
	: m_x509(0)
	, m_issuer(0)
	, m_subject(0)
{
	if (other)
		m_x509 = X509_dup(static_cast<X509 *>(other->m_x509));
}

long X509cinf::version()
{
	if (!m_x509)
		return -1;
	return X509_get_version(static_cast<X509 *>(m_x509));
}

int X509cinf::serialNumberStr(char **out)
{
	if (!m_x509)
		return -1;
	ASN1_INTEGER *sn = X509_get_serialNumber(static_cast<X509 *>(m_x509));
	int len = sn->length * 2 + 2;
	char *buf = new char[len + 1];
	if (!buf)
		return 0;
	memset(buf, 0, len + 1);
	buf[1] = '0';
	buf[0] = '0';
	for (int i = 0; i < sn->length; ++i) {
		unsigned char b = sn->data[i];
		unsigned int hi = (b >> 4) & 0xf;
		unsigned int lo = b & 0xf;
		buf[i * 2 + 2] = static_cast<char>((hi < 10) ? (hi + '0') : (hi + 'A' - 10));
		buf[i * 2 + 3] = static_cast<char>((lo < 10) ? (lo + '0') : (lo + 'A' - 10));
	}
	*out = buf;
	return len;
}

int X509cinf::serialNumber(char *buf, unsigned int size)
{
	if (!m_x509)
		return -1;
	ASN1_INTEGER *sn = X509_get_serialNumber(static_cast<X509 *>(m_x509));
	if (size >= static_cast<unsigned int>(sn->length))
		size = sn->length;
	buf[0] = 0;
	memcpy(buf + 1, sn->data, size);
	return static_cast<int>(size) + 1;
}

X509name *X509cinf::issuer()
{
	if (!m_issuer) {
		X509_NAME *name = X509_get_issuer_name(static_cast<X509 *>(m_x509));
		m_issuer = new X509name(name);
	}
	return m_issuer;
}

Date createDate(ASN1_TIME *time)
{
	Date date;
	const unsigned char *s = time->data;
	if (time->type == V_ASN1_UTCTIME) {
		int year = (s[0] - '0') * 10 + (s[1] - '0');
		date.year = year + (year < 70 ? 2000 : 1900);
		date.month = (s[2] - '0') * 10 + (s[3] - '0');
		date.day = (s[4] - '0') * 10 + (s[5] - '0');
		date.hour = (s[6] - '0') * 10 + (s[7] - '0');
		date.minute = (s[8] - '0') * 10 + (s[9] - '0');
		date.second = (s[10] - '0') * 10 + (s[11] - '0');
	} else if (time->type == V_ASN1_GENERALIZEDTIME) {
		date.year = (s[0] - '0') * 1000 + (s[1] - '0') * 100 + (s[2] - '0') * 10 + (s[3] - '0');
		date.month = (s[4] - '0') * 10 + (s[5] - '0');
		date.day = (s[6] - '0') * 10 + (s[7] - '0');
		date.hour = (s[8] - '0') * 10 + (s[9] - '0');
		date.minute = (s[10] - '0') * 10 + (s[11] - '0');
		date.second = (s[12] - '0') * 10 + (s[13] - '0');
	}
	return date;
}

Date X509cinf::notBefore()
{
	if (!m_x509)
		return Date();
	ASN1_TIME *t = X509_get_notBefore(static_cast<X509 *>(m_x509));
	if (t)
		return createDate(t);
	return Date();
}

Date X509cinf::notAfter()
{
	if (!m_x509)
		return Date();
	ASN1_TIME *t = X509_get_notAfter(static_cast<X509 *>(m_x509));
	if (t)
		return createDate(t);
	return Date();
}

X509name *X509cinf::subject()
{
	if (!m_subject) {
		X509_NAME *name = X509_get_subject_name(static_cast<X509 *>(m_x509));
		m_subject = new X509name(name);
	}
	return m_subject;
}

uint64_t X509cinf::convertTime64_t(Date *date)
{
	SceDateTime time;
	memset(&time, 0, sizeof(time));
	time.year = static_cast<unsigned short>(date->year);
	time.month = static_cast<unsigned short>(date->month);
	time.day = static_cast<unsigned short>(date->day);
	time.hour = static_cast<unsigned short>(date->hour);
	time.minute = static_cast<unsigned short>(date->minute);
	time.second = static_cast<unsigned short>(date->second);
	SceUInt64 pullTime = 0;
	if (sceRtcGetTime64_t(&time, &pullTime) != 0)
		return 0;
	return pullTime;
}

void X509chain::appendList(X509cinf *cinf)
{
	Node *node = new Node;
	if (!node)
		return;
	node->cinf = cinf;
	node->next = 0;
	if (m_tail) {
		m_tail->next = node;
		m_tail = node;
	} else {
		m_head = node;
		m_tail = node;
	}
}

X509chain::X509chain(void *storeCtx)
	: m_stack(0)
	, m_ownsStack(false)
	, m_head(0)
	, m_tail(0)
	, m_count(0)
{
	STACK_OF(X509) *chain = X509_STORE_CTX_get1_chain(static_cast<X509_STORE_CTX *>(storeCtx));
	if (chain) {
		int n = sk_X509_num(chain);
		for (int i = 0; i < n; ++i) {
			X509 *cert = sk_X509_pop(chain);
			X509cinf *cinf = new X509cinf(cert);
			appendList(cinf);
		}
		m_stack = chain;
		m_ownsStack = true;
		m_count = n;
	}
}

X509chain::~X509chain()
{
	Node *node = m_head;
	if (node) {
		for (int i = 0; i < m_count && node; ++i) {
			Node *cur = node;
			node = node->next;
			delete cur->cinf;
			delete cur;
		}
	}
	if (m_stack && m_ownsStack)
		sk_X509_free(static_cast<STACK_OF(X509) *>(m_stack));
}

X509chain::X509chain(const X509chain *other)
	: m_stack(0)
	, m_ownsStack(false)
	, m_head(0)
	, m_tail(0)
	, m_count(0)
{
	if (other) {
		m_stack = other->m_stack;
		m_count = other->m_count;
		Node *node = other->m_head;
		if (node) {
			for (int i = 0; i < m_count && node; ++i) {
				Node *cur = node;
				node = node->next;
				if (cur->cinf) {
					X509cinf *copy = new X509cinf(cur->cinf);
					appendList(copy);
				}
			}
		}
	}
}

int X509chain::numOfChain()
{
	return m_count;
}

X509cinf *X509chain::getAt(int index)
{
	Node *node = m_head;
	if (!node)
		return 0;
	for (int i = 0; i < index; ++i)
		node = node->next;
	return node->cinf;
}

} // namespace Manx
