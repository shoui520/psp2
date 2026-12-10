/*
 * BECore's component descriptors: the objects the player creates per component kind
 * (beCreateComponentDesc) before it builds the component graph, and the chain of descriptors a
 * graph is described by (BeComponentLink). Each descriptor holds its BeKind and the descriptor
 * upstream of it; linking two links points the downstream descriptor at the upstream one.
 *
 * The class, member, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_COMPONENT_DESC_H
#define BE_COMPONENT_DESC_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"

#define BE_COMPONENT_DESC_KIND	20000
#define BE_COMPONENT_LINK_KIND	90000

class BeComponentDesc : public BeNamedObject {
public:
	int m_kind;
	BeComponentDesc *m_upstream;
};

/* One link of a chain of descriptors. */
class BeComponentLink : public BeNamedObject {
public:
	/* The first link from this one on whose descriptor is of kind, or 0. */
	BeComponentLink *FindByKind(int kind);
	/* Makes next the following link; next's descriptor then takes this one's upstream. */
	void SetNext(BeComponentLink *next);
	/* Puts next after the last link of the chain. */
	void Append(BeComponentLink *next);
	BeComponentLink();

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_COMPONENT_LINK_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_COMPONENT_LINK_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	BeComponentDesc *m_desc;
	BeComponentLink *m_next;
};

/*
 * A new descriptor for a component of the given BeKind: the registered creator for the kind when
 * the host registered one, otherwise the player's own; 0 for a kind nobody describes.
 */
BeComponentDesc *beCreateComponentDesc(int kind);

#endif
