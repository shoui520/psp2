/* NP task construction is inline in the Friends application. */
#ifdef FRIEND_LIB_INLINE_NP_TASK
inline
#endif
FriendLibNpTaskBase::FriendLibNpTaskBase(Callback1<int32_t> *callback)
	: FriendLibQueuedTask(FriendLibGetJobQueue(), callback, "SceFriendLibNp")
{
}
