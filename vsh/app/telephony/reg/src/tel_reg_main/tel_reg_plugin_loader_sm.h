/*
 * SMC state machine for TelRegPluginLoader (TelRegPluginLoaderStateMachineSm).
 */
#ifndef VSH_APP_TELEPHONY_REG_TEL_REG_PLUGIN_LOADER_SM_H
#define VSH_APP_TELEPHONY_REG_TEL_REG_PLUGIN_LOADER_SM_H

#include "../../../common/include/statemap.h"

class TelRegPluginLoader;
class TelRegPluginLoaderStateMachineContext;

class TelRegPluginLoaderState : public statemap::State {
public:
	TelRegPluginLoaderState(const char *name, int stateId)
		: statemap::State(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderState() {}

	virtual void Entry(TelRegPluginLoaderStateMachineContext &) {}
	virtual void Exit(TelRegPluginLoaderStateMachineContext &) {}

	virtual void Loaded(TelRegPluginLoaderStateMachineContext &context);
	virtual void Resume(TelRegPluginLoaderStateMachineContext &context);
	virtual void StartLoad(TelRegPluginLoaderStateMachineContext &context);
	virtual void StartUnload(TelRegPluginLoaderStateMachineContext &context);
	virtual void Unloaded(TelRegPluginLoaderStateMachineContext &context);

protected:
	virtual void Default(TelRegPluginLoaderStateMachineContext &context);
};

class TelRegPluginLoaderStateMachineSm_Default : public TelRegPluginLoaderState {
public:
	TelRegPluginLoaderStateMachineSm_Default(const char *name, int stateId)
		: TelRegPluginLoaderState(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineSm_Default() {}
};

class TelRegPluginLoaderStateMachineSm_Unloaded : public TelRegPluginLoaderStateMachineSm_Default {
public:
	TelRegPluginLoaderStateMachineSm_Unloaded(const char *name, int stateId)
		: TelRegPluginLoaderStateMachineSm_Default(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineSm_Unloaded() {}

	virtual void Resume(TelRegPluginLoaderStateMachineContext &context);
	virtual void StartLoad(TelRegPluginLoaderStateMachineContext &context);
};

class TelRegPluginLoaderStateMachineSm_Loading : public TelRegPluginLoaderStateMachineSm_Default {
public:
	TelRegPluginLoaderStateMachineSm_Loading(const char *name, int stateId)
		: TelRegPluginLoaderStateMachineSm_Default(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineSm_Loading() {}

	virtual void Loaded(TelRegPluginLoaderStateMachineContext &context);
	virtual void Resume(TelRegPluginLoaderStateMachineContext &context);
};

class TelRegPluginLoaderStateMachineSm_Running : public TelRegPluginLoaderStateMachineSm_Default {
public:
	TelRegPluginLoaderStateMachineSm_Running(const char *name, int stateId)
		: TelRegPluginLoaderStateMachineSm_Default(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineSm_Running() {}

	virtual void Resume(TelRegPluginLoaderStateMachineContext &context);
	virtual void StartUnload(TelRegPluginLoaderStateMachineContext &context);
};

class TelRegPluginLoaderStateMachineSm_Unloading : public TelRegPluginLoaderStateMachineSm_Default {
public:
	TelRegPluginLoaderStateMachineSm_Unloading(const char *name, int stateId)
		: TelRegPluginLoaderStateMachineSm_Default(name, stateId)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineSm_Unloading() {}

	virtual void Resume(TelRegPluginLoaderStateMachineContext &context);
	virtual void Unloaded(TelRegPluginLoaderStateMachineContext &context);
};

class TelRegPluginLoaderStateMachineSm {
public:
	static TelRegPluginLoaderStateMachineSm_Unloaded Unloaded;
	static TelRegPluginLoaderStateMachineSm_Loading Loading;
	static TelRegPluginLoaderStateMachineSm_Running Running;
	static TelRegPluginLoaderStateMachineSm_Unloading Unloading;
};

class TelRegPluginLoaderStateMachineContext : public statemap::FSMContext {
public:
	explicit TelRegPluginLoaderStateMachineContext(TelRegPluginLoader &owner)
		: statemap::FSMContext(TelRegPluginLoaderStateMachineSm::Unloaded),
		  m_owner(&owner)
	{
	}
	virtual ~TelRegPluginLoaderStateMachineContext() {}

	virtual void enterStartState()
	{
		getState().Entry(*this);
	}

	TelRegPluginLoader &getOwner()
	{
		return *m_owner;
	}

	TelRegPluginLoaderState &getState()
	{
		return static_cast<TelRegPluginLoaderState &>(*m_state);
	}

	void Loaded()
	{
		setTransition("Loaded");
		getState().Loaded(*this);
		setTransition(NULL);
	}

	void Resume()
	{
		setTransition("Resume");
		getState().Resume(*this);
		setTransition(NULL);
	}

	void StartLoad()
	{
		setTransition("StartLoad");
		getState().StartLoad(*this);
		setTransition(NULL);
	}

	void StartUnload()
	{
		setTransition("StartUnload");
		getState().StartUnload(*this);
		setTransition(NULL);
	}

	void Unloaded()
	{
		setTransition("Unloaded");
		getState().Unloaded(*this);
		setTransition(NULL);
	}

private:
	TelRegPluginLoader *m_owner;
};

#endif
