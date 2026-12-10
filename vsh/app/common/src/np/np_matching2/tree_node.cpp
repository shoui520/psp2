/*
 * SceNpMatching2: a node of the tree a CtxVisitor walks, below the context.
 */

#include "np_matching2_internal.h"

TreeNode::~TreeNode()
{
}

int TreeNode::acceptFromChild(ChildNode *child, CtxVisitor *visitor)
{
	accept(visitor);
	return acceptParent(visitor);
}

TreeNode::TreeNode(void)
{
	m_parent = NULL;
}
