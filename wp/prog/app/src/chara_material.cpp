#include "model_resources.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

void wpCharaLinearizeMaterial(WpMaterial *material)
{
	if (!wpCharaIsSrgbEnabled())
		return;
	WpMaterialParameter *entry = material->m_entriesOffset ?
		(WpMaterialParameter *)((uintptr_t)&material->m_entriesOffset +
			material->m_entriesOffset) : NULL;
	for (;;) {
		WpMaterialParameter *base = material->m_entriesOffset ?
			(WpMaterialParameter *)((uintptr_t)&material->m_entriesOffset +
				material->m_entriesOffset) : NULL;
		if (entry == (WpMaterialParameter *)((uintptr_t)base +
			material->m_count * sizeof(WpMaterialParameter)))
			break;
		const WpMaterialName *key = entry->m_nameOffset ?
			(const WpMaterialName *)((uintptr_t)entry + entry->m_nameOffset) : NULL;
		if (key->m_type == 1) {
			const char *name = key->m_text;
			if (strcmp(name, "diffuse") == 0 || strcmp(name, "emission") == 0 ||
			    strcmp(name, "ambient") == 0) {
				float *value = entry->m_valueOffset ?
					(float *)((uintptr_t)entry + entry->m_valueOffset + 4) : NULL;
				if (value) {
					float r = powf(value[0], 2.2f);
					float g = powf(value[1], 2.2f);
					float b = powf(value[2], 2.2f);
					value[0] = r;
					value[1] = g;
					value[2] = b;
				}
			}
		}
		++entry;
	}
}
