/*
 * Sony Vita mutex lock guard exported by SceLibical (vs0:vsh/common/libical.suprx)
 * over a static paf::thread::Mutex("SceIcalMutex", 0).
 */
namespace paf {
namespace thread {
class Mutex {
public:
	Mutex(const char *name, int option);
	~Mutex();
	void Lock();
	void Unlock();
private:
	unsigned char opaque[0x20];
};
}
}

static paf::thread::Mutex g_icalMutex("SceIcalMutex", 0);

class SceIcalMutexLock {
public:
	SceIcalMutexLock();
	virtual ~SceIcalMutexLock();
};

SceIcalMutexLock::SceIcalMutexLock()
{
	g_icalMutex.Lock();
}

SceIcalMutexLock::~SceIcalMutexLock()
{
	g_icalMutex.Unlock();
}
