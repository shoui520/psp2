/*
 * BECore's doubly linked list: nodes holding one data pointer each, allocated and freed through
 * the list's own functions, with a cursor that walks the list. Removing a node by its data hands
 * the data to the list's delete function.
 *
 * The type, function and constant names are ours: Sony's binary carries none.
 */
#ifndef BE_LIST_H
#define BE_LIST_H

#include <scetypes.h>

typedef void (*BeDListDeleteFunc)(void *data);
typedef void *(*BeDListAllocFunc)(SceSize size);
typedef void (*BeDListFreeFunc)(void *pointer);

typedef struct BeDListNode {
	void *data;
	struct BeDListNode *prev;
	struct BeDListNode *next;
} BeDListNode;

typedef struct BeDList {
	int count;
	BeDListDeleteFunc deleteFunc;
	BeDListAllocFunc allocFunc;
	BeDListFreeFunc freeFunc;
	BeDListNode *head;
	BeDListNode *tail;
	BeDListNode *cursor;
} BeDList;

/* Where beDListInsert puts the new node. */
#define BE_DLIST_HEAD	0
#define BE_DLIST_TAIL	1

/* Where beDListSeek moves the cursor. */
#define BE_DLIST_SEEK_HEAD	0
#define BE_DLIST_SEEK_TAIL	1
#define BE_DLIST_SEEK_PREV	2
#define BE_DLIST_SEEK_NEXT	3

void beDListInit(BeDList *list, BeDListDeleteFunc deleteFunc, BeDListAllocFunc allocFunc,
	BeDListFreeFunc freeFunc);
int beDListGetCount(BeDList *list);
/* Links node in at the head or the tail. */
void beDListInsertNode(BeDList *list, BeDListNode *node, int where);
/* Links a new node holding data in at the head or the tail; the new count. */
int beDListInsert(BeDList *list, void *data, int where);
/* Unlinks node, leaving it and its data alone. */
void beDListRemoveNode(BeDList *list, BeDListNode *node);
/* The first node holding data, or 0. */
BeDListNode *beDListFind(BeDList *list, void *data);
/* Unlinks the first node holding data and frees it with its data. */
void beDListRemove(BeDList *list, void *data);
void beDListNodeInit(BeDListNode *node, void *data);
/* Swaps two nodes' places in the list. */
void beDListSwap(BeDList *list, BeDListNode *first, BeDListNode *second);
void beDListMoveToHead(BeDList *list, BeDListNode *node);
void beDListSeek(BeDList *list, SceUInt32 whence);
BeDListNode *beDListGetCursor(BeDList *list);

#endif
