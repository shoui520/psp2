/*
 * The application's job queues.
 */
#ifndef KIDS_APP_JOB_QUEUE_H
#define KIDS_APP_JOB_QUEUE_H

#include <job/job.h>

/* nothing to choose about the queues (name ours) */
class KidsAppJobQueueOption {
};

void KidsAppJobQueueInitialize(const KidsAppJobQueueOption &option);
void KidsAppJobQueueTerminate();
/* the queue the application's jobs go to, once the queues are there */
paf::job::JobQueue *KidsAppJobQueueGetDefault();

#endif
