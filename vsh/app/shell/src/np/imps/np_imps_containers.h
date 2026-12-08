/*
 * np_imps_containers.h: SceNpImps red-black tree map, set, and circular doubly-linked
 * list templates matching paf::_Tree / paf::list node layouts with per-subsystem
 * custom allocators (npImpsUtilMalloc/Free and npImpsSvcMalloc/Free).
 */
#ifndef SHELL_NP_IMPS_CONTAINERS_H
#define SHELL_NP_IMPS_CONTAINERS_H

#include <stddef.h>
#include <scetypes.h>
#include <std/new>
#include <std/utility>
#include <std/functional>
#include <common/ref_obj.h>

extern void *npImpsUtilMalloc(SceSize size);
extern void npImpsUtilFree(void *ptr);
extern void *npImpsSvcMalloc(SceSize size);
extern void npImpsSvcFree(void *ptr);
extern void *npImpsCacheMalloc(SceSize size);
extern void npImpsCacheFree(void *ptr);

struct NpImpsUtilAlloc {
	static inline void *Allocate(SceSize size) { return npImpsUtilMalloc(size); }
	static inline void Deallocate(void *ptr) { npImpsUtilFree(ptr); }
};

struct NpImpsSvcAlloc {
	static inline void *Allocate(SceSize size) { return npImpsSvcMalloc(size); }
	static inline void Deallocate(void *ptr) { npImpsSvcFree(ptr); }
};

struct NpImpsCacheAlloc {
	static inline void *Allocate(SceSize size) { return npImpsCacheMalloc(size); }
	static inline void Deallocate(void *ptr) { npImpsCacheFree(ptr); }
};

/* Intrusive reference-counted pointer over paf::common::RefObj subclasses (4 bytes) */
template<class T>
class NpImpsRefPtr {
public:
	NpImpsRefPtr(T *ptr = NULL) : m_ptr(ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	NpImpsRefPtr(const NpImpsRefPtr &other) : m_ptr(other.m_ptr)
	{
		if (m_ptr != NULL)
			m_ptr->AddRef();
	}

	~NpImpsRefPtr()
	{
		if (m_ptr != NULL)
			m_ptr->Release();
	}

	NpImpsRefPtr &operator=(const NpImpsRefPtr &other)
	{
		if (m_ptr != other.m_ptr) {
			if (m_ptr != NULL)
				m_ptr->Release();
			m_ptr = other.m_ptr;
			if (m_ptr != NULL)
				m_ptr->AddRef();
		}
		return *this;
	}

	T *Get() const { return m_ptr; }
	T *operator->() const { return m_ptr; }
	T *m_ptr;
};

/*
 * Size-parameterized RB-tree rebalance/fixup core so identically sized node layouts
 * produce byte-exact Rebalance / EraseFixup matching paf::_Tree (0x813FCDD4,
 * 0x813FD07C, 0x813FF1E0, 0x813FF4E4, 0x8140D9DC, 0x8140DCDC, 0x814261D4, 0x8142646C).
 */
template<size_t ValWords>
class NpImpsRbTreeCore {
public:
	typedef size_t size_type;

	enum Color {
		kBlack = 0,
		kRed = 1
	};

	struct CoreNode {
		CoreNode *parent;
		CoreNode *left;
		CoreNode *right;
		SceUInt32 payload[ValWords];
		char color;
		char isnil;
	};

	void LrotateCore(CoreNode *where)
	{
		if (coreHead == NULL)
			return;
		CoreNode *node = where->right;
		where->right = node->left;
		if (!node->left->isnil)
			node->left->parent = where;
		node->parent = where->parent;
		if (where->parent->isnil)
			coreHead->parent = node;
		else if (where == where->parent->left)
			where->parent->left = node;
		else
			where->parent->right = node;
		node->left = where;
		where->parent = node;
	}

	void RrotateCore(CoreNode *where)
	{
		if (coreHead == NULL)
			return;
		CoreNode *node = where->left;
		where->left = node->right;
		if (!node->right->isnil)
			node->right->parent = where;
		node->parent = where->parent;
		if (where->parent->isnil)
			coreHead->parent = node;
		else if (where == where->parent->right)
			where->parent->right = node;
		else
			where->parent->left = node;
		node->right = where;
		where->parent = node;
	}

	void Rebalance(CoreNode *node);
	void EraseFixup(CoreNode *fixnode, CoreNode *fixnodeparent);

	CoreNode *coreHead;
	size_type count;
	void *allocCookie;
};

template<size_t ValWords>
void NpImpsRbTreeCore<ValWords>::Rebalance(CoreNode *node)
{
	if (coreHead == NULL)
		return;
	node->color = kRed;
	while (node != coreHead->parent && node->parent->color != kBlack) {
		if (node->parent == node->parent->parent->left) {
			CoreNode *uncle = node->parent->parent->right;
			if (uncle->color != kBlack) {
				node->parent->color = kBlack;
				uncle->color = kBlack;
				node->parent->parent->color = kRed;
				node = node->parent->parent;
			} else {
				if (node == node->parent->right) {
					node = node->parent;
					LrotateCore(node);
				}
				node->parent->color = kBlack;
				node->parent->parent->color = kRed;
				RrotateCore(node->parent->parent);
			}
		} else {
			CoreNode *uncle = node->parent->parent->left;
			if (uncle->color != kBlack) {
				node->parent->color = kBlack;
				uncle->color = kBlack;
				node->parent->parent->color = kRed;
				node = node->parent->parent;
			} else {
				if (node == node->parent->left) {
					node = node->parent;
					RrotateCore(node);
				}
				node->parent->color = kBlack;
				node->parent->parent->color = kRed;
				LrotateCore(node->parent->parent);
			}
		}
	}
	coreHead->parent->color = kBlack;
}

template<size_t ValWords>
void NpImpsRbTreeCore<ValWords>::EraseFixup(CoreNode *fixnode, CoreNode *fixnodeparent)
{
	if (coreHead == NULL)
		return;
	while (!fixnodeparent->isnil && fixnode->color == kBlack) {
		if (fixnode == fixnodeparent->left) {
			CoreNode *sib = fixnodeparent->right;
			if (sib->color != kBlack) {
				sib->color = kBlack;
				fixnodeparent->color = kRed;
				LrotateCore(fixnodeparent);
				sib = fixnodeparent->right;
			}
			if (sib->left->color == kBlack && sib->right->color == kBlack) {
				sib->color = kRed;
				fixnode = fixnodeparent;
			} else {
				if (sib->right->color == kBlack) {
					sib->left->color = kBlack;
					sib->color = kRed;
					RrotateCore(sib);
					sib = fixnodeparent->right;
				}
				sib->color = fixnodeparent->color;
				fixnodeparent->color = kBlack;
				sib->right->color = kBlack;
				LrotateCore(fixnodeparent);
				fixnode = coreHead->parent;
			}
		} else {
			CoreNode *sib = fixnodeparent->left;
			if (sib->color != kBlack) {
				sib->color = kBlack;
				fixnodeparent->color = kRed;
				RrotateCore(fixnodeparent);
				sib = fixnodeparent->left;
			}
			if (sib->left->color == kBlack && sib->right->color == kBlack) {
				sib->color = kRed;
				fixnode = fixnodeparent;
			} else {
				if (sib->left->color == kBlack) {
					sib->right->color = kBlack;
					sib->color = kRed;
					LrotateCore(sib);
					sib = fixnodeparent->left;
				}
				sib->color = fixnodeparent->color;
				fixnodeparent->color = kBlack;
				sib->left->color = kBlack;
				RrotateCore(fixnodeparent);
				fixnode = coreHead->parent;
			}
		}
		fixnodeparent = fixnode->parent;
	}
	fixnode->color = kBlack;
}

/* Red-black tree map matching paf::_Tree binary layout with custom allocator */
template<class Key, class Val, class Alloc, class Compare = paf::less<Key> >
class NpImpsMap : public NpImpsRbTreeCore<(sizeof(paf::pair<Key, Val>) + 3) / 4> {
public:
	typedef NpImpsRbTreeCore<(sizeof(paf::pair<Key, Val>) + 3) / 4> CoreBase;
	typedef typename CoreBase::CoreNode CoreNode;
	typedef Key key_type;
	typedef Val mapped_type;
	typedef paf::pair<Key, Val> value_type;
	typedef Compare key_compare;
	typedef size_t size_type;

	struct Node {
		Node(Node *p, Node *l, Node *r, const value_type &v)
			: parent(p), left(l), right(r), value(v)
		{
			isnil = false;
			color = CoreBase::kRed;
		}

		Node(Node *p, Node *l, Node *r, const value_type &v, char c)
			: parent(p), left(l), right(r), value(v), color(c), isnil(false)
		{
		}

		Node *parent;
		Node *left;
		Node *right;
		value_type value;
		char color;
		char isnil;
	};

	class iterator {
	public:
		iterator(Node *where = NULL) : node(where) {}
		iterator(const iterator &other) : node(other.node) {}
		iterator &operator=(const iterator &other)
		{
			node = other.node;
			return *this;
		}

		value_type &operator*() const { return node->value; }
		value_type *operator->() const { return &node->value; }

		iterator &operator++()
		{
			if (node != NULL) {
				if (!node->right->isnil) {
					Node *n = node->right;
					while (!n->left->isnil)
						n = n->left;
					node = n;
				} else {
					Node *parent;
					while (!(parent = node->parent)->isnil && parent->left != node)
						node = parent;
					node = parent;
				}
			}
			return *this;
		}

		iterator operator++(int)
		{
			iterator tmp = *this;
			++*this;
			return tmp;
		}

		bool operator==(const iterator &other) const { return node == other.node; }
		bool operator!=(const iterator &other) const { return node != other.node; }

		Node *node;
	};

	Node *GetHead() const { return reinterpret_cast<Node *>(this->coreHead); }
	void SetHead(Node *n) { this->coreHead = reinterpret_cast<CoreNode *>(n); }

	NpImpsMap()
	{
		this->count = 0;
		Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
		SetHead(node);
		if (node != NULL) {
			node->parent = node;
			node->left = node;
			node->right = node;
			node->color = CoreBase::kBlack;
			GetHead()->isnil = true;
		}
	}

	NpImpsMap(const NpImpsMap &src);

	NpImpsMap &operator=(const NpImpsMap &right)
	{
		NpImpsMap copy(right);
		swap(copy);
		return *this;
	}

	void swap(NpImpsMap &right)
	{
		CoreNode *tmpHead = this->coreHead;
		this->coreHead = right.coreHead;
		right.coreHead = tmpHead;
		size_type tmpCount = this->count;
		this->count = right.count;
		right.count = tmpCount;
	}

	~NpImpsMap()
	{
		Tidy();
		Node *h = GetHead();
		if (h != NULL)
			Alloc::Deallocate(h);
		SetHead(reinterpret_cast<Node *>(-1));
		this->count = static_cast<size_type>(-1);
	}

	iterator begin() { return iterator(GetHead() != NULL ? GetHead()->left : NULL); }
	iterator begin() const { return iterator(GetHead() != NULL ? GetHead()->left : NULL); }
	iterator end() { return iterator(GetHead()); }
	iterator end() const { return iterator(GetHead()); }
	size_type size() const { return this->count; }
	bool empty() const { return this->count == 0; }

	paf::pair<iterator, bool> insert(const value_type &val)
	{
		bool inserted = false;
		Node *node = InsertNode(val, &inserted);
		return paf::pair<iterator, bool>(iterator(node), inserted);
	}

	mapped_type &operator[](const key_type &key)
	{
		return InsertNode(value_type(key, mapped_type()), NULL)->value.second;
	}

	iterator find(const key_type &key) { return iterator(FindNode(key)); }
	iterator find(const key_type &key) const;

	void clear() { Tidy(); }
	void erase(const key_type &key)
	{
		Node *node = FindNode(key);
		if (node != NULL && !node->isnil)
			EraseNode(node);
	}
	void erase(iterator where);

	Node *InsertNode(const value_type &val, bool *inserted);
	void EraseNode(Node *erasednode);
	void Tidy();

private:
	Node *FindNode(const key_type &key) const
	{
		Node *h = GetHead();
		if (h == NULL)
			return NULL;
		key_compare comp;
		Node *node = h->parent;
		while (!node->isnil) {
			if (comp(key, node->value.first))
				node = node->left;
			else if (comp(node->value.first, key))
				node = node->right;
			else
				break;
		}
		return node;
	}

	Node *CopySubtree(Node *parent, const Node *src);
};

template<class Key, class Val, class Alloc, class Compare>
NpImpsMap<Key, Val, Alloc, Compare>::NpImpsMap(const NpImpsMap &src)
{
	this->count = 0;
	Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	SetHead(node);
	if (node != NULL) {
		node->parent = node;
		node->left = node;
		node->right = node;
		node->color = CoreBase::kBlack;
		Node *nil = GetHead();
		nil->isnil = true;
		Node *srcHead = src.GetHead();
		if (srcHead != NULL && !srcHead->parent->isnil) {
			Node *root = CopySubtree(nil, srcHead->parent);
			nil = GetHead();
			if (root != nil) {
				nil->parent = root;
				Node *left = root;
				while (!left->left->isnil)
					left = left->left;
				nil->left = left;
				Node *right = root;
				while (!right->right->isnil)
					right = right->right;
				nil->right = right;
				this->count = src.count;
			}
		}
	}
}

template<class Key, class Val, class Alloc, class Compare>
typename NpImpsMap<Key, Val, Alloc, Compare>::Node *
NpImpsMap<Key, Val, Alloc, Compare>::CopySubtree(Node *parent, const Node *src)
{
	Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	Node *h = GetHead();
	if (node == NULL)
		return h;
	new (node) Node(parent, h, h, src->value, src->color);
	if (!src->left->isnil)
		node->left = CopySubtree(node, src->left);
	if (!src->right->isnil)
		node->right = CopySubtree(node, src->right);
	return node;
}

template<class Key, class Val, class Alloc, class Compare>
typename NpImpsMap<Key, Val, Alloc, Compare>::Node *
NpImpsMap<Key, Val, Alloc, Compare>::InsertNode(const value_type &val, bool *inserted)
{
	Node *h = GetHead();
	if (h == NULL)
		return NULL;
	Node *where = h;
	Node *node = h->parent;
	int dir = 0;
	if (inserted != NULL)
		*inserted = false;
	key_compare comp;
	while (!node->isnil) {
		where = node;
		if (comp(val.first, node->value.first)) {
			node = node->left;
			dir = -1;
		} else if (comp(node->value.first, val.first)) {
			node = node->right;
			dir = 1;
		} else {
			return node;
		}
	}
	Node *newnode = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	if (newnode == NULL)
		return GetHead();
	new (newnode) Node(where, GetHead(), GetHead(), val);
	if (dir == 0) {
		h = GetHead();
		h->parent = newnode;
		h->left = newnode;
		h->right = newnode;
	} else if (dir < 0) {
		where->left = newnode;
		if (where == GetHead()->left)
			GetHead()->left = newnode;
	} else {
		where->right = newnode;
		if (where == GetHead()->right)
			GetHead()->right = newnode;
	}
	++this->count;
	this->Rebalance(reinterpret_cast<CoreNode *>(newnode));
	if (inserted != NULL)
		*inserted = true;
	return newnode;
}

template<class Key, class Val, class Alloc, class Compare>
void NpImpsMap<Key, Val, Alloc, Compare>::Tidy()
{
	Node *nil = GetHead();
	if (nil == NULL)
		return;
	Node *node = nil->left;
	while (!node->isnil) {
		if (!node->left->isnil) {
			node = node->left;
		} else if (!node->right->isnil) {
			node = node->right;
		} else {
			Node *parent = node->parent;
			if (!parent->isnil) {
				if (parent->left == node)
					parent->left = GetHead();
				else
					parent->right = GetHead();
			}
			node->value.~value_type();
			Alloc::Deallocate(node);
			node = parent;
		}
	}
	nil = GetHead();
	nil->parent = nil;
	nil->left = nil;
	nil->right = nil;
	this->count = 0;
}

template<class Key, class Val, class Alloc, class Compare>
void NpImpsMap<Key, Val, Alloc, Compare>::EraseNode(Node *erasednode)
{
	Node *nil = GetHead();
	if (nil == NULL)
		return;
	Node *pnode;
	Node *fixnodeparent;
	if (erasednode->left->isnil || erasednode->right->isnil) {
		pnode = erasednode;
		fixnodeparent = erasednode->parent;
	} else {
		pnode = erasednode->right;
		if (pnode->left->isnil) {
			fixnodeparent = pnode;
		} else {
			while (!pnode->left->isnil)
				pnode = pnode->left;
			fixnodeparent = pnode->parent;
		}
	}
	Node *fixnode = !pnode->left->isnil ? pnode->left : pnode->right;
	if (!fixnode->isnil)
		fixnode->parent = pnode->parent;
	if (pnode->parent->isnil)
		nil->parent = fixnode;
	else if (pnode->parent->left == pnode)
		pnode->parent->left = fixnode;
	else
		pnode->parent->right = fixnode;

	bool fixup = pnode->color == CoreBase::kBlack;
	if (pnode != erasednode) {
		pnode->parent = erasednode->parent;
		if (erasednode->parent->isnil)
			nil->parent = pnode;
		else if (erasednode->parent->left == erasednode)
			erasednode->parent->left = pnode;
		else
			erasednode->parent->right = pnode;
		pnode->left = erasednode->left;
		if (!erasednode->left->isnil)
			erasednode->left->parent = pnode;
		pnode->right = erasednode->right;
		if (!erasednode->right->isnil)
			erasednode->right->parent = pnode;
		pnode->color = erasednode->color;
	}
	if (fixup) {
		this->EraseFixup(reinterpret_cast<CoreNode *>(fixnode),
				 reinterpret_cast<CoreNode *>(fixnodeparent));
		nil = GetHead();
	}
	if (nil->left == erasednode) {
		Node *node = fixnodeparent;
		if (!fixnode->isnil) {
			node = fixnode;
			while (!node->left->isnil)
				node = node->left;
		}
		nil->left = node;
	}
	if (nil->right == erasednode) {
		Node *node = fixnodeparent;
		if (!fixnode->isnil) {
			node = fixnode;
			while (!node->right->isnil)
				node = node->right;
		}
		nil->right = node;
	}
	erasednode->value.~value_type();
	Alloc::Deallocate(erasednode);
	--this->count;
}

template<class Key, class Val, class Alloc, class Compare>
typename NpImpsMap<Key, Val, Alloc, Compare>::iterator
NpImpsMap<Key, Val, Alloc, Compare>::find(const key_type &key) const
{
	return iterator(FindNode(key));
}

template<class Key, class Val, class Alloc, class Compare>
void NpImpsMap<Key, Val, Alloc, Compare>::erase(iterator where)
{
	if (where.node == NULL || GetHead() == NULL)
		return;
	Node *node = FindNode(where.node->value.first);
	if (node != NULL && !node->isnil)
		EraseNode(node);
}

/* Red-black tree set matching paf::_Tree set binary layout with custom allocator */
template<class Key, class Alloc, class Compare = paf::less<Key> >
class NpImpsSet : public NpImpsRbTreeCore<(sizeof(Key) + 3) / 4> {
public:
	typedef NpImpsRbTreeCore<(sizeof(Key) + 3) / 4> CoreBase;
	typedef typename CoreBase::CoreNode CoreNode;
	typedef Key key_type;
	typedef Key value_type;
	typedef Compare key_compare;
	typedef size_t size_type;

	struct Node {
		Node(Node *p, Node *l, Node *r, const value_type &v)
			: parent(p), left(l), right(r), value(v)
		{
			isnil = false;
			color = CoreBase::kRed;
		}

		Node(Node *p, Node *l, Node *r, const value_type &v, char c)
			: parent(p), left(l), right(r), value(v), color(c), isnil(false)
		{
		}

		Node *parent;
		Node *left;
		Node *right;
		value_type value;
		char color;
		char isnil;
	};

	class iterator {
	public:
		iterator(Node *where = NULL) : node(where) {}
		iterator(const iterator &other) : node(other.node) {}
		iterator &operator=(const iterator &other)
		{
			node = other.node;
			return *this;
		}

		const value_type &operator*() const { return node->value; }
		const value_type *operator->() const { return &node->value; }

		iterator &operator++()
		{
			if (node != NULL) {
				if (!node->right->isnil) {
					Node *n = node->right;
					while (!n->left->isnil)
						n = n->left;
					node = n;
				} else {
					Node *parent;
					while (!(parent = node->parent)->isnil && parent->left != node)
						node = parent;
					node = parent;
				}
			}
			return *this;
		}

		iterator operator++(int)
		{
			iterator tmp = *this;
			++*this;
			return tmp;
		}

		bool operator==(const iterator &other) const { return node == other.node; }
		bool operator!=(const iterator &other) const { return node != other.node; }

		Node *node;
	};

	Node *GetHead() const { return reinterpret_cast<Node *>(this->coreHead); }
	void SetHead(Node *n) { this->coreHead = reinterpret_cast<CoreNode *>(n); }

	NpImpsSet()
	{
		this->count = 0;
		Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
		SetHead(node);
		if (node != NULL) {
			node->parent = node;
			node->left = node;
			node->right = node;
			node->color = CoreBase::kBlack;
			GetHead()->isnil = true;
		}
	}

	NpImpsSet(const NpImpsSet &src);

	~NpImpsSet()
	{
		Tidy();
		Node *h = GetHead();
		if (h != NULL)
			Alloc::Deallocate(h);
		SetHead(reinterpret_cast<Node *>(-1));
		this->count = static_cast<size_type>(-1);
	}

	iterator begin() { return iterator(GetHead() != NULL ? GetHead()->left : NULL); }
	iterator begin() const { return iterator(GetHead() != NULL ? GetHead()->left : NULL); }
	iterator end() { return iterator(GetHead()); }
	iterator end() const { return iterator(GetHead()); }
	size_type size() const { return this->count; }
	bool empty() const { return this->count == 0; }

	paf::pair<iterator, bool> insert(const value_type &val)
	{
		bool inserted = false;
		Node *node = InsertNode(val, &inserted);
		return paf::pair<iterator, bool>(iterator(node), inserted);
	}

	iterator find(const key_type &key) { return iterator(FindNode(key)); }
	iterator find(const key_type &key) const;
	void clear() { Tidy(); }
	void erase(const key_type &key)
	{
		Node *node = FindNode(key);
		if (node != NULL && !node->isnil)
			EraseNode(node);
	}
	void erase(iterator where);

	Node *InsertNode(const value_type &val, bool *inserted);
	void EraseNode(Node *erasednode);
	void Tidy();

private:
	Node *FindNode(const key_type &key) const
	{
		Node *h = GetHead();
		if (h == NULL)
			return NULL;
		key_compare comp;
		Node *node = h->parent;
		while (!node->isnil) {
			if (comp(key, node->value))
				node = node->left;
			else if (comp(node->value, key))
				node = node->right;
			else
				break;
		}
		return node;
	}

	Node *CopySubtree(Node *parent, const Node *src);
};

template<class Key, class Alloc, class Compare>
NpImpsSet<Key, Alloc, Compare>::NpImpsSet(const NpImpsSet &src)
{
	this->count = 0;
	Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	SetHead(node);
	if (node != NULL) {
		node->parent = node;
		node->left = node;
		node->right = node;
		node->color = CoreBase::kBlack;
		Node *nil = GetHead();
		nil->isnil = true;
		Node *srcHead = src.GetHead();
		if (srcHead != NULL && !srcHead->parent->isnil) {
			Node *root = CopySubtree(nil, srcHead->parent);
			nil = GetHead();
			if (root != nil) {
				nil->parent = root;
				Node *left = root;
				while (!left->left->isnil)
					left = left->left;
				nil->left = left;
				Node *right = root;
				while (!right->right->isnil)
					right = right->right;
				nil->right = right;
				this->count = src.count;
			}
		}
	}
}

template<class Key, class Alloc, class Compare>
typename NpImpsSet<Key, Alloc, Compare>::Node *
NpImpsSet<Key, Alloc, Compare>::CopySubtree(Node *parent, const Node *src)
{
	Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	Node *h = GetHead();
	if (node == NULL)
		return h;
	new (node) Node(parent, h, h, src->value, src->color);
	if (!src->left->isnil)
		node->left = CopySubtree(node, src->left);
	if (!src->right->isnil)
		node->right = CopySubtree(node, src->right);
	return node;
}

template<class Key, class Alloc, class Compare>
void NpImpsSet<Key, Alloc, Compare>::Tidy()
{
	Node *nil = GetHead();
	if (nil == NULL)
		return;
	Node *node = nil->left;
	while (!node->isnil) {
		if (!node->left->isnil) {
			node = node->left;
		} else if (!node->right->isnil) {
			node = node->right;
		} else {
			Node *parent = node->parent;
			if (!parent->isnil) {
				if (parent->left == node)
					parent->left = GetHead();
				else
					parent->right = GetHead();
			}
			node->value.~value_type();
			Alloc::Deallocate(node);
			node = parent;
		}
	}
	nil = GetHead();
	nil->parent = nil;
	nil->left = nil;
	nil->right = nil;
	this->count = 0;
}

template<class Key, class Alloc, class Compare>
typename NpImpsSet<Key, Alloc, Compare>::Node *
NpImpsSet<Key, Alloc, Compare>::InsertNode(const value_type &val, bool *inserted)
{
	Node *nil = GetHead();
	if (nil == NULL)
		return NULL;
	Node *parent = nil;
	Node *cur = nil->parent;
	if (inserted != NULL)
		*inserted = false;
	int dir = 0;
	key_compare comp;
	while (!cur->isnil) {
		parent = cur;
		if (comp(val, cur->value)) {
			cur = cur->left;
			dir = -1;
		} else if (comp(cur->value, val)) {
			cur = cur->right;
			dir = 1;
		} else {
			return cur;
		}
	}
	Node *newnode = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
	if (newnode == NULL)
		return GetHead();
	new (newnode) Node(parent, GetHead(), GetHead(), val);
	if (dir == 0) {
		nil = GetHead();
		nil->parent = newnode;
		nil->left = newnode;
		nil->right = newnode;
	} else if (dir < 0) {
		parent->left = newnode;
		if (parent == GetHead()->left)
			GetHead()->left = newnode;
	} else {
		parent->right = newnode;
		if (parent == GetHead()->right)
			GetHead()->right = newnode;
	}
	++this->count;
	this->Rebalance(reinterpret_cast<CoreNode *>(newnode));
	if (inserted != NULL)
		*inserted = true;
	return newnode;
}

template<class Key, class Alloc, class Compare>
void NpImpsSet<Key, Alloc, Compare>::EraseNode(Node *erasednode)
{
	Node *nil = GetHead();
	if (nil == NULL)
		return;
	Node *pnode;
	Node *fixnodeparent;
	if (erasednode->left->isnil || erasednode->right->isnil) {
		pnode = erasednode;
		fixnodeparent = erasednode->parent;
	} else {
		pnode = erasednode->right;
		if (pnode->left->isnil) {
			fixnodeparent = pnode;
		} else {
			while (!pnode->left->isnil)
				pnode = pnode->left;
			fixnodeparent = pnode->parent;
		}
	}
	Node *fixnode = !pnode->left->isnil ? pnode->left : pnode->right;
	if (!fixnode->isnil)
		fixnode->parent = pnode->parent;
	if (pnode->parent->isnil)
		nil->parent = fixnode;
	else if (pnode->parent->left == pnode)
		pnode->parent->left = fixnode;
	else
		pnode->parent->right = fixnode;

	bool fixup = pnode->color == CoreBase::kBlack;
	if (pnode != erasednode) {
		pnode->parent = erasednode->parent;
		if (erasednode->parent->isnil)
			nil->parent = pnode;
		else if (erasednode->parent->left == erasednode)
			erasednode->parent->left = pnode;
		else
			erasednode->parent->right = pnode;
		pnode->left = erasednode->left;
		if (!erasednode->left->isnil)
			erasednode->left->parent = pnode;
		pnode->right = erasednode->right;
		if (!erasednode->right->isnil)
			erasednode->right->parent = pnode;
		pnode->color = erasednode->color;
	}
	if (fixup) {
		this->EraseFixup(reinterpret_cast<CoreNode *>(fixnode),
				 reinterpret_cast<CoreNode *>(fixnodeparent));
		nil = GetHead();
	}
	if (nil->left == erasednode) {
		Node *node = fixnodeparent;
		if (!fixnode->isnil) {
			node = fixnode;
			while (!node->left->isnil)
				node = node->left;
		}
		nil->left = node;
	}
	if (nil->right == erasednode) {
		Node *node = fixnodeparent;
		if (!fixnode->isnil) {
			node = fixnode;
			while (!node->right->isnil)
				node = node->right;
		}
		nil->right = node;
	}
	erasednode->value.~value_type();
	Alloc::Deallocate(erasednode);
	--this->count;
}

template<class Key, class Alloc, class Compare>
typename NpImpsSet<Key, Alloc, Compare>::iterator
NpImpsSet<Key, Alloc, Compare>::find(const key_type &key) const
{
	return iterator(FindNode(key));
}

template<class Key, class Alloc, class Compare>
void NpImpsSet<Key, Alloc, Compare>::erase(iterator where)
{
	if (where.node == NULL || GetHead() == NULL)
		return;
	Node *node = FindNode(where.node->value);
	if (node != NULL && !node->isnil)
		EraseNode(node);
}

/* Circular doubly-linked list matching paf::list binary layout with custom allocator */
template<class T, class Alloc>
class NpImpsList {
public:
	typedef T value_type;
	typedef size_t size_type;

	struct Node {
		Node *prev;
		Node *next;
		T value;
	};

	class iterator {
	public:
		iterator(Node *where = NULL) : node(where) {}
		T &operator*() const { return node->value; }
		T *operator->() const { return &node->value; }
		iterator &operator++()
		{
			if (node != NULL)
				node = node->next;
			return *this;
		}
		iterator &operator--()
		{
			if (node != NULL)
				node = node->prev;
			return *this;
		}
		bool operator==(const iterator &other) const { return node == other.node; }
		bool operator!=(const iterator &other) const { return node != other.node; }
		Node *node;
	};

	NpImpsList() : count(0)
	{
		Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
		head = node;
		if (node != NULL) {
			node->prev = node;
			node->next = node;
		}
	}

	~NpImpsList()
	{
		if (head != NULL) {
			Node *cur = head->next;
			if (cur != head) {
				do {
					Node *next = cur->next;
					cur->value.~T();
					Alloc::Deallocate(cur);
					cur = next;
				} while (cur != head);
			}
			Alloc::Deallocate(head);
		}
		head = reinterpret_cast<Node *>(-1);
		count = static_cast<size_type>(-1);
	}

	iterator begin() { return iterator(head != NULL ? head->next : NULL); }
	iterator end() { return iterator(head); }
	bool empty() const { return head == NULL || head->next == head; }
	size_type size() const { return count; }
	T &front() { return head->next->value; }

	void push_front(const T &val)
	{
		if (head == NULL)
			return;
		Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
		if (node == NULL)
			return;
		new (&node->value) T(val);
		node->prev = head;
		node->next = head->next;
		head->next->prev = node;
		head->next = node;
		++count;
	}

	void push_back(const T &val)
	{
		if (head == NULL)
			return;
		Node *node = static_cast<Node *>(Alloc::Allocate(sizeof(Node)));
		if (node != NULL) {
			new (&node->value) T(val);
		} else {
			node = head;
		}
		if (node != head) {
			node->prev = head->prev;
			node->next = head;
			head->prev->next = node;
			head->prev = node;
			++count;
		}
	}

	void pop_front()
	{
		if (head == NULL || head->next == head)
			return;
		Node *node = head->next;
		head->next = node->next;
		node->next->prev = head;
		node->value.~T();
		Alloc::Deallocate(node);
		--count;
	}

	void clear()
	{
		if (head == NULL)
			return;
		Node *cur = head->next;
		while (cur != head) {
			Node *next = cur->next;
			cur->value.~T();
			Alloc::Deallocate(cur);
			cur = next;
		}
		head->prev = head;
		head->next = head;
		count = 0;
	}

	Node *head;
	size_type count;
	Alloc alloc;
};

/* Shared Reserve core for RefObj-pointer vectors (matches 0x814308EC) */
template<class Alloc>
class NpImpsRefVectorCore {
public:
	typedef paf::common::RefObj RefObj;

	NpImpsRefVectorCore() : m_items(NULL), m_count(0), m_capacity(0) {}

	bool Reserve(SceUInt32 newCap);

	NpImpsRefPtr<RefObj> *m_items;
	SceUInt32 m_count;
	SceUInt32 m_capacity;
};

template<class Alloc>
bool NpImpsRefVectorCore<Alloc>::Reserve(SceUInt32 newCap)
{
	SceSize byteSize = sizeof(NpImpsRefPtr<RefObj>) * newCap;
	if (m_items == NULL) {
		m_items = static_cast<NpImpsRefPtr<RefObj> *>(Alloc::Allocate(byteSize));
		if (m_items != NULL) {
			m_capacity = newCap;
			return true;
		}
		return false;
	}
	NpImpsRefPtr<RefObj> *grown =
		static_cast<NpImpsRefPtr<RefObj> *>(Alloc::Allocate(byteSize));
	if (grown == NULL)
		return false;
	for (SceUInt32 i = 0; i < m_count; ++i)
		new (&grown[i]) NpImpsRefPtr<RefObj>(m_items[i]);
	for (SceUInt32 i = 0; i < m_count; ++i)
		m_items[i].~NpImpsRefPtr<RefObj>();
	Alloc::Deallocate(m_items);
	m_items = grown;
	m_capacity = newCap;
	return true;
}

/* Dynamic array of intrusive RefObj pointers (growth +10, matches 0x81430998 / 0x814311E0) */
template<class T, class Alloc>
class NpImpsRefVector : public NpImpsRefVectorCore<Alloc> {
public:
	typedef NpImpsRefVectorCore<Alloc> CoreBase;

	NpImpsRefVector() {}

	~NpImpsRefVector()
	{
		Clear();
	}

	NpImpsRefPtr<T> *Items() const
	{
		return reinterpret_cast<NpImpsRefPtr<T> *>(this->m_items);
	}

	void Clear()
	{
		NpImpsRefPtr<T> *arr = Items();
		if (arr != NULL) {
			for (SceUInt32 pos = 0; pos < this->m_count; ++pos)
				arr[pos].~NpImpsRefPtr<T>();
			Alloc::Deallocate(arr);
			this->m_items = NULL;
		}
		this->m_count = 0;
		this->m_capacity = 0;
	}

	void PushBackPtr(const NpImpsRefPtr<T> &item);

	int PushBack(T *item)
	{
		SceUInt32 prev = this->m_count;
		NpImpsRefPtr<T> ref(item);
		PushBackPtr(ref);
		return (this->m_count != prev) ? 0 : -2141906429;
	}

	SceUInt32 Size() const { return this->m_count; }
	T *At(SceUInt32 index) const { return Items()[index].Get(); }
	T **Data() const { return reinterpret_cast<T **>(this->m_items); }
};

template<class T, class Alloc>
void NpImpsRefVector<T, Alloc>::PushBackPtr(const NpImpsRefPtr<T> &item)
{
	if (this->m_count + 1 <= this->m_capacity || this->Reserve(this->m_capacity + 10)) {
		new (&Items()[this->m_count]) NpImpsRefPtr<T>(item);
		++this->m_count;
	}
}

#endif /* SHELL_NP_IMPS_CONTAINERS_H */
