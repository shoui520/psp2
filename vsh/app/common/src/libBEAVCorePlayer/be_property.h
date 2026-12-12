/*
 * BECore's properties: the named, typed values the player's components describe their settings and
 * capabilities with ("ringbuf-size", "mportkind", ...), the property sets the components keep them
 * in ("propset"), and the spin-locked pointer array both are built on.
 *
 * The property and set strings are Sony's; the class, member and constant names are ours.
 * Concrete properties derive from BeProperty: their constructor sets m_name and their setters call
 * BeProperty::Set(name, kind, values, count).
 */
#ifndef BE_PROPERTY_H
#define BE_PROPERTY_H

#include <stdint.h>
#include <scetypes.h>
#include "be_object.h"
#include "be_mem.h"
#include "be_os.h"

#define BE_PROPERTY_INTERFACE_KIND	50000
#define BE_PROPERTY_SET_INTERFACE_KIND	60000

/* How many slots an array starts with and grows by. */
#define BE_ARRAY_DEFAULT_GROWTH		5

/*
 * A growable array of pointers whose accesses take a spin lock; the delete function, when set,
 * frees each item the array drops. A template in Sony's binary: each item type has its own vtable.
 */
template <typename T>
class BeArray : public BeNamedObject {
public:
	typedef void (*DeleteFunc)(T item);

	BeArray()
	{
		m_items = 0;
		m_growth = 0;
		m_deleteFunc = 0;
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
		beOsAtomicExchange32(&m_capacity, 0);
		beOsAtomicExchange32(&m_count, 0);
		beOsAtomicExchange32(&m_lock, 0);
	}

	virtual ~BeArray()
	{
		Term(m_deleteFunc != 0);
	}

	bool IsInitialized()
	{
		return m_items != 0;
	}

	int Count()
	{
		return beOsAtomicCompareAndSwap32(&m_count, 0, 0);
	}

	void Lock()
	{
		while (beOsAtomicCompareAndSwap32(&m_lock, 0, 1) == 1)
			beOsSleepUs(10);
	}

	void Unlock()
	{
		beOsAtomicCompareAndSwap32(&m_lock, 1, 0);
	}

	bool Init(int capacity, DeleteFunc deleteFunc)
	{
		if (m_items != 0)
			return false;
		m_items = (T *)beMalloc(capacity * sizeof(T));
		if (m_items == 0)
			return false;
		Lock();
		g_beClibMemset(m_items, 0, capacity * sizeof(T));
		beOsAtomicExchange32(&m_capacity, capacity);
		m_growth = capacity;
		beOsAtomicExchange32(&m_count, 0);
		m_deleteFunc = deleteFunc;
		Unlock();
		return true;
	}

	/* Drops every item; deleteItems passes each to the delete function first. */
	void RemoveAll(bool deleteItems)
	{
		int count;
		int index;

		Lock();
		count = beOsAtomicExchange32(&m_count, 0);
		if (deleteItems && m_deleteFunc != 0 && count > 0) {
			for (index = 0; index < count; index++)
				m_deleteFunc(m_items[index]);
		}
		g_beClibMemset(m_items, 0, m_capacity * sizeof(T));
		Unlock();
	}

	void Empty()
	{
		if (m_items != 0)
			RemoveAll(true);
	}

	void Term(bool deleteItems)
	{
		if (m_items == 0)
			return;
		RemoveAll(deleteItems);
		beOsAtomicExchange32(&m_capacity, 0);
		Lock();
		m_growth = 0;
		if (m_items != 0) {
			beFree(m_items);
			m_items = 0;
		}
		m_deleteFunc = 0;
		Unlock();
	}

	T Get(int index)
	{
		T item = 0;

		Lock();
		if (index < Count() && index >= 0 && m_items != 0)
			item = m_items[index];
		Unlock();
		return item;
	}

	bool Add(T item)
	{
		return SetAt(Count(), item);
	}

	/* Puts item in the slot at index, which may be the one after the last; false past that. */
	bool SetAt(int index, T item)
	{
		Lock();
		if (index > Count() || m_items == 0) {
			Unlock();
			return false;
		}
		if (index == Count()) {
			if (Count() >= (int)beOsAtomicCompareAndSwap32(&m_capacity, 0, 0)) {
				int oldCapacity = beOsAtomicCompareAndSwap32(&m_capacity, 0, 0);
				int newCapacity = oldCapacity + m_growth;
				T *items = (T *)beMalloc(newCapacity * sizeof(T));
				T *oldItems = m_items;
				int copied;

				if (items == 0) {
					Unlock();
					return false;
				}
				g_beClibMemset(items, 0, newCapacity * sizeof(T));
				for (copied = 0; copied < oldCapacity; copied++)
					items[copied] = oldItems[copied];
				m_items = items;
				beOsAtomicExchange32(&m_capacity, newCapacity);
				beFree(oldItems);
			}
			if (index == Count())
				beOsAtomicIncrement32(&m_count);
		}
		m_items[index] = item;
		Unlock();
		return true;
	}

	/* Puts item before the one at index, moving the items from there on up; false past the end. */
	bool Insert(int index, T item)
	{
		int count;

		Lock();
		count = Count();
		if (count < index || m_items == 0) {
			Unlock();
			return false;
		}
		if (count == index) {
			Unlock();
			return SetAt(index, item);
		}
		if (count + 1 >= (int)m_capacity) {
			int oldCapacity = beOsAtomicCompareAndSwap32(&m_capacity, 0, 0);
			int newCapacity = oldCapacity + m_growth;
			T *items = (T *)beMalloc(newCapacity * sizeof(T));
			T *oldItems = m_items;
			int copied;

			if (items == 0) {
				Unlock();
				return false;
			}
			g_beClibMemset(items, 0, newCapacity * sizeof(T));
			for (copied = 0; copied < oldCapacity; copied++)
				items[copied] = oldItems[copied];
			m_items = items;
			beOsAtomicExchange32(&m_capacity, newCapacity);
			beFree(oldItems);
		}
		g_beClibMemmove(&m_items[index + 1], &m_items[index], (count - index) * sizeof(T));
		m_items[index] = item;
		beOsAtomicIncrement32(&m_count);
		Unlock();
		return true;
	}

	/* The index of item, searching from the front; -1 when the array lacks it. */
	int Find(T item)
	{
		T *items;
		int index;
		int count;

		Lock();
		if (m_items == 0 || item == 0) {
			Unlock();
			return -1;
		}
		count = Count();
		items = m_items;
		for (index = 0; index < count; index++) {
			if (item == items[index]) {
				Unlock();
				return index;
			}
		}
		Unlock();
		return -1;
	}

	/* The index of item, searching from both ends at once; -1 when the array lacks it. */
	int IndexOf(T item)
	{
		T *items;
		int index;
		int last;
		int count;

		Lock();
		if (m_items == 0 || item == 0) {
			Unlock();
			return -1;
		}
		count = Count();
		items = m_items;
		last = count - 1;
		for (index = 0; index < count; index++, last--) {
			if (index > last)
				break;
			if (item == items[index]) {
				Unlock();
				return index;
			}
			if (item == items[last]) {
				Unlock();
				return last;
			}
		}
		Unlock();
		return -1;
	}

	/* Drops item, passing it to the delete function when deleteItem is set, and closes the gap. */
	bool Remove(T item, bool deleteItem)
	{
		bool removed = false;
		int index;
		int count;

		if (m_items == 0)
			return false;
		index = IndexOf(item);
		if (index >= 0)
			removed = true;
		Lock();
		count = Count();
		if (removed) {
			if (deleteItem && m_deleteFunc != 0)
				m_deleteFunc(m_items[index]);
			g_beClibMemmove(&m_items[index], &m_items[index + 1], (count - index - 1) * sizeof(T));
			beOsAtomicDecrement32(&m_count);
			m_items[count - 1] = 0;
		}
		Unlock();
		return removed;
	}

	/* The last item, left in the array; 0 when it is empty. */
	T Last()
	{
		T item = 0;

		Lock();
		if (Count() > 0 && m_items != 0)
			item = m_items[Count() - 1];
		Unlock();
		return item;
	}

	/* Takes the last item out of the array; 0 when it is empty. */
	T RemoveLast()
	{
		T item = 0;
		int count;

		Lock();
		count = Count();
		if (count > 0 && m_items != 0) {
			item = m_items[count - 1];
			beOsAtomicDecrement32(&m_count);
			m_items[count - 1] = 0;
		}
		Unlock();
		return item;
	}

	/* Takes the first item out of the array and moves the rest down; 0 when it is empty. */
	T RemoveFirst()
	{
		T item = 0;
		int count;

		Lock();
		count = Count();
		if (count > 0 && m_items != 0) {
			item = m_items[0];
			g_beClibMemmove(m_items, &m_items[1], (count - 1) * sizeof(T));
			beOsAtomicDecrement32(&m_count);
			m_items[count - 1] = 0;
		}
		Unlock();
		return item;
	}

	T *m_items;
	volatile uint32_t m_capacity;
	volatile uint32_t m_count;
	volatile uint32_t m_lock;
	int m_growth;
	DeleteFunc m_deleteFunc;
};

/* A property value's type. */
enum BePropertyType {
	BE_PROPERTY_TYPE_UINT8 = 1,
	BE_PROPERTY_TYPE_INT8 = 2,
	BE_PROPERTY_TYPE_UINT16 = 3,
	BE_PROPERTY_TYPE_INT16 = 4,
	BE_PROPERTY_TYPE_UINT32 = 5,
	BE_PROPERTY_TYPE_INT32 = 6,
	BE_PROPERTY_TYPE_UINT64 = 7,
	BE_PROPERTY_TYPE_INT64 = 8,
	BE_PROPERTY_TYPE_FLOAT = 9,
	BE_PROPERTY_TYPE_DOUBLE = 10,
	BE_PROPERTY_TYPE_STRING = 11,
	BE_PROPERTY_TYPE_NONE = 12,		/* a flag: the property is present */
	BE_PROPERTY_TYPE_BINARY = 13,
	BE_PROPERTY_TYPE_OBJECT = 100		/* a property owned by the value */
};

/* What a property's values describe. */
enum BePropertyKind {
	BE_PROPERTY_KIND_NONE = 0,
	BE_PROPERTY_KIND_VALUE = 1,		/* one value */
	BE_PROPERTY_KIND_MAX = 2,		/* one upper bound */
	BE_PROPERTY_KIND_MIN = 3,		/* one lower bound */
	BE_PROPERTY_KIND_RANGE = 4,		/* minimum and maximum */
	BE_PROPERTY_KIND_RANGE_REVERSED = 5,	/* maximum and minimum */
	BE_PROPERTY_KIND_LIST = 6		/* any number of values */
};

class BeProperty;

typedef struct BePropertyValue {
	uint8_t type;
	union {
		uint8_t uint8Value;
		int8_t int8Value;
		uint16_t uint16Value;
		int16_t int16Value;
		uint32_t uint32Value;
		int32_t int32Value;
		uint64_t uint64Value;
		int64_t int64Value;
		float floatValue;
		double doubleValue;
		char *string;
		struct {
			SceSize size;
			void *data;
		} binary;
		BeProperty *object;
	} value;
} BePropertyValue;

class BeProperty : public BeNamedObject {
public:
	BeProperty();
	void Clear();
	virtual ~BeProperty();
	static void FreeValue(BePropertyValue *value);
	bool CopyValue(BePropertyValue *destination, const BePropertyValue *source);
	bool AddValue(BePropertyValue value);
	BePropertyValue *GetValue(int index);

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PROPERTY_INTERFACE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PROPERTY_INTERFACE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	/* A new, empty property of the same class. */
	virtual BeProperty *Create()
	{
		return new BeProperty;
	}

	virtual bool Copy(BeProperty *source);
	bool Set(const char *name, uint8_t kind, const BePropertyValue *values, int count);

	const char *GetName()
	{
		return m_name;
	}

	uint8_t GetKind()
	{
		return m_kind;
	}

	int GetValueCount()
	{
		return m_values.Count();
	}

	/* Whether other carries this property's name. */
	bool IsSameName(BeProperty *other)
	{
		SceSize length;

		if (this == 0 || other == 0)
			return false;
		length = g_beClibStrlen(m_name);
		if (g_beClibStrlen(other->m_name) != length)
			return false;
		if (g_beClibStrncmp(m_name, other->m_name, length) != 0)
			return false;
		return true;
	}

	/* Whether the property has a name, a kind and as many values as the kind takes. */
	bool IsValid()
	{
		int required;
		int index;

		if (m_name == 0 || g_beClibStrlen(m_name) == 0)
			return false;
		switch (m_kind) {
		case BE_PROPERTY_KIND_VALUE:
		case BE_PROPERTY_KIND_MAX:
		case BE_PROPERTY_KIND_MIN:
		case BE_PROPERTY_KIND_RANGE:
		case BE_PROPERTY_KIND_RANGE_REVERSED:
		case BE_PROPERTY_KIND_LIST:
			break;
		default:
			return false;
		}
		if (!m_values.IsInitialized())
			return false;
		switch (m_kind) {
		case BE_PROPERTY_KIND_VALUE:
		case BE_PROPERTY_KIND_MAX:
		case BE_PROPERTY_KIND_MIN:
			required = 1;
			break;
		case BE_PROPERTY_KIND_RANGE:
		case BE_PROPERTY_KIND_RANGE_REVERSED:
			required = 2;
			break;
		case BE_PROPERTY_KIND_LIST:
			required = 0;
			break;
		default:
			return false;
		}
		if (required == 0 && m_values.Count() == 0)
			return false;
		if (required != 0 && required != m_values.Count())
			return false;
		for (index = 0; index < m_values.Count(); index++) {
			if (m_values.Get(index) == 0)
				return false;
		}
		return true;
	}

	/* Whether other's values satisfy this property's (both must be valid and share a name). */
	virtual bool Accepts(BeProperty *other)
	{
		int matched;
		int index;
		bool found;

		if (!other->IsSameName(this))
			return false;
		if (!IsValid() || !other->IsValid())
			return false;
		switch (m_kind) {
		case BE_PROPERTY_KIND_VALUE:
			if (other->m_kind != BE_PROPERTY_KIND_VALUE)
				return false;
			return IsEqualValue(GetValue(0), other->GetValue(0));
		case BE_PROPERTY_KIND_MAX:
			switch (other->m_kind) {
			case BE_PROPERTY_KIND_VALUE:
			case BE_PROPERTY_KIND_MAX:
			case BE_PROPERTY_KIND_RANGE_REVERSED:
				return IsGreaterOrEqualValue(GetValue(0), other->GetValue(0));
			case BE_PROPERTY_KIND_RANGE:
				return IsGreaterOrEqualValue(GetValue(0), other->GetValue(1));
			default:
				return false;
			}
		case BE_PROPERTY_KIND_MIN:
			switch (other->m_kind) {
			case BE_PROPERTY_KIND_VALUE:
			case BE_PROPERTY_KIND_MIN:
			case BE_PROPERTY_KIND_RANGE:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(0));
			case BE_PROPERTY_KIND_RANGE_REVERSED:
				return IsGreaterOrEqualValue(other->GetValue(1), GetValue(0));
			default:
				return false;
			}
		case BE_PROPERTY_KIND_RANGE:
			switch (other->m_kind) {
			case BE_PROPERTY_KIND_VALUE:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(0)) &&
					IsGreaterOrEqualValue(GetValue(1), other->GetValue(0));
			case BE_PROPERTY_KIND_RANGE:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(0)) &&
					IsGreaterOrEqualValue(GetValue(1), other->GetValue(1));
			case BE_PROPERTY_KIND_RANGE_REVERSED:
				return IsGreaterOrEqualValue(other->GetValue(1), GetValue(0)) &&
					IsGreaterOrEqualValue(GetValue(1), other->GetValue(0));
			default:
				return false;
			}
		case BE_PROPERTY_KIND_RANGE_REVERSED:
			switch (other->m_kind) {
			case BE_PROPERTY_KIND_VALUE:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(1)) &&
					IsGreaterOrEqualValue(GetValue(0), other->GetValue(0));
			case BE_PROPERTY_KIND_RANGE:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(1)) &&
					IsGreaterOrEqualValue(GetValue(0), other->GetValue(1));
			case BE_PROPERTY_KIND_RANGE_REVERSED:
				return IsGreaterOrEqualValue(other->GetValue(0), GetValue(1)) &&
					IsGreaterOrEqualValue(GetValue(0), other->GetValue(1));
			default:
				return false;
			}
		case BE_PROPERTY_KIND_LIST:
			if (other->m_kind != BE_PROPERTY_KIND_VALUE && other->m_kind != BE_PROPERTY_KIND_LIST)
				return false;
			for (matched = 0; matched < other->m_values.Count(); matched++) {
				found = false;
				for (index = 0; index < m_values.Count(); index++) {
					if (IsEqualValue(m_values.Get(index), other->GetValue(matched)) == true) {
						found = true;
						break;
					}
				}
				if (!found)
					return false;
			}
			return true;
		default:
			return false;
		}
	}

	/* Whether this property's values satisfy other's. */
	virtual bool Matches(BeProperty *other)
	{
		if (other == 0)
			return false;
		return other->Accepts(this);
	}

	virtual bool IsEqualValue(const BePropertyValue *left, const BePropertyValue *right)
	{
		bool equal;

		if (left->type != right->type)
			return false;
		switch (left->type) {
		case BE_PROPERTY_TYPE_UINT8:
			return left->value.uint8Value == right->value.uint8Value;
		case BE_PROPERTY_TYPE_INT8:
			return left->value.int8Value == right->value.int8Value;
		case BE_PROPERTY_TYPE_UINT16:
			return left->value.uint16Value == right->value.uint16Value;
		case BE_PROPERTY_TYPE_INT16:
			return left->value.int16Value == right->value.int16Value;
		case BE_PROPERTY_TYPE_UINT32:
			return left->value.uint32Value == right->value.uint32Value;
		case BE_PROPERTY_TYPE_INT32:
			return left->value.int32Value == right->value.int32Value;
		case BE_PROPERTY_TYPE_UINT64:
			return left->value.uint64Value == right->value.uint64Value;
		case BE_PROPERTY_TYPE_INT64:
			return left->value.int64Value == right->value.int64Value;
		case BE_PROPERTY_TYPE_FLOAT:
			return left->value.floatValue == right->value.floatValue;
		case BE_PROPERTY_TYPE_DOUBLE:
			return left->value.doubleValue == right->value.doubleValue;
		case BE_PROPERTY_TYPE_STRING:
			return IsEqualString(left, right);
		case BE_PROPERTY_TYPE_NONE:
			return true;
		case BE_PROPERTY_TYPE_BINARY:
			return IsEqualBinary(left, right);
		case BE_PROPERTY_TYPE_OBJECT:
			equal = false;
			if (left->value.object != 0 && right->value.object != 0 &&
			    left->value.object->Accepts(right->value.object))
				equal = right->value.object->Accepts(left->value.object) != false;
			return equal;
		default:
			return false;
		}
	}

	virtual bool IsGreaterOrEqualValue(const BePropertyValue *left, const BePropertyValue *right)
	{
		bool equal;

		if (left->type != right->type)
			return false;
		switch (left->type) {
		case BE_PROPERTY_TYPE_UINT8:
			return left->value.uint8Value >= right->value.uint8Value;
		case BE_PROPERTY_TYPE_INT8:
			return left->value.int8Value >= right->value.int8Value;
		case BE_PROPERTY_TYPE_UINT16:
			return left->value.uint16Value >= right->value.uint16Value;
		case BE_PROPERTY_TYPE_INT16:
			return left->value.int16Value >= right->value.int16Value;
		case BE_PROPERTY_TYPE_UINT32:
			return left->value.uint32Value >= right->value.uint32Value;
		case BE_PROPERTY_TYPE_INT32:
			return left->value.int32Value >= right->value.int32Value;
		case BE_PROPERTY_TYPE_UINT64:
			return left->value.uint64Value >= right->value.uint64Value;
		case BE_PROPERTY_TYPE_INT64:
			return left->value.int64Value >= right->value.int64Value;
		case BE_PROPERTY_TYPE_FLOAT:
			return left->value.floatValue >= right->value.floatValue;
		case BE_PROPERTY_TYPE_DOUBLE:
			return left->value.doubleValue >= right->value.doubleValue;
		case BE_PROPERTY_TYPE_STRING:
			return IsEqualString(left, right);
		case BE_PROPERTY_TYPE_NONE:
			return true;
		case BE_PROPERTY_TYPE_BINARY:
			return IsEqualBinary(left, right);
		case BE_PROPERTY_TYPE_OBJECT:
			equal = false;
			if (left->value.object != 0 && right->value.object != 0 &&
			    left->value.object->Accepts(right->value.object))
				equal = right->value.object->Accepts(left->value.object) != false;
			return equal;
		default:
			return false;
		}
	}

protected:
	static bool IsEqualString(const BePropertyValue *left, const BePropertyValue *right)
	{
		bool equal = false;

		if (g_beClibStrlen(left->value.string) == g_beClibStrlen(right->value.string))
			equal = g_beClibStrncmp(left->value.string, right->value.string,
				g_beClibStrlen(left->value.string)) == 0;
		return equal;
	}

	/* Sony compares the left value's bytes with themselves. */
	static bool IsEqualBinary(const BePropertyValue *left, const BePropertyValue *right)
	{
		bool equal = false;

		if (left->value.binary.size == right->value.binary.size)
			equal = g_beClibMemcmp(left->value.binary.data, left->value.binary.data,
				left->value.binary.size) == 0;
		return equal;
	}

	const char *m_name;
	uint8_t m_kind;
	BeArray<BePropertyValue *> m_values;
};

class BePropertySet : public BeNamedObject {
public:
	BePropertySet();
	void Clear();
	virtual ~BePropertySet();
	bool Init();
	BeProperty *Find(const char *name);
	bool Add(BeProperty *property);
	BeProperty *Get(int index);
	bool Accepts(BeProperty *property);
	int Count();
	bool AcceptsAll(BePropertySet *set);
	bool MatchesNone(BePropertySet *set);
	bool CopyTo(BePropertySet *destination);

	static int GetVersion()
	{
		return 1;
	}

	static bool IsKindOf(int kind)
	{
		return kind == BE_PROPERTY_SET_INTERFACE_KIND;
	}

	virtual bool GetInterface(BeInterface *iface)
	{
		if (this == 0 || iface == 0)
			return false;
		iface->object = this;
		iface->kind = BE_PROPERTY_SET_INTERFACE_KIND;
		iface->getVersion = GetVersion;
		iface->isKindOf = IsKindOf;
		return true;
	}

	static void DeleteProperty(BeProperty *property)
	{
		if (property != 0)
			delete property;
	}

private:
	BeArray<BeProperty *> m_properties;
};

/* A component thread's priority ("thread-prio"). */
class BeThreadPrioProperty : public BeProperty {
public:
	BeThreadPrioProperty()
	{
		m_name = "thread-prio";
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeThreadPrioProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeThreadPrioProperty;
	}
};

/* A component thread's stack size ("thread-stacksize"). */
class BeThreadStackSizeProperty : public BeProperty {
public:
	BeThreadStackSizeProperty()
	{
		m_name = "thread-stacksize";
		g_beClibMemset(m_objectName, 0, sizeof(m_objectName));
	}

	virtual ~BeThreadStackSizeProperty()
	{
		Clear();
	}

	virtual BeProperty *Create()
	{
		return new BeThreadStackSizeProperty;
	}
};

#endif
