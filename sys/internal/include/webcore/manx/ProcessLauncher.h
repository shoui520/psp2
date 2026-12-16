#ifndef MANX_PROCESS_LAUNCHER_H
#define MANX_PROCESS_LAUNCHER_H

namespace Manx {

namespace ProcessLauncher {

int launch(const char *path, int *pid, int *pipeHandle);
void terminate(int pid);
void invalidate(int pid);

} // namespace ProcessLauncher

} // namespace Manx

#endif /* MANX_PROCESS_LAUNCHER_H */
