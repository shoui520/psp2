#include <stddef.h>
#include <stdint.h>

extern "C" {
extern void *malloc(size_t size);
extern void free(void *ptr);
extern void abort(void);
extern size_t strlen(const char *s);
extern void *memcpy(void *dst, const void *src, size_t n);
}

const char *_PJP_CPP_Copyright = "Copyright (c) 1992-2010 by P.J. Plauger. ALL RIGHTS RESERVED.";

namespace std {

struct nothrow_t {};
const nothrow_t nothrow = nothrow_t();

typedef void (*new_handler)();
static new_handler sNewHandler = 0;

new_handler set_new_handler(new_handler handler) throw()
{
	new_handler prev = sNewHandler;
	sNewHandler = handler;
	return prev;
}

new_handler _get_new_handler() throw()
{
	return sNewHandler;
}

class exception {
public:
	exception() throw();
	exception(const char *msg) throw();
	exception(const exception &other) throw();
	exception &operator=(const exception &other) throw();
	virtual ~exception() throw();
	virtual const char *what() const throw();
	void _Raise() const;

protected:
	virtual void _Doraise() const;

private:
	const char *messagePtr;
	bool ownsMessage;
};

typedef void (*_Prhand)(const exception &);
_Prhand _Raise_handler = 0;

void _Throw(const exception &ex)
{
	if (_Raise_handler)
		_Raise_handler(ex);
	ex._Raise();
}

exception::exception() throw()
	: messagePtr(""), ownsMessage(false)
{
}

exception::exception(const char *msg) throw()
	: messagePtr(msg ? msg : ""), ownsMessage(false)
{
}

exception::exception(const exception &other) throw()
	: messagePtr(other.messagePtr), ownsMessage(false)
{
}

exception &exception::operator=(const exception &other) throw()
{
	if (this != &other) {
		messagePtr = other.messagePtr;
		ownsMessage = false;
	}
	return *this;
}

exception::~exception() throw()
{
}

const char *exception::what() const throw()
{
	return messagePtr ? messagePtr : "";
}

void exception::_Raise() const
{
	if (_Raise_handler)
		_Raise_handler(*this);
	_Doraise();
	abort();
}

void exception::_Doraise() const
{
	throw *this;
}

class bad_alloc : public exception {
public:
	bad_alloc() throw() : exception("bad allocation") {}
	virtual ~bad_alloc() throw();
protected:
	virtual void _Doraise() const;
};

bad_alloc::~bad_alloc() throw() {}
void bad_alloc::_Doraise() const { throw *this; }

class bad_cast : public exception {
public:
	bad_cast() throw() : exception("bad cast") {}
	virtual ~bad_cast() throw();
protected:
	virtual void _Doraise() const;
};

bad_cast::~bad_cast() throw() {}
void bad_cast::_Doraise() const { throw *this; }

class bad_typeid : public exception {
public:
	bad_typeid() throw() : exception("bad typeid") {}
	virtual ~bad_typeid() throw();
protected:
	virtual void _Doraise() const;
};

bad_typeid::~bad_typeid() throw() {}
void bad_typeid::_Doraise() const { throw *this; }

class logic_error : public exception {
public:
	explicit logic_error(const char *msg) : exception(msg) {}
	virtual ~logic_error() throw();
protected:
	virtual void _Doraise() const;
};

logic_error::~logic_error() throw() {}
void logic_error::_Doraise() const { throw *this; }

class domain_error : public logic_error {
public:
	explicit domain_error(const char *msg) : logic_error(msg) {}
	virtual ~domain_error() throw();
protected:
	virtual void _Doraise() const;
};

domain_error::~domain_error() throw() {}
void domain_error::_Doraise() const { throw *this; }

class invalid_argument : public logic_error {
public:
	explicit invalid_argument(const char *msg) : logic_error(msg) {}
	virtual ~invalid_argument() throw();
protected:
	virtual void _Doraise() const;
};

invalid_argument::~invalid_argument() throw() {}
void invalid_argument::_Doraise() const { throw *this; }

class length_error : public logic_error {
public:
	explicit length_error(const char *msg) : logic_error(msg) {}
	virtual ~length_error() throw();
protected:
	virtual void _Doraise() const;
};

length_error::~length_error() throw() {}
void length_error::_Doraise() const { throw *this; }

class out_of_range : public logic_error {
public:
	explicit out_of_range(const char *msg) : logic_error(msg) {}
	virtual ~out_of_range() throw();
protected:
	virtual void _Doraise() const;
};

out_of_range::~out_of_range() throw() {}
void out_of_range::_Doraise() const { throw *this; }

class runtime_error : public exception {
public:
	explicit runtime_error(const char *msg) : exception(msg) {}
	virtual ~runtime_error() throw();
protected:
	virtual void _Doraise() const;
};

runtime_error::~runtime_error() throw() {}
void runtime_error::_Doraise() const { throw *this; }

class range_error : public runtime_error {
public:
	explicit range_error(const char *msg) : runtime_error(msg) {}
	virtual ~range_error() throw();
protected:
	virtual void _Doraise() const;
};

range_error::~range_error() throw() {}
void range_error::_Doraise() const { throw *this; }

class overflow_error : public runtime_error {
public:
	explicit overflow_error(const char *msg) : runtime_error(msg) {}
	virtual ~overflow_error() throw();
protected:
	virtual void _Doraise() const;
};

overflow_error::~overflow_error() throw() {}
void overflow_error::_Doraise() const { throw *this; }

class underflow_error : public runtime_error {
public:
	explicit underflow_error(const char *msg) : runtime_error(msg) {}
	virtual ~underflow_error() throw();
protected:
	virtual void _Doraise() const;
};

underflow_error::~underflow_error() throw() {}
void underflow_error::_Doraise() const { throw *this; }

class _String_base {
public:
	void _Xlen() const;
	void _Xran() const;
};

void _String_base::_Xlen() const
{
	throw length_error("string too long");
}

void _String_base::_Xran() const
{
	throw out_of_range("invalid string position");
}

} /* namespace std */

void *operator new(size_t size) throw(std::bad_alloc)
{
	if (size == 0)
		size = 1;
	for (;;) {
		void *ptr = malloc(size);
		if (ptr)
			return ptr;
		std::new_handler handler = std::_get_new_handler();
		if (handler)
			handler();
		else
			throw std::bad_alloc();
	}
}

void *operator new(size_t size, const std::nothrow_t &) throw()
{
	if (size == 0)
		size = 1;
	return malloc(size);
}

void *operator new[](size_t size) throw(std::bad_alloc)
{
	return operator new(size);
}

void *operator new[](size_t size, const std::nothrow_t &nt) throw()
{
	return operator new(size, nt);
}

void operator delete(void *ptr) throw()
{
	free(ptr);
}

void operator delete(void *ptr, const std::nothrow_t &) throw()
{
	free(ptr);
}

void operator delete[](void *ptr) throw()
{
	free(ptr);
}

void operator delete[](void *ptr, const std::nothrow_t &) throw()
{
	free(ptr);
}
