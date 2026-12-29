/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): screen orientation singleton.
 */
#ifndef PANORAMA_SCREEN_ORIENTATION_H
#define PANORAMA_SCREEN_ORIENTATION_H

void CreateScreenOrientation();
void DestroyScreenOrientation();
void StartScreenOrientation();
void StopScreenOrientation();
int GetScreenOrientation();

#endif /* PANORAMA_SCREEN_ORIENTATION_H */
