/*
 * ScePanorama (vs0:app/NPXS10095/eboot.bin): 4-slot job queue pool ("ScePanoramaJobQueue%u").
 */
#ifndef PANORAMA_JOB_QUEUE_H
#define PANORAMA_JOB_QUEUE_H

#include <job/job.h>

void PanoramaJobQueueInit(void);
void PanoramaJobQueueTerm(void);
paf::job::JobQueue *PanoramaJobQueueGet(int index);
paf::job::JobQueue *PanoramaJobQueueGetDefault(void);

#endif /* PANORAMA_JOB_QUEUE_H */
