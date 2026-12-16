#include "wps_spi.h"

#include <list>
#include <memory>

namespace std {
template <>
inline __attribute__((always_inline))
auto_ptr<WPS::SPI::SharedPtr<WPS::SPI::Mutex> >::auto_ptr(
	WPS::SPI::SharedPtr<WPS::SPI::Mutex> *p) _THROW0()
	: _Myptr(p)
{
}
} /* namespace std */

namespace WPS {
namespace SPI {

static std::auto_ptr<SharedPtr<Mutex> > s_callbackMutex;
static CallbackTarget *s_callbackTable[32];
static uint32_t s_nextCallbackHandle = 1;
static std::list<CallbackTarget *> *s_deleteQueue = NULL;

/* 0x81037abc */
__attribute__((noinline)) static SharedPtr<Mutex> *createGlobalMutex()
{
	return new SharedPtr<Mutex>(Mutex::newInstance());
}

/* 0x8103f074 */
SharedPtr<Mutex> *CallbackTarget::getGlobalMutex()
{
	if (s_callbackMutex.get() == NULL)
		s_callbackMutex.reset(createGlobalMutex());
	return s_callbackMutex.get();
}

/* 0x8103666c */
CallbackTarget::CallbackTarget()
	: _handle(0)
	, _refCount(1)
	, _mutex(*getGlobalMutex())
{
}

/* 0x81011e44, 0x81011e8c, 0x81011ea0 */
CallbackTarget::~CallbackTarget()
{
	Mutex *mtx = _mutex.get();
	mtx->lock();
	if (_handle != 0)
		s_callbackTable[_handle & 0x1F] = NULL;
	mtx->unlock();
}

/* 0x81011ea8 */
void CallbackTarget::addRef()
{
	if (this != NULL) {
		Mutex *mtx = getGlobalMutex()->get();
		mtx->lock();
		++_refCount;
		mtx->unlock();
	}
}

/* 0x81011ed6 */
uint32_t CallbackTarget::registerCallback()
{
	MutexLock lock(_mutex.get());
	if (_handle == 0) {
		unsigned int idx = 0;
		for (unsigned int i = 0; i <= 32; ++i) {
			uint32_t cur = s_nextCallbackHandle;
			_handle = cur;
			s_nextCallbackHandle = cur + 1;
			if (cur == 0xFFFFFFFFu) {
				s_nextCallbackHandle = 1;
				cur = _handle;
			}
			idx = cur & 0x1F;
			if (s_callbackTable[idx] == NULL)
				break;
		}
		s_callbackTable[idx] = this;
	}
	addRef();
	return _handle;
}

/* 0x81011f5c */
void CallbackTarget::unregisterCallback(bool keepHandle)
{
	Mutex *mtx = _mutex.get();
	mtx->lock();
	if (!keepHandle && _handle != 0) {
		s_callbackTable[_handle & 0x1F] = NULL;
		_handle = 0;
	}
	mtx->unlock();
}

/* 0x81011f98 */
void CallbackTarget::init()
{
	if (s_deleteQueue == NULL)
		s_deleteQueue = new std::list<CallbackTarget *>();
}

/* 0x81011fd0 */
void CallbackTarget::term()
{
	if (s_deleteQueue != NULL) {
		while (!s_deleteQueue->empty()) {
			CallbackTarget *obj = s_deleteQueue->front();
			s_deleteQueue->pop_front();
			delete obj;
		}
		delete s_deleteQueue;
		s_deleteQueue = NULL;
	}
}

/* 0x8101200e */
void CallbackTarget::release()
{
	CallbackTarget *self = this;
	MutexLock lock(getGlobalMutex()->get());
	while (s_deleteQueue != NULL && !s_deleteQueue->empty()) {
		CallbackTarget *obj = s_deleteQueue->front();
		s_deleteQueue->pop_front();
		getGlobalMutex()->get()->unlock();
		delete obj;
		getGlobalMutex()->get()->lock();
	}
	if (self != NULL && s_deleteQueue != NULL) {
		if (--self->_refCount == 0)
			s_deleteQueue->push_back(self);
	}
}

/* 0x810120c8 */
CallbackTarget *CallbackTarget::lookup(uint32_t handle)
{
	Mutex *mtx = getGlobalMutex()->get();
	mtx->lock();
	CallbackTarget *target = s_callbackTable[handle & 0x1F];
	if (target != NULL && target->_handle == handle) {
		mtx->unlock();
		return target;
	}
	mtx->unlock();
	return NULL;
}

} /* namespace SPI */
} /* namespace WPS */
