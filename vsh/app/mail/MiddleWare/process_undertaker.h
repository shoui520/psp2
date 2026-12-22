/* A thread that runs one function and keeps its result. */
#ifndef MAIL_MIDDLEWARE_PROCESS_UNDERTAKER_H
#define MAIL_MIDDLEWARE_PROCESS_UNDERTAKER_H

#include <thread/thread.h>

namespace msgmw {

class ProcessUndertaker : public paf::thread::Thread {
public:
	typedef int (*Function)(int arg, void *data);

	ProcessUndertaker(Function function, int arg, void *data);
	virtual ~ProcessUndertaker();

	int GetResult();

	virtual void EntryFunction();

	Function m_function;	/* +0x0C */
	int m_arg;		/* +0x10 */
	void *m_data;		/* +0x14 */
	int m_result;		/* +0x18 */
};

}

#endif
