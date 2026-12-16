#ifndef MANX_SYSTEM_H
#define MANX_SYSTEM_H

namespace Manx {

namespace System {

const char *osName();
int defaultThreadPriority();
void setDefaultThreadPriority(int priority);

} // namespace System

} // namespace Manx

#endif /* MANX_SYSTEM_H */
