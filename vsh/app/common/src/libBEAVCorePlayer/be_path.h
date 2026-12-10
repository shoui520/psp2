/*
 * Paths the player opens itself rather than through a network source.
 *
 * The function name is ours: Sony's binary carries none.
 */
#ifndef BE_PATH_H
#define BE_PATH_H

/* Whether path names a local device: ux0:, host0:, app0:, launch: or cache0:. */
bool beIsLocalPath(const char *path);

#endif
