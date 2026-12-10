/*
 * The access-unit manager's properties: its accumulation and buffering policies and the id and
 * stream kind of its output port. The strings are Sony's; the class names are ours.
 */
#ifndef BE_AUMAN_PROPERTY_H
#define BE_AUMAN_PROPERTY_H

#include "be_property.h"

/* Whether the manager accumulates access units ("auman-policy-au-accumulate"). */
class BeAumanPolicyAuAccumulateProperty : public BeProperty {
public:
	BeAumanPolicyAuAccumulateProperty();
	bool SetSupported();
	bool Set(uint32_t accumulate);

	virtual ~BeAumanPolicyAuAccumulateProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanPolicyAuAccumulateProperty;
	}
};

/* The time gap accumulation allows ("auman-policy-au-accumulate-time-gap"); never 0. */
class BeAumanPolicyAuAccumulateTimeGapProperty : public BeProperty {
public:
	BeAumanPolicyAuAccumulateTimeGapProperty();
	bool SetSupported();
	bool Set(uint32_t gap);

	virtual ~BeAumanPolicyAuAccumulateTimeGapProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanPolicyAuAccumulateTimeGapProperty;
	}
};

/* Whether the manager buffers access units ("auman-policy-au-buffering"). */
class BeAumanPolicyAuBufferingProperty : public BeProperty {
public:
	BeAumanPolicyAuBufferingProperty();
	bool SetSupported();
	bool Set(uint32_t buffering);

	virtual ~BeAumanPolicyAuBufferingProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanPolicyAuBufferingProperty;
	}
};

/* How much the manager buffers ("auman-policy-au-buffering-val"). */
class BeAumanPolicyAuBufferingValProperty : public BeProperty {
public:
	BeAumanPolicyAuBufferingValProperty();
	bool SetSupported();
	bool Set(uint32_t value);

	virtual ~BeAumanPolicyAuBufferingValProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanPolicyAuBufferingValProperty;
	}
};

/* The output port's id ("auman-outport-id"). */
class BeAumanOutportIdProperty : public BeProperty {
public:
	BeAumanOutportIdProperty();
	bool SetSupported();
	bool Set(uint32_t id);

	virtual ~BeAumanOutportIdProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanOutportIdProperty;
	}
};

/* The output port's stream kind ("auman-outport-streamkind"). */
class BeAumanOutportStreamKindProperty : public BeProperty {
public:
	BeAumanOutportStreamKindProperty();
	bool SetSupported();
	bool Set(int32_t kind);

	virtual ~BeAumanOutportStreamKindProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeAumanOutportStreamKindProperty;
	}
};

#endif
