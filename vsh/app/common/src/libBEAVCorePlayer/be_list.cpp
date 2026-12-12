/*
 * BECore's doubly linked list (see be_list.h).
 */
#include "be_list.h"

void beDListInit(BeDList *list, BeDListDeleteFunc deleteFunc, BeDListAllocFunc allocFunc,
	BeDListFreeFunc freeFunc)
{
	list->deleteFunc = deleteFunc;
	list->cursor = 0;
	list->tail = 0;
	list->head = 0;
	list->count = 0;
	list->allocFunc = allocFunc;
	list->freeFunc = freeFunc;
}

int beDListGetCount(BeDList *list)
{
	return list->count;
}

void beDListInsertNode(BeDList *list, BeDListNode *node, int where)
{
	node->prev = 0;
	node->next = 0;
	if (where == BE_DLIST_HEAD) {
		if (list->head != 0) {
			list->head->prev = node;
			node->prev = 0;
			node->next = list->head;
		} else {
			list->tail = node;
		}
		list->head = node;
	} else if (where == BE_DLIST_TAIL) {
		if (list->tail != 0) {
			list->tail->next = node;
			node->prev = list->tail;
			node->next = 0;
		} else {
			list->head = node;
		}
		list->tail = node;
	}
	list->count++;
}

int beDListInsert(BeDList *list, void *data, int where)
{
	BeDListNode *node = (BeDListNode *)list->allocFunc(sizeof(BeDListNode));

	node->data = data;
	node->next = 0;
	node->prev = 0;
	if (where == BE_DLIST_HEAD) {
		if (list->head != 0) {
			list->head->prev = node;
			node->prev = 0;
			node->next = list->head;
		} else {
			list->tail = node;
		}
		list->head = node;
	} else if (where == BE_DLIST_TAIL) {
		if (list->tail != 0) {
			list->tail->next = node;
			node->next = 0;
			node->prev = list->tail;
		} else {
			list->head = node;
		}
		list->tail = node;
	}
	return ++list->count;
}

void beDListRemoveNode(BeDList *list, BeDListNode *node)
{
	BeDListNode *prev;
	BeDListNode *next;
	int count;

	if (node == 0)
		return;
	count = list->count;
	if (count == 0)
		return;
	next = node->next;
	if (list->cursor == node)
		list->cursor = next;
	prev = node->prev;
	if (prev != 0)
		prev->next = next;
	if (next != 0)
		next->prev = prev;
	if (node == list->head)
		list->head = next;
	if (node == list->tail)
		list->tail = prev;
	list->count = count - 1;
}

BeDListNode *beDListFind(BeDList *list, void *data)
{
	BeDListNode *node;

	for (node = list->head; node != 0; node = node->next) {
		if (node->data == data)
			return node;
	}
	return 0;
}

void beDListRemove(BeDList *list, void *data)
{
	BeDListNode *node;

	if (list->count == 0)
		return;
	node = beDListFind(list, data);
	if (node == 0)
		return;
	beDListRemoveNode(list, node);
	if (list->deleteFunc != 0)
		list->deleteFunc(node->data);
	if (list->freeFunc != 0)
		list->freeFunc(node);
}

void beDListNodeInit(BeDListNode *node, void *data)
{
	node->data = data;
	node->prev = 0;
	node->next = 0;
}

void beDListSwap(BeDList *list, BeDListNode *first, BeDListNode *second)
{
	BeDListNode *firstPrev = first->prev;
	BeDListNode *firstNext = first->next;
	BeDListNode *secondPrev = second->prev;
	BeDListNode *secondNext = second->next;
	BeDListNode *head = list->head;
	BeDListNode *tail = list->tail;
	BeDListNode *link;

	if (firstPrev != 0)
		firstPrev->next = second;
	if (firstNext != 0)
		firstNext->prev = second;
	if (secondPrev != 0)
		secondPrev->next = first;
	if (secondNext != 0)
		secondNext->prev = first;
	link = first->prev;
	first->prev = second->prev;
	second->prev = link;
	link = first->next;
	first->next = second->next;
	second->next = link;
	if (first == head)
		list->head = second;
	else if (second == head)
		list->head = first;
	if (first == tail)
		list->tail = second;
	else if (second == tail)
		list->tail = first;
}

void beDListMoveToHead(BeDList *list, BeDListNode *node)
{
	BeDListNode *head;
	BeDListNode *prev;
	BeDListNode *next;

	if (node == 0)
		return;
	head = list->head;
	if (node == head)
		return;
	prev = node->prev;
	next = node->next;
	node->prev = 0;
	node->next = head;
	if (prev != 0)
		prev->next = next;
	if (next != 0)
		next->prev = prev;
	if (head != 0)
		head->prev = node;
	if (list->tail == node)
		list->tail = head;
	list->head = node;
}

void beDListSeek(BeDList *list, SceUInt32 whence)
{
	switch (whence) {
	case BE_DLIST_SEEK_HEAD:
		list->cursor = list->head;
		break;
	case BE_DLIST_SEEK_TAIL:
		list->cursor = list->tail;
		break;
	case BE_DLIST_SEEK_PREV:
		if (list->cursor != 0)
			list->cursor = list->cursor->prev;
		break;
	case BE_DLIST_SEEK_NEXT:
		if (list->cursor != 0)
			list->cursor = list->cursor->next;
		break;
	}
}

BeDListNode *beDListGetCursor(BeDList *list)
{
	return list->cursor;
}
