#include "top_obj.h"
#include "sh_heap.h"

void CSphereObj::init(WpCamera *camera, float size, float radius)
{
	m_size = size;
	m_radius = radius;
	wpQuatIdentity(&m_rotation);
	getModel()->initMenuObject(camera);
}
