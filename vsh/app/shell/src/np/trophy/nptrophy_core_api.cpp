/*
 * nptrophy_core_api.cpp: core service API entry points for SceNpTrophy
 * (0x812C16B4..0x812C259F).
 */
#include "nptrophy_core_mgr.h"
#include "nptrophy_storage.h"

int npTrophyCoreInit(void)
{
	int initialized = 0;
	int ret;

	if (g_trophyCoreInitFlags != 0) {
		ret = NP_TROPHY_ERR_ALREADY_INITIALIZED;
	} else {
		ret = TrophyStorageArbiter::CreateInstance();
		if (ret >= 0) {
			initialized = 1;
			TrophyServiceManager *mgr = new TrophyServiceManager();
			g_trophyServiceMgr = mgr;
			if (mgr == 0) {
				ret = NP_TROPHY_ERR_OUT_OF_MEMORY;
			} else {
				ret = mgr->Init();
				if (ret >= 0) {
					g_trophyCoreInitFlags = 3;
					return 0;
				}
				initialized = 3;
			}
		}
	}

	if (initialized & 2) {
		if (g_trophyServiceMgr != 0) {
			delete g_trophyServiceMgr;
		}
		g_trophyServiceMgr = 0;
	}
	if (initialized & 1) {
		TrophyStorageArbiter::DestroyInstance();
	}
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreTerm(void)
{
	int flags = g_trophyCoreInitFlags;
	int ret = (flags == 0) ? NP_TROPHY_ERR_NOT_INITIALIZED : 0;
	if (ret < 0)
		return ret;

	if (flags & 2) {
		if (g_trophyServiceMgr != 0) {
			delete g_trophyServiceMgr;
		}
		g_trophyServiceMgr = 0;
	}
	if (flags & 1) {
		TrophyStorageArbiter::DestroyInstance();
	}
	g_trophyCoreInitFlags = 0;
	return 0;
}

int npTrophyCoreOnClientConnect(SceUID pid, IPMI::Session *session)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = g_trophyServiceMgr->OnClientConnect(pid, session);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreOnClientDisconnect(SceUID pid, IPMI::Session *session, int reason)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = g_trophyServiceMgr->OnClientDisconnect(pid, session, reason);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreSuspend(SceUID pid)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = g_trophyServiceMgr->Suspend(pid);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreResume(SceUID pid)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = g_trophyServiceMgr->Resume(pid);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreRegisterContextData(SceUID pid, IPMI::Session *session,
				    const void *commId, const void *buf,
				    SceSize bufSize)
{
	(void)pid;
	(void)session;
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyDebugSetParam(static_cast<const char *>(commId), buf, bufSize);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreReadContextData(SceUID pid, IPMI::Session *session,
				const void *commId, void *outBuf,
				SceSize bufSize)
{
	(void)pid;
	(void)session;
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyDebugGetParam(static_cast<const char *>(commId), outBuf, bufSize);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreUpdateContextData(SceUID pid, IPMI::Session *session,
				  int ctxId, const void *buf,
				  SceSize bufSize)
{
	(void)pid;
	(void)session;
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;
	ret = npTrophyDebugUpdateParam(ctxId, buf, bufSize);
	if (ret >= 0)
		return 0;
	return ret;
}

int npTrophyCoreDestroyContext(SceUID pid, IPMI::Session *session, int ctxId)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;

	TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
	mtx->Lock();
	TrophyClientSession *cli;
	ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
	if (ret < 0) {
		mtx->Unlock();
		return ret;
	}

	TrophyPoolEntryRef<TrophySmallPoolEntry> ref;
	ret = cli->FindContextSlot(ctxId, ref.Addr());
	if (ret < 0) {
		mtx->Unlock();
		return NP_TROPHY_ERR_INVALID_CONTEXT;
	}

	ref->Deactivate();
	mtx->Unlock();
	return 0;
}

int npTrophyCoreCreateHandle(SceUID pid, IPMI::Session *session, int handleType,
			     int *outHandleId)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;

	g_trophyServiceMgr->m_mutex.Lock();
	TrophyClientSession *cli = 0;
	ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
	if (ret < 0) {
		g_trophyServiceMgr->m_mutex.Unlock();
		return ret;
	}

	TrophyPoolEntryRef<TrophyPoolEntry> ref;
	ret = cli->CreateHandle(handleType, ref.Addr());
	if (ret < 0) {
		g_trophyServiceMgr->m_mutex.Unlock();
		return ret;
	}

	*outHandleId = ref->m_id;
	g_trophyServiceMgr->m_mutex.Unlock();
	return 0;
}

int npTrophyCoreDestroyHandle(SceUID pid, IPMI::Session *session, int handleId)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;

	TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
	mtx->Lock();
	TrophyClientSession *cli;
	ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
	if (ret < 0) {
		mtx->Unlock();
		return ret;
	}

	TrophyPoolEntryRef<TrophyPoolEntry> ref;
	ret = cli->FindHandle(handleId, ref.Addr());
	if (ret < 0) {
		mtx->Unlock();
		return ret;
	}

	TrophyHandleEntry *entry = static_cast<TrophyHandleEntry *>(ref.Get());
	if (entry->m_handleObj->HasRefs()) {
		mtx->Unlock();
		return NP_TROPHY_ERR_HANDLE_IN_USE;
	}

	entry->m_handleObj->Term();
	ref->Deactivate();
	mtx->Unlock();
	return 0;
}

int npTrophyCoreAbortHandle(SceUID pid, IPMI::Session *session, int handleId)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;

	TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
	mtx->Lock();
	TrophyClientSession *cli;
	ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
	if (ret < 0) {
		mtx->Unlock();
		return ret;
	}

	TrophyPoolEntryRef<TrophyPoolEntry> ref;
	ret = cli->FindHandle(handleId, ref.Addr());
	if (ret < 0) {
		mtx->Unlock();
		return ret;
	}

	TrophyHandleEntry *entry = static_cast<TrophyHandleEntry *>(ref.Get());
	entry->m_handleObj->Cancel(NP_TROPHY_ERR_ABORTED);
	mtx->Unlock();
	return 0;
}

int npTrophyCoreGetHandleProgress(SceUID pid, IPMI::Session *session, int handleId,
				  int *outProgress)
{
	int ret = npTrophyCoreCheckInit();
	if (ret < 0)
		return ret;

	g_trophyServiceMgr->m_mutex.Lock();
	TrophyClientSession *cli = 0;
	ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
	if (ret < 0) {
		g_trophyServiceMgr->m_mutex.Unlock();
		return ret;
	}

	TrophyPoolEntryRef<TrophyPoolEntry> ref;
	ret = cli->FindHandle(handleId, ref.Addr());
	if (ret < 0) {
		g_trophyServiceMgr->m_mutex.Unlock();
		return ret;
	}

	TrophyHandleEntry *entry = static_cast<TrophyHandleEntry *>(ref.Get());
	*outProgress = entry->m_handleObj->GetProgressPercent();
	g_trophyServiceMgr->m_mutex.Unlock();
	return 0;
}

int npTrophyCoreCheckRecovery(SceUID pid, IPMI::Session *session, int handleId, int contextId,
			      int *outNeedsRecovery)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					TrophyRecovery recovery(ts->m_userSession);
					bool needed;
					ret = recovery.CheckRecoveryNeeded(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						&needed);
					if (ret >= 0) {
						*outNeedsRecovery = needed ? 1 : 0;
						ret = 0;
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCorePerformRecovery(SceUID pid, IPMI::Session *session, int handleId, int contextId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					cli->CloseAllTitleStorages();
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					TrophyRecovery recovery(ts->m_userSession);
					ret = recovery.PerformRecovery(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj));
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetUserFileStatus(SceUID pid, IPMI::Session *session, int handleId, int contextId,
				  void *outStatus)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					ret = ts->m_userSession->GetUserFileStatus(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						outStatus);
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetUserTitleInfo(SceUID pid, IPMI::Session *session, int handleId, int contextId,
				 void *outInfo)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					ret = ts->m_userSession->GetUserTitleInfo(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						outInfo);
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreRemoveAllTitles(SceUID pid, IPMI::Session *session, int handleId, int contextId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					cli->CloseAllTitleStorages();
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					ret = ts->m_userSession->RemoveAllTitles(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj));
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreCloseStream(SceUID pid, IPMI::Session *session, int streamId)
{
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindStream(streamId, streamRef.Addr(), true);
			if (ret >= 0) {
				TrophyStreamEntry *se =
					static_cast<TrophyStreamEntry *>(streamRef.Get());
				se->Close();
				streamRef->Deactivate();
				mtx->Unlock();
				ret = 0;
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetNextTitleEntry(SceUID pid, IPMI::Session *session, int handleId, int contextId,
				  int startIndex, int *outFoundIndex, void *outTitleInfo)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					ret = ts->m_userSession->GetNextTitleEntry(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						static_cast<uint32_t>(startIndex),
						reinterpret_cast<uint32_t *>(outFoundIndex),
						outTitleInfo);
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetTitleForRemoval(SceUID pid, IPMI::Session *session, int handleId, int contextId,
				   void *outTitleInfo, void *outSyncInfo,
				   NpTrophyGameDetails *outGameDetails)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> ctxRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindTitleSession(contextId, ctxRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(ctxRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					ret = ts->m_userSession->GetTitleForRemoval(
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						outTitleInfo, outSyncInfo, outGameDetails);
					if (ret >= 0)
						ret = 0;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

static inline __attribute__((always_inline)) bool isTitleFileStatusBrokenError(int err)
{
	return (((static_cast<uint32_t>(err) >> 16) & 0xFFFu) == 0x14u) ||
	       err == NP_TROPHY_ERR_USER_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TITLE_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TRANS_DAT_MISSING ||
	       err == NP_TROPHY_ERR_CONF_MARKED_BROKEN ||
	       err == NP_TROPHY_ERR_DATA_MARKED_BROKEN ||
	       err == NP_TROPHY_ERR_PARAM_INI_MISSING ||
	       err == NP_TROPHY_ERR_SFM_NOT_FOUND ||
	       err == NP_TROPHY_ERR_PARAM_INI_CORRUPT ||
	       err == NP_TROPHY_ERR_BROKEN_CONF ||
	       err == NP_TROPHY_ERR_BROKEN_DATA ||
	       err == NP_TROPHY_ERR_TITLE_DAT_MISSING ||
	       err == NP_TROPHY_ERR_TRANS_DAT_MISSING;
}

int npTrophyCoreGetTitleFileStatus(SceUID pid, IPMI::Session *session, int handleId,
				   int titleSessionId, int contextId, void *outStatus)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						const TrophyCommId *commId = &ce->m_contextObj->m_commId;
						ret = cli->AcquireStorageSlot(&ts, commId);
						if (ret >= 0) {
							mtx->Unlock();
							if (!ce->IsSystemContext()) {
								ret = NP_TROPHY_ERR_INVALID_CONTEXT;
							} else {
								TrophyHandleEntry *he =
									static_cast<TrophyHandleEntry *>(handleRef.Get());
								TrophyHandle *handle =
									reinterpret_cast<TrophyHandle *>(he->m_handleObj);
								ret = ts->m_storageSlot->EnsureStorageOpen(
									ts->m_id, handle, ts->m_userSession);
								if (isTitleFileStatusBrokenError(ret)) {
									TrophyTitleRecord brokenRec;
									brokenRec.Clear();
									brokenRec.SetBrokenForCommId(commId);
									brokenRec.ExportTitleInfo(outStatus);
									ret = 0;
								} else if (ret >= 0) {
									ret = ts->m_storageSlot->m_titleStorage->ExportTitleInfo(
										handle, outStatus);
									if (ret >= 0)
										ret = 0;
								}
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetTitleSyncStatus(SceUID pid, IPMI::Session *session, int handleId,
				   int titleSessionId, int contextId, void *outStatus)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						const TrophyCommId *commId = &ce->m_contextObj->m_commId;
						ret = cli->AcquireStorageSlot(&ts, commId);
						if (ret >= 0) {
							mtx->Unlock();
							if (!ce->IsSystemContext()) {
								ret = NP_TROPHY_ERR_INVALID_CONTEXT;
							} else {
								TrophyHandleEntry *he =
									static_cast<TrophyHandleEntry *>(handleRef.Get());
								TrophyHandle *handle =
									reinterpret_cast<TrophyHandle *>(he->m_handleObj);
								ret = ts->m_storageSlot->EnsureStorageOpen(
									ts->m_id, handle, ts->m_userSession);
								if (ret >= 0) {
									ret = ts->m_storageSlot->m_titleStorage->ExportSyncInfo(
										handle, outStatus);
									if (ret >= 0)
										ret = 0;
								}
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreRemoveTitle(SceUID pid, IPMI::Session *session, int handleId,
			    int titleSessionId, int contextId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						const TrophyCommId *commId = &ce->m_contextObj->m_commId;
						ret = cli->AcquireStorageSlot(&ts, commId);
						if (ret >= 0) {
							mtx->Unlock();
							if (!ce->IsSystemContext()) {
								ret = NP_TROPHY_ERR_INVALID_CONTEXT;
							} else {
								TrophyHandleEntry *he =
									static_cast<TrophyHandleEntry *>(handleRef.Get());
								TrophyHandle *handle =
									reinterpret_cast<TrophyHandle *>(he->m_handleObj);
								ret = ts->m_storageSlot->UninstallTitle(
									handle, ts->m_userSession);
								if (ret >= 0)
									ret = 0;
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreReadStream(SceUID pid, IPMI::Session *session, int handleId, int streamId,
			   void *outBuf, SceSize size, SceSize *outRead)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindStream(streamId, streamRef.Addr(), false);
				if (ret >= 0) {
					mtx->Unlock();
					TrophyStreamEntry *se =
						static_cast<TrophyStreamEntry *>(streamRef.Get());
					TrophyHandleEntry *he =
						static_cast<TrophyHandleEntry *>(handleRef.Get());
					typedef int (*StreamReadFn)(void *, TrophyHandle *, void *,
								    SceSize, SceSize *);
					void *reader = se->m_reader;
					void **vt = *reinterpret_cast<void ***>(reader);
					ret = reinterpret_cast<StreamReadFn>(vt[2])(
						reader,
						reinterpret_cast<TrophyHandle *>(he->m_handleObj),
						outBuf, size, outRead);
					if (ret >= 0) {
						streamRef.Reset();
						handleRef.Reset();
						return 0;
					}
					streamRef.Reset();
					handleRef.Reset();
					return ret;
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

static void computeVisibleMask(const NpTrophyFlagArray *gradeMasks, NpTrophyFlagArray *outVisible)
{
	outVisible->flagBits[3] = 0;
	outVisible->flagBits[2] = 0;
	outVisible->flagBits[1] = 0;
	outVisible->flagBits[0] = 0;
	npTrophyBitsetOr(outVisible, &gradeMasks[1], outVisible);
	npTrophyBitsetOr(outVisible, &gradeMasks[2], outVisible);
	npTrophyBitsetOr(outVisible, &gradeMasks[3], outVisible);
}

int npTrophyCoreGetUnlockedFlagArray(SceUID pid, IPMI::Session *session, int handleId,
				     int titleSessionId, int contextId,
				     NpTrophyFlagArray *outFlags, uint32_t *outCount)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						const TrophyContext *ctx = ce->m_contextObj;
						ret = cli->AcquireStorageSlot(&ts, &ctx->m_commId);
						if (ret >= 0) {
							mtx->Unlock();
							if (ce->IsSystemContext() || ctx->m_commSignature == NULL) {
								ret = NP_TROPHY_ERR_INVALID_CONTEXT;
							} else if (ce->m_isRegistered == 0 || ce->m_isInitialized == 0) {
								ret = -2141907438; /* 0x80551612 */
							} else {
								TrophyHandleEntry *he =
									static_cast<TrophyHandleEntry *>(handleRef.Get());
								TrophyHandle *handle =
									reinterpret_cast<TrophyHandle *>(he->m_handleObj);
								ret = ts->m_storageSlot->EnsureStorageOpen(
									ts->m_id, handle, ts->m_userSession);
								if (ret >= 0) {
									NpTrophyFlagArray unlocked;
									NpTrophyFlagArray allMask;
									ret = ts->m_storageSlot->m_titleStorage->GetUnlockedAndAllMasks(
										handle, &unlocked, &allMask);
									if (ret >= 0) {
										NpTrophyFlagArray visible;
										npTrophyCombineGradeBitsets(
											reinterpret_cast<const TrophyGradeBitsets *>(
												ctx->m_gradeMasks),
											&visible);
										npTrophyBitsetAnd(&visible, &unlocked, outFlags);
										*outCount = static_cast<uint32_t>(
											npTrophyBitsetCount(&visible));
										ret = 0;
									}
								}
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetTrophyTitleData(SceUID pid, IPMI::Session *session, int handleId,
				   int titleSessionId, int contextId,
				   void *outStaticInfo, void *outProgress)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
						if (ret >= 0) {
							mtx->Unlock();
							TrophyHandleEntry *he =
								static_cast<TrophyHandleEntry *>(handleRef.Get());
							TrophyHandle *handle =
								reinterpret_cast<TrophyHandle *>(he->m_handleObj);
							ret = ts->m_storageSlot->EnsureStorageOpen(
								ts->m_id, handle, ts->m_userSession);
							if (ret >= 0) {
								ret = ts->m_storageSlot->m_titleStorage->GetTitleProgressView(
									handle, outStaticInfo,
									static_cast<TrophyTitleProgressView *>(outProgress));
								if (ret >= 0)
									ret = 0;
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetTrophyGroupData(SceUID pid, IPMI::Session *session, int handleId,
				   int titleSessionId, int contextId, int groupId,
				   void *outStaticInfo, void *outProgress)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
						if (ret >= 0) {
							mtx->Unlock();
							TrophyHandleEntry *he =
								static_cast<TrophyHandleEntry *>(handleRef.Get());
							TrophyHandle *handle =
								reinterpret_cast<TrophyHandle *>(he->m_handleObj);
							ret = ts->m_storageSlot->EnsureStorageOpen(
								ts->m_id, handle, ts->m_userSession);
							if (ret >= 0) {
								ret = ts->m_storageSlot->m_titleStorage->GetGroupProgressView(
									handle, groupId, outStaticInfo,
									static_cast<TrophyGroupProgressView *>(outProgress));
								if (ret >= 0)
									ret = 0;
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreGetTrophyData(SceUID pid, IPMI::Session *session, int handleId,
			      int titleSessionId, int contextId, int trophyId,
			      void *outStaticInfo, void *outState)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0) {
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
					if (ret >= 0) {
						TrophyTitleSessionEntry *ts =
							static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
						TrophyContextEntry *ce =
							static_cast<TrophyContextEntry *>(ctxRef.Get());
						ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
						if (ret >= 0) {
							mtx->Unlock();
							TrophyHandleEntry *he =
								static_cast<TrophyHandleEntry *>(handleRef.Get());
							TrophyHandle *handle =
								reinterpret_cast<TrophyHandle *>(he->m_handleObj);
							ret = ts->m_storageSlot->EnsureStorageOpen(
								ts->m_id, handle, ts->m_userSession);
							if (ret >= 0) {
								ret = ts->m_storageSlot->m_titleStorage->GetTrophyStateView(
									handle, trophyId, outStaticInfo,
									static_cast<TrophyEntryStateView *>(outState));
								if (ret >= 0)
									ret = 0;
							}
						} else {
							mtx->Unlock();
						}
					} else {
						mtx->Unlock();
					}
				} else {
					mtx->Unlock();
				}
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

extern int npTrophyTrpExtractTitleText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
				       const TrophyConfHandle *confHandle, void *outTitleDetails);
extern int npTrophyTrpExtractGroupText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
				       const TrophyConfHandle *confHandle, int groupId,
				       void *outGroupDetails);
extern int npTrophyTrpExtractTrophyText(TrophyConfSourceBase *trpSource, TrophyHandle *handle,
					const TrophyConfHandle *confHandle, int trophyId,
					bool revealDetails, void *outTrophyDetails);

int npTrophyCoreGetGameInfo(SceUID pid, IPMI::Session *session, int handleId,
			    int titleSessionId, int contextId, uint64_t options,
			    NpTrophyGameDetails *outDetails, NpTrophyGameData *outData)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				useTrp = true;
			}
		} else if ((options & 0x20ULL) != 0) {
			if ((options & ~0x20ULL) != 0)
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					if (ret >= 0 && useTrp) {
						if (!ce->IsGameContext())
							ret = -2141907447; /* 0x80551609 */
						else if (!ce->IsReady())
							ret = -2141907438; /* 0x80551612 */
						else
							ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
					}
				}
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0) {
					TrophyTitleStorage *titleStorage =
						ts->m_storageSlot->m_titleStorage;
					ret = titleStorage->GetGameProgressInfo(handle, outData);
					if (ret >= 0) {
						if (useTrp) {
							ret = ts->m_mountSlot->EnsureOpen(handle);
							if (ret >= 0)
								ret = ce->EnsureTrpConfHandle(
									handle, ts->m_mountSlot->m_trpSource, options);
							if (ret >= 0)
								ret = npTrophyTrpExtractTitleText(
									ts->m_mountSlot->m_trpSource, handle,
									ce->m_contextObj->GetTrpConfHandle(),
									outDetails);
						} else {
							ret = ce->EnsureStorageConfHandle(handle, titleStorage);
							if (ret >= 0)
								ret = titleStorage->ExtractTitleText(
									handle, ce->m_contextObj->GetConfHandle(),
									outDetails);
						}
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreGetGroupInfo(SceUID pid, IPMI::Session *session, int handleId,
			     int titleSessionId, int contextId, int groupId,
			     uint64_t options, NpTrophyGroupDetails *outDetails,
			     NpTrophyGroupData *outData)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				useTrp = true;
				options &= ~0x10ULL;
			}
		} else if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					if (ret >= 0) {
						if (!useTrp)
							ret = -2141907272; /* 0x805516B8 */
						else if (!ce->IsGameContext())
							ret = -2141907447; /* 0x80551609 */
						else if (!ce->IsReady())
							ret = -2141907438; /* 0x80551612 */
						else
							ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
					}
				}
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0)
					ret = ts->m_storageSlot->m_titleStorage->GetGroupProgressInfo(
						handle, groupId, outData);
				if (ret >= 0)
					ret = ts->m_mountSlot->EnsureOpen(handle);
				if (ret >= 0)
					ret = ce->EnsureTrpConfHandle(
						handle, ts->m_mountSlot->m_trpSource, options);
				if (ret >= 0)
					ret = npTrophyTrpExtractGroupText(
						ts->m_mountSlot->m_trpSource, handle,
						ce->m_contextObj->GetTrpConfHandle(),
						groupId, outDetails);
				if (ret >= 0)
					ret = 0;
			}
		}
	}
	return ret;
}

int npTrophyCoreGetTrophyInfo(SceUID pid, IPMI::Session *session, int handleId,
			      int titleSessionId, int contextId, int trophyId,
			      uint64_t options, NpTrophyDetails *outDetails,
			      NpTrophyData *outData)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0) {
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			} else {
				useTrp = true;
			}
		} else if ((options & 0x20ULL) != 0) {
			if ((options & ~0x20ULL) != 0)
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					if (ret >= 0 && useTrp) {
						if (!ce->IsGameContext())
							ret = -2141907447; /* 0x80551609 */
						else if (!ce->IsReady())
							ret = -2141907438; /* 0x80551612 */
						else
							ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
					}
				}
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0) {
					TrophyTitleStorage *titleStorage =
						ts->m_storageSlot->m_titleStorage;
					bool visible = false;
					ret = titleStorage->GetTrophyUnlockInfo(
						handle, trophyId, &visible, outData);
					if (ret >= 0) {
						if (useTrp) {
							ret = ts->m_mountSlot->EnsureOpen(handle);
							if (ret >= 0)
								ret = ce->EnsureTrpConfHandle(
									handle, ts->m_mountSlot->m_trpSource, options);
							if (ret >= 0)
								ret = npTrophyTrpExtractTrophyText(
									ts->m_mountSlot->m_trpSource, handle,
									ce->m_contextObj->GetTrpConfHandle(),
									trophyId, visible, outDetails);
						} else {
							ret = ce->EnsureStorageConfHandle(handle, titleStorage);
							if (ret >= 0)
								ret = titleStorage->ExtractTrophyText(
									handle, ce->m_contextObj->GetConfHandle(),
									trophyId, visible, outDetails);
						}
						if (ret >= 0)
							ret = 0;
					}
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreDestroyTitleSession(SceUID pid, IPMI::Session *session, int titleSessionId)
{
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), true);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				ts->Close();
				tsRef->Deactivate();
				mtx->Unlock();
				ret = 0;
			} else {
				mtx->Unlock();
			}
		} else {
			mtx->Unlock();
		}
	}
	return ret;
}

int npTrophyCoreOpenConfStream(SceUID pid, IPMI::Session *session, int handleId,
			       int titleSessionId, int contextId,
			       uint64_t options, int *outStreamId, uint64_t *outSize)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		} else {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
				}
				if (ret >= 0)
					ret = cli->CreateStreamSlot(streamRef.Addr());
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0) {
					TrophyStreamEntry *se =
						static_cast<TrophyStreamEntry *>(streamRef.Get());
					ret = se->OpenConfStream(
						handle, ts->m_storageSlot->m_titleStorage,
						outSize);
					if (ret >= 0) {
						*outStreamId = se->m_id;
						ret = 0;
					}
				}
			}
		}
	}
	if (ret < 0 && streamRef.Get() != NULL) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		streamRef.Get()->Deactivate();
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreOpenTitleIconStream(SceUID pid, IPMI::Session *session, int handleId,
				    int titleSessionId, int contextId,
				    uint64_t options, int *outStreamId, uint64_t *outSize)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0)
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			else
				useTrp = true;
		} else if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					if (useTrp) {
						if (!ce->IsGameContext())
							ret = -2141907447; /* 0x80551609 */
						else if (!ce->IsReady())
							ret = -2141907438; /* 0x80551612 */
						else
							ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
					} else {
						if (ce->IsSystemContext() ||
						    ce->m_contextObj->m_commSignature == NULL)
							ret = -2141907447; /* 0x80551609 */
						else
							ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					}
				}
				if (ret >= 0)
					ret = cli->CreateStreamSlot(streamRef.Addr());
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				TrophyStreamEntry *se =
					static_cast<TrophyStreamEntry *>(streamRef.Get());
				if (useTrp) {
					ret = ts->m_mountSlot->EnsureOpen(handle);
					if (ret >= 0)
						ret = se->OpenTrpTitleIconStream(
							handle, ts->m_mountSlot->m_trpSource,
							ce->m_contextObj->m_lang, outSize);
				} else {
					ret = ts->m_storageSlot->EnsureStorageOpen(
						ts->m_id, handle, ts->m_userSession);
					if (ret >= 0)
						ret = se->OpenTitleIconStream(
							handle,
							ts->m_storageSlot->m_titleStorage,
							outSize);
				}
				if (ret >= 0) {
					*outStreamId = se->m_id;
					ret = 0;
				}
			}
		}
	}
	if (ret < 0 && streamRef.Get() != NULL) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		streamRef.Get()->Deactivate();
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreOpenGroupIconStream(SceUID pid, IPMI::Session *session, int handleId,
				    int titleSessionId, int contextId, int groupId,
				    uint64_t options, int *outStreamId, uint64_t *outSize)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0)
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			else
				useTrp = true;
		} else if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					if (ret >= 0) {
						if (useTrp) {
							if (!ce->IsGameContext())
								ret = -2141907447; /* 0x80551609 */
							else if (!ce->IsReady())
								ret = -2141907438; /* 0x80551612 */
							else
								ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
						} else if (ce->IsSystemContext() ||
							   ce->m_contextObj->m_commSignature == NULL) {
							ret = -2141907447; /* 0x80551609 */
						}
					}
				}
				if (ret >= 0)
					ret = cli->CreateStreamSlot(streamRef.Addr());
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0) {
					uint32_t groupMask = 0;
					ret = ts->m_storageSlot->m_titleStorage->GetGroupMask(
						handle, &groupMask);
					if (ret >= 0) {
						if (groupId != -1 &&
						    (static_cast<unsigned int>(groupId) >= 32u ||
						     (groupMask & (1u << (groupId & 31))) == 0)) {
							ret = -2141907443; /* 0x8055160D */
						} else {
							TrophyStreamEntry *se =
								static_cast<TrophyStreamEntry *>(streamRef.Get());
							if (useTrp) {
								ret = ts->m_mountSlot->EnsureOpen(handle);
								if (ret >= 0)
									ret = se->OpenTrpGroupIconStream(
										handle,
										ts->m_mountSlot->m_trpSource,
										groupId,
										ce->m_contextObj->m_lang,
										outSize);
							} else {
								ret = se->OpenGroupIconStream(
									handle,
									ts->m_storageSlot->m_titleStorage,
									groupId, outSize);
							}
							if (ret >= 0) {
								*outStreamId = se->m_id;
								ret = 0;
							}
						}
					}
				}
			}
		}
	}
	if (ret < 0 && streamRef.Get() != NULL) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		streamRef.Get()->Deactivate();
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreOpenTrophyIconStream(SceUID pid, IPMI::Session *session, int handleId,
				     int titleSessionId, int contextId, int trophyId,
				     uint64_t options, int *outStreamId, uint64_t *outSize)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;
	TrophyPoolEntryRef<TrophyStreamPoolEntry> streamRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		bool useTrp = false;
		if ((options & 0x10ULL) != 0) {
			if ((options & ~0x11ULL) != 0)
				ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
			else
				useTrp = true;
		} else if (options != 0) {
			ret = NP_TROPHY_ERR_INVALID_ARGUMENT;
		}

		if (ret >= 0) {
			TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
			mtx->Lock();
			TrophyClientSession *cli;
			ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
			if (ret >= 0) {
				ret = cli->FindHandle(handleId, handleRef.Addr());
				if (ret >= 0)
					ret = cli->FindContextSlot(contextId, ctxRef.Addr());
				if (ret >= 0)
					ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
				if (ret >= 0) {
					TrophyTitleSessionEntry *ts =
						static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
					TrophyContextEntry *ce =
						static_cast<TrophyContextEntry *>(ctxRef.Get());
					ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
					if (ret >= 0) {
						if (useTrp) {
							if (!ce->IsGameContext())
								ret = -2141907447; /* 0x80551609 */
							else if (!ce->IsReady())
								ret = -2141907438; /* 0x80551612 */
							else
								ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
						} else if (ce->IsSystemContext() ||
							   ce->m_contextObj->m_commSignature == NULL) {
							ret = -2141907447; /* 0x80551609 */
						}
					}
				}
				if (ret >= 0)
					ret = cli->CreateStreamSlot(streamRef.Addr());
			}
			mtx->Unlock();

			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->EnsureStorageOpen(
					ts->m_id, handle, ts->m_userSession);
				if (ret >= 0) {
					TrophyStreamEntry *se =
						static_cast<TrophyStreamEntry *>(streamRef.Get());
					if (useTrp) {
						NpTrophyFlagArray unlocked;
						NpTrophyFlagArray allMask;
						ret = ts->m_storageSlot->m_titleStorage->GetUnlockedAndAllMasks(
							handle, &unlocked, &allMask);
						if (ret >= 0) {
							uint32_t word = static_cast<uint32_t>(trophyId) >> 5;
							uint32_t bit = 1u << (trophyId & 31);
							if ((allMask.flagBits[word] & bit) == 0)
								ret = -2141907442; /* 0x8055160E */
							else if ((unlocked.flagBits[word] & bit) == 0)
								ret = -2141907426; /* 0x8055161E */
						}
						if (ret >= 0)
							ret = ts->m_mountSlot->EnsureOpen(handle);
						if (ret >= 0)
							ret = se->OpenTrpTrophyIconStream(
								handle, ts->m_mountSlot->m_trpSource,
								trophyId, outSize);
					} else {
						ret = se->OpenTrophyIconStream(
							handle,
							ts->m_storageSlot->m_titleStorage,
							trophyId, outSize);
					}
					if (ret >= 0) {
						*outStreamId = se->m_id;
						ret = 0;
					}
				}
			}
		}
	}
	if (ret < 0 && streamRef.Get() != NULL) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		streamRef.Get()->Deactivate();
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreCreateContext(SceUID pid, IPMI::Session *session, int *outContextId,
			      int mode, const void *commId, const void *commSig,
			      uint64_t options)
{
	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
			ret = cli->CreateContextSlot(
				mode, pid, static_cast<const TrophyCommId *>(commId),
				commSig, options, ctxRef.Addr());
			if (ret >= 0) {
				*outContextId = ctxRef.Get()->m_id;
				ret = 0;
			}
		}
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreCreateTitleSession(SceUID pid, IPMI::Session *session, int handleId,
				   int userId, int flags, uint64_t options,
				   int *outTitleSessionId)
{
	(void)options;
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->CreateTitleSessionSlot(tsRef.Addr());
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyHandleEntry *he =
				static_cast<TrophyHandleEntry *>(handleRef.Get());
			TrophyTitleSessionEntry *ts =
				static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
			ret = ts->Open(reinterpret_cast<TrophyHandle *>(he->m_handleObj),
				       userId, flags);
			if (ret >= 0) {
				*outTitleSessionId = ts->m_id;
				ret = 0;
			}
		}
	}
	if (ret < 0 && tsRef.Get() != NULL) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		tsRef.Get()->Deactivate();
		mtx->Unlock();
	}
	return ret;
}

int npTrophyCoreGetTitleStatusForGame(SceUID pid, IPMI::Session *session, int handleId,
				      int titleSessionId, int contextId, int *outStatus)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
			}
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_mountSlot->EnsureOpen(handle);
				if (ret >= 0) {
					NpTrophyFlagArray gradeMasks[4];
					TrophyTitleStorage tempStorage(
						ts->m_userSession, &ce->m_contextObj->m_commId);
					ret = tempStorage.GetTitleStatusForGame(
						handle, &ce->m_contextObj->m_commId,
						ts->m_mountSlot->m_trpSource, outStatus,
						gradeMasks);
					if (ret >= 0)
						ret = ce->SetGradeMasks(gradeMasks);
					if (ret >= 0)
						ret = 0;
				}
			}
		}
	}
	return ret;
}

extern int npTrophyCheckNetSyncForSession(TrophyUserSession *session, TrophyHandle *handle,
					  bool *outNeeded);

int npTrophyCoreCheckNetSync(SceUID pid, IPMI::Session *session, int handleId,
			     int titleSessionId, uint64_t options, int *outNeeded)
{
	(void)options;
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyTitleSessionEntry *ts =
				static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
			TrophyHandleEntry *he =
				static_cast<TrophyHandleEntry *>(handleRef.Get());
			bool needed = false;
			ret = npTrophyCheckNetSyncForSession(
				ts->m_userSession,
				reinterpret_cast<TrophyHandle *>(he->m_handleObj),
				&needed);
			if (ret >= 0) {
				*outNeeded = needed ? 1 : 0;
				ret = 0;
			}
		}
	}
	return ret;
}

int npTrophyCoreInstallTitle(SceUID pid, IPMI::Session *session, int handleId,
			     int titleSessionId, int contextId, int *outPlatinumId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
			}
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
			if (ret >= 0)
				cli->CloseAllTitleStorages();
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (!ce->m_contextObj->HasCommSignature()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (ce->IsReady()) {
				ret = -2141907437; /* 0x80551613 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_mountSlot->EnsureOpen(handle);
				if (ret >= 0) {
					ret = ts->m_storageSlot->InstallTitle(
						ts->m_id, handle, ce->m_contextObj,
						ts->m_userSession,
						reinterpret_cast<TrophyConfSource *>(
							ts->m_mountSlot->m_trpSource),
						outPlatinumId);
					if (ret >= 0)
						ret = ce->MarkRegistered();
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreUpdateTitle(SceUID pid, IPMI::Session *session, int handleId,
			    int titleSessionId, int contextId, int *outPlatinumId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireTrpSlot(&ts, &ce->m_contextObj->m_commId);
			}
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
			if (ret >= 0)
				cli->CloseAllTitleStorages();
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (!ce->m_contextObj->HasCommSignature()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (ce->IsReady()) {
				ret = -2141907437; /* 0x80551613 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_mountSlot->EnsureOpen(handle);
				if (ret >= 0) {
					ret = ts->m_storageSlot->UpdateTitle(
						ts->m_id, handle, ce->m_contextObj,
						ts->m_userSession,
						reinterpret_cast<TrophyConfSource *>(
							ts->m_mountSlot->m_trpSource),
						outPlatinumId);
					if (ret >= 0)
						ret = ce->MarkRegistered();
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreSetupTitle(SceUID pid, IPMI::Session *session, int handleId,
			   int titleSessionId, int contextId, int *outPlatinumId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(contextId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (!ce->m_contextObj->HasCommSignature()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (ce->IsReady()) {
				ret = -2141907437; /* 0x80551613 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_mountSlot->EnsureOpen(handle);
				if (ret >= 0) {
					ret = ts->m_storageSlot->SetupTitle(
						ts->m_id, handle, ce->m_contextObj,
						ts->m_userSession);
					if (ret >= 0) {
						ret = ts->m_storageSlot->m_titleStorage
							      ->RegisterExistingContext(
								      handle, ce->m_contextObj,
								      reinterpret_cast<TrophyConfSource *>(
									      ts->m_mountSlot->m_trpSource),
								      ce->m_contextObj->m_lang,
								      outPlatinumId);
						if (ret >= 0)
							ret = ce->MarkRegistered();
					}
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreUnlockTrophy(SceUID pid, IPMI::Session *session, int handleId,
			     int titleSession, int ctxId, int trophyId, int *outPlatinumId,
			     NpTrophyGameDetails *outGameDetails,
			     NpTrophyDetails *outTrophyDetails,
			     NpTrophyDetails *outPlatinumDetails,
			     NpTrophyCommId *outCommId, int *ioUnlockedFlag)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(ctxId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSession, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (!ce->m_contextObj->HasCommSignature()) {
				ret = -2141907447; /* 0x80551609 */
			} else if (!ce->IsReady()) {
				ret = -2141907438; /* 0x80551612 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->SetupTitle(
					ts->m_id, handle, ce->m_contextObj, ts->m_userSession);
				if (ret >= 0) {
					TrophyTitleStorage *storage =
						ts->m_storageSlot->m_titleStorage;
					if ((*ioUnlockedFlag & 1) == 0) {
						ret = storage->UnlockTrophy(
							handle, ce->m_contextObj, trophyId,
							outPlatinumId);
						if (ret >= 0)
							*ioUnlockedFlag |= 1;
					}
					if (ret >= 0) {
						ce->m_contextObj->m_commId.CopyTo(outCommId);
						ret = ce->EnsureStorageConfHandle(handle, storage);
						if (ret >= 0) {
							TrophyConfHandle *conf =
								ce->m_contextObj->m_confHandle;
							ret = storage->ExtractTitleText(
								handle, conf, outGameDetails);
							if (ret >= 0) {
								ret = storage->ExtractTrophyText(
									handle, conf, trophyId,
									true, outTrophyDetails);
								if (ret >= 0 &&
								    *outPlatinumId != -1) {
									ret = storage->ExtractTrophyText(
										handle, conf,
										*outPlatinumId,
										true,
										outPlatinumDetails);
								}
							}
						}
					}
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreDebugUnlockTrophy(SceUID pid, IPMI::Session *session, int handleId,
				  int titleSession, int ctxId, const SceUInt64 *debugTarget,
				  int *outPlatinumId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(ctxId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSession, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->SetupTitle(
					ts->m_id, handle, ce->m_contextObj, ts->m_userSession);
				if (ret >= 0) {
					const TrophyDebugTrophyTarget *target =
						reinterpret_cast<const TrophyDebugTrophyTarget *>(
							debugTarget);
					ret = ts->m_storageSlot->m_titleStorage->DebugUnlock(
						handle, target, outPlatinumId);
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreDebugLockTrophy(SceUID pid, IPMI::Session *session, int handleId,
				int titleSession, int ctxId, const SceUInt64 *debugTarget,
				int *outPlatinumId)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophySmallPoolEntry> ctxRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindContextSlot(ctxId, ctxRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSession, tsRef.Addr(), false);
			if (ret >= 0) {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyContextEntry *ce =
					static_cast<TrophyContextEntry *>(ctxRef.Get());
				ret = cli->AcquireStorageSlot(&ts, &ce->m_contextObj->m_commId);
			}
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyContextEntry *ce =
				static_cast<TrophyContextEntry *>(ctxRef.Get());
			if (!ce->IsGameContext()) {
				ret = -2141907447; /* 0x80551609 */
			} else {
				TrophyTitleSessionEntry *ts =
					static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
				TrophyHandleEntry *he =
					static_cast<TrophyHandleEntry *>(handleRef.Get());
				TrophyHandle *handle =
					reinterpret_cast<TrophyHandle *>(he->m_handleObj);
				ret = ts->m_storageSlot->SetupTitle(
					ts->m_id, handle, ce->m_contextObj, ts->m_userSession);
				if (ret >= 0) {
					const TrophyDebugTrophyTarget *target =
						reinterpret_cast<const TrophyDebugTrophyTarget *>(
							debugTarget);
					ret = ts->m_storageSlot->m_titleStorage->DebugLock(
						handle, target, outPlatinumId);
				}
			}
		}
	}
	return ret;
}

int npTrophyCoreNetSyncTitles(SceUID pid, IPMI::Session *session, int handleId,
			      int titleSessionId, uint64_t options)
{
	TrophyPoolEntryRef<TrophyPoolEntry> handleRef;
	TrophyPoolEntryRef<TrophyTitleSessionEntryBase> tsRef;

	int ret = npTrophyCoreCheckInit();
	if (ret >= 0) {
		TrophyLwMutex *mtx = &g_trophyServiceMgr->m_mutex;
		mtx->Lock();
		TrophyClientSession *cli;
		ret = g_trophyServiceMgr->FindSession(&cli, pid, session);
		if (ret >= 0) {
			ret = cli->FindHandle(handleId, handleRef.Addr());
			if (ret >= 0)
				ret = cli->FindTitleSession(titleSessionId, tsRef.Addr(), false);
			if (ret >= 0)
				cli->CloseAllTitleStorages();
		}
		mtx->Unlock();

		if (ret >= 0) {
			TrophyTitleSessionEntry *ts =
				static_cast<TrophyTitleSessionEntry *>(tsRef.Get());
			TrophyHandleEntry *he =
				static_cast<TrophyHandleEntry *>(handleRef.Get());
			TrophyNetSync sync(ts->m_userSession);
			ret = sync.Run(reinterpret_cast<TrophyHandle *>(he->m_handleObj),
				       options);
		}
	}
	return ret;
}
