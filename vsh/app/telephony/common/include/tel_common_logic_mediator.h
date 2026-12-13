/*
 * tel_common_logic_mediator.h: TelCommonLogicMediator, which runs the telephony
 * checks of the registration GUI. It observes TelCommonLogicAction's jobs and the
 * shell service, moves their events to the main thread and turns them into
 * transitions of TelCommonLogicStateMachineSm.
 */
#ifndef TEL_COMMON_LOGIC_MEDIATOR_H
#define TEL_COMMON_LOGIC_MEDIATOR_H

#include <job/job.h>
#include "tel_common.h"
#include "tel_main_thread_dispatcher.h"

namespace telephony {
namespace gui {
namespace common {

class TelCommonLogicAction;
class TelCommonLogicStateMachineContext;

class TelCommonLogicMediator : public TelObserver, public TelMainThreadDispatcher {
public:
	enum {
		ERROR_NOT_INITIALIZED = -2136014847,	/* 0x80AF0001 */
		ERROR_NO_MEMORY = -2136014814		/* 0x80AF0022 */
	};

	TelCommonLogicMediator();
	virtual ~TelCommonLogicMediator();

	TelephonyResult Initialize(paf::job::JobQueue *jobQueue);
	TelephonyResult Finalize();
	TelephonyResult AddObserver(TelObserver *observer);
	TelephonyResult RemoveObserver(TelObserver *observer);

	/* the checks the GUI starts */
	TelephonyResult Abort();
	TelephonyResult RunBillingPlanCheck();
	TelephonyResult RunNetworkRegistrationCheck();

	virtual void OnNotify(const TelEventInfo &event);

protected:
	virtual void OnMainThreadEvent(const TelEventInfo *event);

private:
	__attribute__((noinline)) void OnEventGeneralStatusUpdated(const TelEventInfo *event);
	void OnEventCheckSupportedSimFinished(const TelEventInfo *event);
	void OnEventGetNetRegistrationInfoJobFinished(const TelEventInfo *event);
	void OnEventGetControlKeyStateFinished(const TelEventInfo *event);
	void OnEventCheckPinStatusJobFinished(const TelEventInfo *event);
	void OnEventCheckSimConditionFinished(const TelEventInfo *event);
	void OnEventGetWwanFinished(const TelEventInfo *event);
	void OnEventGetFlightModeFinished(const TelEventInfo *event);
	void OnEventGetAntennaLevelFinished(const TelEventInfo *event);
	void OnEventGetApnInfoListFinished(const TelEventInfo *event);
	__attribute__((noinline)) void OnEventGetGeneralStatusJobFinished(const TelEventInfo *event);
	void OnEventGetProfilesFinished(const TelEventInfo *event);

	TelCommonLogicAction *m_action;
	TelCommonLogicStateMachineContext *m_fsm;
};

} /* namespace common */
} /* namespace gui */
} /* namespace telephony */

#endif /* TEL_COMMON_LOGIC_MEDIATOR_H */
