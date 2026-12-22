#include "process_undertaker.h"

namespace msgmw {

ProcessUndertaker::ProcessUndertaker(Function function, int arg, void *data)
	: paf::thread::Thread(0x10000100, 0x8000, "SceMsgMwProcessUndertaker", NULL),
	  m_function(function), m_arg(arg), m_data(data), m_result(0)
{
}

int ProcessUndertaker::GetResult()
{
	Join();
	return m_result;
}

ProcessUndertaker::~ProcessUndertaker()
{
	Join();
}

void ProcessUndertaker::EntryFunction()
{
	m_result = m_function(m_arg, m_data);
}

}
