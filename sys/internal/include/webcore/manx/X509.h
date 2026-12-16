#ifndef MANX_X509_H
#define MANX_X509_H

#include <stddef.h>
#include <stdint.h>
#include <manx/Date.h>

namespace Manx {

class X509name {
public:
	enum X509NameType {
		CommonName = 1,
		CountryName = 2,
		LocalityName = 3,
		StateOrProvinceName = 4,
		OrganizationName = 5,
		OrganizationalUnitName = 6,
	};

	explicit X509name(void *name);
	explicit X509name(const X509name *other);
	~X509name();

	char *oneline(char *buf, unsigned int size);
	int getNumOfItems(X509NameType type);
	int getItem(X509NameType type, int index, char *buf, unsigned int size);

private:
	void *m_name;
};

class X509cinf {
public:
	explicit X509cinf(void *cert);
	explicit X509cinf(const X509cinf *other);
	~X509cinf();

	long version();
	int serialNumberStr(char **out);
	int serialNumber(char *buf, unsigned int size);
	X509name *issuer();
	Date notBefore();
	Date notAfter();
	X509name *subject();
	static uint64_t convertTime64_t(Date *date);

private:
	void *m_x509;
	X509name *m_issuer;
	X509name *m_subject;
};

class X509chain {
public:
	struct Node {
		X509cinf *cinf;
		Node *next;
	};

	explicit X509chain(void *storeCtx);
	explicit X509chain(const X509chain *other);
	~X509chain();

	void appendList(X509cinf *cinf);
	int numOfChain();
	X509cinf *getAt(int index);

private:
	void *m_stack;
	bool m_ownsStack;
	Node *m_head;
	Node *m_tail;
	int m_count;
};

} // namespace Manx

#endif /* MANX_X509_H */
