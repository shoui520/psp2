#include "avplayer_internal.h"

static void avControllerThreadEntry(void *context)
{
	((AvStateMachine *)context)->controllerThread();
}

/* AvStateMachine implementation */
int32_t AvStateMachine::init(void *player, SceAvPlayerMemAllocator *alloc, int32_t priority, int32_t dbgLevel, AvController *ctrl, AvFlowMgrCallback cb)
{
	SceKernelLwMutexOptParam opt;
	sceClibMemset(&opt, 0, sizeof(opt));
	opt.size = sizeof(opt);
	if (sceKernelCreateLwMutex(&stateMutex, "StateMachine Critical ", 0, 0, &opt) < 0)
		return -1;

	avAtomicStore8(&currentState, AV_STATE_INIT);
	debugLevel = dbgLevel;
	memAlloc = alloc;
	basePriority = (priority != 0) ? priority : 140;
	controller = ctrl;
	flowCallback = cb;
	playerInstance = player;
	return 0;
}

int32_t AvStateMachine::start()
{
	avAtomicStore32(&stopFlag, 0);
	SceUID tid = sceKernelCreateThread("avPlayer Controller",
	                                   (SceKernelThreadEntry)avThreadTrampoline,
	                                   basePriority + 9,
	                                   0x4000u,
	                                   0,
	                                   0,
	                                   NULL);
	if (tid >= 0) {
		threadId = tid;
		AvThreadStartArg startArg;
		startArg.entry = avControllerThreadEntry;
		startArg.context = this;
		sceKernelStartThread(tid, sizeof(startArg), &startArg);
	}
	return 0;
}

int32_t AvStateMachine::stop()
{
	if (stopFlag == 1)
		return 0;

	avAtomicStore32(&stopFlag, 1);
	avLogDebug(debugLevel, "Stop", 68, "AvController stopped");
	if (sceKernelLockLwMutex(&eventMutex, 1, NULL) < 0) {
		avLogError(debugLevel, "Stop", 71, "Failed to enter Critical section for Events");
		return -1;
	}

	ackEventQueue.clear();
	userEventQueue.clear();

	if (sceKernelUnlockLwMutex(&eventMutex, 1) < 0) {
		avLogError(debugLevel, "Stop", 80, "Failed to Exit Critical section for Events");
		return -2;
	}
	resetClock();
	return 0;
}

int32_t AvStateMachine::shutdown()
{
	avLogDebug(debugLevel, "Shutdown", 92, "Shuting down AvController");
	stop();
	ackEventQueue.clear();
	userEventQueue.clear();

	SceUID tid = threadId;
	if (tid < 0 ||
	    sceKernelWaitThreadEnd(threadId, NULL, NULL) < 0 ||
	    sceKernelDeleteThread(tid) < 0) {
		avLogError(debugLevel, "Shutdown", 99, "Failed to exit AvController thread ");
	}

	avAtomicStore8(&currentState, AV_STATE_UNINIT);
	sceKernelDeleteLwMutex(&stateMutex);
	return 0;
}

int32_t AvStateMachine::isStateTransitionValid(int8_t nextState)
{
	switch (nextState) {
	case AV_STATE_PLAY: {
		int8_t cur = (int8_t)currentState;
		if (cur == AV_STATE_EOF || cur == AV_STATE_STOP || cur == AV_STATE_EOF_PAUSE || cur == AV_STATE_ERROR) {
			avLogWarn(debugLevel, "IsStateTransitionValid", 522,
			          "Cannot change state from %d to SCE_MVPCORE_STATE_PLAY", cur);
			return 0;
		}
		return 1;
	}
	case AV_STATE_PAUSE: {
		int8_t cur = (int8_t)currentState;
		if (cur == AV_STATE_EOF || cur == AV_STATE_STOP || cur == AV_STATE_EOF_PAUSE ||
		    cur == AV_STATE_TRANSITION || cur == AV_STATE_ERROR) {
			avLogWarn(debugLevel, "IsStateTransitionValid", 515,
			          "Cannot change state from %d to SCE_MVPCORE_STATE_PAUSE", cur);
			return 0;
		}
		return 1;
	}
	case AV_STATE_JUMP: {
		int8_t cur = (int8_t)currentState;
		if (cur == AV_STATE_EOF || cur == AV_STATE_STOP || cur == AV_STATE_EOF_PAUSE ||
		    cur == AV_STATE_TRANSITION || cur == AV_STATE_ERROR) {
			avLogWarn(debugLevel, "IsStateTransitionValid", 540,
			          "Cannot change state from %d to SCE_MVPCORE_STATE_JUMP", cur);
			return 0;
		}
		return (cur == AV_STATE_TRICKMODE) ? 0 : 1;
	}
	case AV_STATE_TRICKMODE: {
		int8_t cur = (int8_t)currentState;
		if (cur == AV_STATE_EOF || cur == AV_STATE_STOP || cur == AV_STATE_EOF_PAUSE ||
		    cur == AV_STATE_TRANSITION || cur == AV_STATE_ERROR) {
			avLogWarn(debugLevel, "IsStateTransitionValid", 530,
			          "Cannot change state from %d to SCE_MVPCORE_STATE_TRICKMODE", cur);
			return 0;
		}
		return (cur == AV_STATE_JUMP) ? 0 : 1;
	}
	case AV_STATE_BUFFERING: {
		int8_t cur = (int8_t)currentState;
		if (cur == AV_STATE_EOF || cur == AV_STATE_EOF_PAUSE || cur == AV_STATE_STOP ||
		    cur == AV_STATE_TRANSITION || cur == AV_STATE_ERROR || cur == AV_STATE_PAUSE) {
			avLogWarn(debugLevel, "IsStateTransitionValid", 550,
			          "Cannot change state from %d to SCE_MVPCORE_STATE_BUFFERING", cur);
			return 0;
		}
		return 1;
	}
	default:
		return 1;
	}
}

int32_t AvStateMachine::setState(int8_t nextState)
{
	sceKernelLockLwMutex(&stateMutex, 1, NULL);
	int32_t valid = isStateTransitionValid(nextState);
	if (valid == 1) {
		avAtomicStore8(&previousState, currentState);
		avAtomicStore8(&currentState, (uint8_t)nextState);
		avLogDebug(debugLevel, "SetState", 488, "State changed to : %d ", (int8_t)currentState);
	}
	sceKernelUnlockLwMutex(&stateMutex, 1);
	return (valid == 1) ? 0 : -1;
}

volatile uint8_t *AvStateMachine::getStatePtr()
{
	return &currentState;
}

int8_t AvStateMachine::getPreviousState()
{
	return (int8_t)previousState;
}

int32_t AvStateMachine::postUserEvent(int32_t eventType, int64_t payload)
{
	int8_t cur = (int8_t)currentState;
	if (cur == AV_STATE_STOP || cur == AV_STATE_EOF || cur == AV_STATE_EOF_PAUSE ||
	    cur == AV_STATE_ERROR || cur == AV_STATE_TRANSITION || cur == AV_STATE_READY) {
		avLogError(debugLevel, "UserEvent", 116, "Event cannot be handled in this state: %d ", cur);
		return -1;
	}
	if (sceKernelLockLwMutex(&eventMutex, 1, NULL) < 0) {
		avLogError(debugLevel, "UserEvent", 123, "Failed to enter Critical section for Events");
		return -2;
	}

	AvEvent ev;
	ev.type = eventType;
	ev.payload = payload;
	userEventQueue.pushBack(ev);

	if (sceKernelUnlockLwMutex(&eventMutex, 1) < 0) {
		avLogError(debugLevel, "UserEvent", 130, "Failed to Exit Critical section for Events");
		return -3;
	}
	avLogDebug(debugLevel, "UserEvent", 133, "New User Event added to Q, Type: %d at state: %d ", eventType, (int8_t)currentState);
	return 0;
}

void AvStateMachine::postAckEvent(int32_t sender, int32_t eventType, int64_t timeStamp, int32_t status)
{
	AvAckEvent ack;
	ack.sender = sender;
	ack.eventType = eventType;
	ack.timeStamp = timeStamp;
	ack.status = status;
	ackEventQueue.pushBack(ack);
}

int32_t AvStateMachine::mapStateCode(int32_t stateCode)
{
	switch (stateCode) {
	case 3:  return 3;
	case 4:  return 4;
	case 5:  return 5;
	case 6:  return 6;
	case 7:  return 7;
	case 8:  return 8;
	case 9:  return 9;
	case 10: return 10;
	case 11: return 11;
	case 12: return 12;
	case 13: return 13;
	default: return 0;
	}
}

int32_t AvStateMachine::processUserEvent()
{
	if (currentState == AV_STATE_JUMP)
		return -2;

	if (sceKernelLockLwMutex(&eventMutex, 1, NULL) < 0) {
		avLogError(debugLevel, "ProcessEvent", 146, "Failed to enter Critical section for Events");
		return -3;
	}

	int8_t savedState = (int8_t)currentState;
	if (userEventQueue.count == 0) {
		if (sceKernelUnlockLwMutex(&eventMutex, 1) < 0) {
			avLogError(debugLevel, "ProcessEvent", 153, "Failed to ExitCritical section for Events");
			return -3;
		}
		return -1;
	}

	AvEvent ev = userEventQueue.at(0);
	uint32_t ackExpected = 0;

	switch (ev.type) {
	case AV_EVENT_JUMP:
		if (setState(AV_STATE_JUMP) >= 0) {
			if (flowCallback(controller, &ev, AV_SENDER_DEMUX, &ackExpected) < 0) {
				avLogWarn(debugLevel, "ProcessEvent", 169, "Cannot JUMP, revert back state");
				setState(savedState);
			}
			avAtomicStore32(&pendingAckCount, ackExpected);
		} else {
			avLogWarn(debugLevel, "ProcessEvent", 164, "Cannot move to Jump State");
		}
		break;
	case AV_EVENT_TRICKMODE:
		if (flowCallback(controller, &ev, AV_SENDER_DEMUX, &ackExpected) < 0) {
			avLogWarn(debugLevel, "ProcessEvent", 187, "Cannot JUMP, revert back state");
			setState(savedState);
		}
		avAtomicStore32(&pendingAckCount, ackExpected);
		break;
	case AV_EVENT_JUMP_DONE_WARN: {
		AvEvent warnEv;
		warnEv.type = AV_EVENT_SEND_WARNING;
		warnEv.payload = (int64_t)(uint32_t)SCE_AVPLAYER_WAR_JUMP_COMPLETE;
		flowCallback(controller, &warnEv, AV_SENDER_MONITOR, NULL);
		break;
	}
	case AV_EVENT_THUMBNAIL_DONE:
		avLogDebug(debugLevel, "ProcessEvent", 202, "Thumbnail mode to Previous state (%d) ", (int8_t)previousState);
		setState((int8_t)previousState);
		break;
	case AV_EVENT_CHECK_SOURCE: {
		int32_t isFirst = (ev.payload != 1) ? 1 : 0;
		if (flowCallback(controller, &ev, AV_SENDER_DEMUX, &isFirst) < 0) {
			uint64_t retryCount = (uint64_t)(ev.payload + 1);
			userEventQueue.at(0).payload = (int64_t)retryCount;
			if (retryCount < 2) {
				if (sceKernelUnlockLwMutex(&eventMutex, 1) < 0)
					avLogError(debugLevel, "ProcessEvent", 226, "Failed to Exit Eventhandler mutex");
				return 0;
			}
			AvEvent warnEv;
			warnEv.type = AV_EVENT_SEND_WARNING;
			warnEv.payload = (int64_t)(uint32_t)SCE_AVPLAYER_ERR_NOT_SUPPORTED;
			flowCallback(controller, &warnEv, AV_SENDER_MONITOR, NULL);
			int8_t cur = (int8_t)currentState;
			if (cur != AV_STATE_STOP && cur != AV_STATE_EOF && cur != AV_STATE_ERROR)
				setState(AV_STATE_ERROR);
		}
		break;
	}
	case AV_EVENT_ERROR:
		avLogDebug(debugLevel, "ProcessEvent", 194, "Processing Error Event ");
		if (flowCallback(controller, &ev, AV_SENDER_DEMUX, &ackExpected) < 0) {
			avLogWarn(debugLevel, "ProcessEvent", 196, "Cannot JUMP, revert back state");
			setState(savedState);
		}
		break;
	default:
		break;
	}

	userEventQueue.erase(userEventQueue.begin());
	if (sceKernelUnlockLwMutex(&eventMutex, 1) < 0)
		avLogError(debugLevel, "ProcessEvent", 240, "Failed to Exit Eventhandler mutex");
	return 0;
}

int32_t AvStateMachine::processAckEvent()
{
	if (ackEventQueue.count == 0)
		return -1;

	AvAckEvent ack = ackEventQueue.at(0);

	if (ack.eventType == AV_EVENT_RESET && ack.sender == AV_SENDER_DECODER) {
		if (ackEventQueue.count < pendingAckCount)
			return -1;

		uint32_t matched = 0;
		uint32_t cursor = 0;
		while (cursor < ackEventQueue.count && matched < pendingAckCount) {
			AvAckEvent &curAck = ackEventQueue.at(cursor);
			if (curAck.sender == AV_SENDER_DECODER && curAck.eventType == AV_EVENT_RESET) {
				ackEventQueue.eraseAt(cursor);
				matched++;
				cursor = 0;
			} else {
				cursor++;
			}
		}

		int8_t prev = (int8_t)previousState;
		if (prev == AV_STATE_PLAY || prev == AV_STATE_BUFFERING) {
			setState(AV_STATE_PLAY);
		} else if (prev == AV_STATE_PAUSE) {
			setState(AV_STATE_JUMP_PAUSE);
			previousState = AV_STATE_PAUSE;
		} else {
			setState(prev);
		}
		syncCheckFlag = 1;
		return 0;
	}

	if (ack.eventType == AV_EVENT_JUMP) {
		if (ack.sender == AV_SENDER_DEMUX) {
			AvEvent decJump;
			decJump.type = AV_EVENT_JUMP;
			decJump.payload = ack.timeStamp;
			updateVideoPts((uint64_t)ack.timeStamp);
			resumeClock();
			if (ack.status != 0) {
				int8_t prev = (int8_t)previousState;
				if (prev == AV_STATE_PLAY || prev == AV_STATE_BUFFERING)
					setState(AV_STATE_PLAY);
				else
					setState(prev);
			} else {
				flowCallback(controller, &decJump, AV_SENDER_DECODER, NULL);
			}
		} else if (ack.sender == AV_SENDER_DECODER) {
			if (ackEventQueue.count < pendingAckCount)
				return -1;

			uint32_t matched = 0;
			uint32_t cursor = 0;
			while (cursor < ackEventQueue.count && matched < pendingAckCount) {
				AvAckEvent &curAck = ackEventQueue.at(cursor);
				if (curAck.sender == AV_SENDER_DECODER && curAck.eventType == AV_EVENT_JUMP) {
					AvEvent notifyEv;
					notifyEv.type = AV_EVENT_JUMP;
					notifyEv.payload = ack.timeStamp;
					flowCallback(controller, &notifyEv, AV_SENDER_DECODER, (void *)-1);
					ackEventQueue.eraseAt(cursor);
					matched++;
					cursor = 0;
				} else {
					cursor++;
				}
			}

			int8_t prev = (int8_t)previousState;
			if (prev == AV_STATE_PLAY || prev == AV_STATE_BUFFERING) {
				setState(AV_STATE_PLAY);
			} else if (prev == AV_STATE_PAUSE) {
				setState(AV_STATE_JUMP_PAUSE);
				previousState = AV_STATE_PAUSE;
			} else {
				setState(prev);
			}
			syncCheckFlag = 1;
			resumeClock();
			return 0;
		}
	} else if (ack.eventType == AV_EVENT_TRICKMODE) {
		avLogDebug(debugLevel, "ProcessAckEvent", 356, "Received ack event for Trickspeed");
	}

	ackEventQueue.erase(ackEventQueue.begin());
	return 0;
}

int32_t AvStateMachine::monitorBuffering()
{
	int8_t cur = (int8_t)currentState;
	if (cur == AV_STATE_PLAY) {
		int32_t needsBuffer = 0;
		AvEvent ev;
		ev.type = AV_EVENT_CHECK_BUFFERING;
		ev.payload = 0;
		if (flowCallback(controller, &ev, AV_SENDER_MONITOR, &needsBuffer) < 0) {
			avLogDebug(debugLevel, "MonitorPlayer", 436, " Cannot perform buffering check mode");
			return -1;
		}
		if (needsBuffer == 1) {
			avLogDebug(debugLevel, "MonitorPlayer", 441, "Entered Buffering mode");
			ev.type = AV_EVENT_CHANGE_STATE;
			ev.payload = AV_STATE_BUFFERING;
			if (flowCallback(controller, &ev, AV_SENDER_MONITOR, NULL) < 0)
				avLogWarn(debugLevel, "MonitorPlayer", 445, "Failed to process Callback event");
		}
	} else if (cur == AV_STATE_BUFFERING) {
		int32_t stillBuffering = 0;
		AvEvent ev;
		ev.type = AV_EVENT_CHECK_BUFFERING;
		ev.payload = 50;
		if (flowCallback(controller, &ev, AV_SENDER_MONITOR, &stillBuffering) < 0) {
			avLogDebug(debugLevel, "MonitorPlayer", 454, " Cannot perform buffering check mode");
			return -1;
		}
		if (stillBuffering == 0) {
			avLogDebug(debugLevel, "MonitorPlayer", 458, "Changing from Buffering mode to previous state");
			int8_t prev = (int8_t)previousState;
			ev.type = AV_EVENT_CHANGE_STATE;
			ev.payload = (prev == AV_STATE_JUMP || prev == AV_STATE_TRICKMODE) ? AV_STATE_PLAY : prev;
			resumeClock();
			if (flowCallback(controller, &ev, AV_SENDER_MONITOR, NULL) < 0)
				avLogWarn(debugLevel, "MonitorPlayer", 472, "Failed to process Callback event");
		}
	}
	return 0;
}

int32_t AvStateMachine::monitorAvSync()
{
	int8_t cur = (int8_t)currentState;
	if (cur != AV_STATE_PLAY && cur != AV_STATE_EOF && cur != AV_STATE_EOF_PAUSE)
		return -1;

	int64_t videoPtsVal = 0;
	int64_t audioPtsVal = 0;
	AvEvent ev;
	ev.type = AV_EVENT_GET_VIDEO_PTS;
	ev.payload = 0;
	flowCallback(controller, &ev, AV_SENDER_MONITOR, &videoPtsVal);

	ev.type = AV_EVENT_GET_AUDIO_PTS;
	ev.payload = 0;
	flowCallback(controller, &ev, AV_SENDER_MONITOR, &audioPtsVal);

	if (videoPtsVal > 0 && audioPtsVal > 0) {
		updateVideoPts((uint64_t)videoPtsVal);
		int32_t syncDecision = evaluateVideoSync();
		if (syncDecision == AV_CLOCK_AUDIO_AHEAD) {
			ev.type = AV_EVENT_DROP_VIDEO_FRAME;
			flowCallback(controller, &ev, AV_SENDER_MONITOR, NULL);
			if (syncCheckFlag == 1)
				syncCheckFlag = 0;
		} else if (syncDecision == AV_CLOCK_DROP_LATE && syncCheckFlag == 1) {
			ev.type = AV_EVENT_DROP_VIDEO_FRAME;
			flowCallback(controller, &ev, AV_SENDER_MONITOR, NULL);
		}
	}
	return 0;
}

void AvStateMachine::controllerThread()
{
	avLogDebug(debugLevel, "avControllerThread", 369, "Thread started");
	while (stopFlag == 0) {
		if (ackEventQueue.count != 0) {
			processAckEvent();
		} else if (userEventQueue.count != 0) {
			processUserEvent();
		} else {
			sceKernelDelayThread(5000);
			monitorAvSync();
			monitorBuffering();
		}
	}
	avLogDebug(debugLevel, "avControllerThread", 382, "Thread exiting");
	SceThreadmgrCoredumpTime_sceKernelExitThread(0);
}

