/*
 * aacEnc/wrappers/enc/aac/prconfig.c: the program configuration of a predefined speaker layout.
 */
#include "naac_front.h"

#define PRCONFIG_FILE	"../../aacEnc/wrappers/enc/aac/prconfig.c"
#define PRCONFIG_ERROR(line, message) \
	__f98ReportError(PRCONFIG_FILE, line, "__f98aacMakeDefinedProgramConfig", message)

#define PCE_ADD(pce, list, count, element)	((pce)->list[(pce)->count++] = (element))

/* sorts the mapping's elements, in the given order, into the speaker groups of the configuration */
SceInt32 __f98aacMakeDefinedProgramConfig(NaacProgramConfig *pce, const NaacChannelMapping *mapping,
					  SceInt32 numSpeakers, SceInt32 numElements, const SceInt32 *order)
{
	NaacElementInfo *element;
	SceInt32 speakers, placed, i;

	speakers = 0;
	for (i = 0; i < numElements; i++) {
		switch (mapping->elements[order[i]]->type) {
		case NAAC_ELEMENT_CPE:
			speakers += 2;
			break;
		case NAAC_ELEMENT_SCE:
		case NAAC_ELEMENT_LFE:
			speakers++;
			break;
		}
	}
	pce->numFront = 0;
	pce->numSide = 0;
	pce->numBack = 0;
	pce->numLfe = 0;
	pce->numAssocData = 0;
	pce->numCc = 0;

	switch (numSpeakers) {
	case 1:
		if (speakers != 1)
			return PRCONFIG_ERROR(82, "this configuration contains one speaker");
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			case NAAC_ELEMENT_SCE:
				PCE_ADD(pce, front, numFront, element);
				break;
			default:
				return PRCONFIG_ERROR(98, "wrong syntactic element for this configuration");
			}
		}
		return 0;
	case 2:
		if (speakers != 2)
			return PRCONFIG_ERROR(105, "this configuration contains two speakers");
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
			case NAAC_ELEMENT_CPE:
				PCE_ADD(pce, front, numFront, element);
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(119, "wrong syntactic element for this configuration");
			}
		}
		return 0;
	case 3:
		if (speakers != 3)
			return PRCONFIG_ERROR(126, "this configuration contains three speakers");
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
				PCE_ADD(pce, front, numFront, element);
				break;
			case NAAC_ELEMENT_CPE:
				if (pce->numFront == 0)
					return PRCONFIG_ERROR(136, "CPE may not be the first element in this configuration");
				PCE_ADD(pce, front, numFront, element);
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(144, "wrong syntactic element for this configuration");
			}
		}
		return 0;
	case 4:
		if (speakers != 4)
			return PRCONFIG_ERROR(151, "this configuration contains four speakers");
		placed = 0;
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
				if (placed == 3) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					placed++;
					PCE_ADD(pce, front, numFront, element);
				}
				break;
			case NAAC_ELEMENT_CPE:
				placed += 2;
				if (pce->numFront == 0)
					return PRCONFIG_ERROR(169, "CPE may not be the first element in this configuration");
				PCE_ADD(pce, front, numFront, element);
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(184, "wrong syntactic element for this configuration");
			}
		}
		return 0;
	case 5:
		if (speakers != 5)
			return PRCONFIG_ERROR(191, "this configuration contains five speakers");
		placed = 0;
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
				if (placed > 2) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					placed++;
					PCE_ADD(pce, front, numFront, element);
				}
				break;
			case NAAC_ELEMENT_CPE:
				if (pce->numFront == 0)
					return PRCONFIG_ERROR(209, "CPE may not be the first element in this configuration");
				if (placed > 2) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					PCE_ADD(pce, front, numFront, element);
					placed += 2;
				}
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(228, "wrong syntactic element for this configuration");
			}
		}
		return 0;
	case 6:
		if (speakers != 6)
			return PRCONFIG_ERROR(235, "this configuration contains six speakers");
		placed = 0;
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
				if (placed > 2) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					placed++;
					PCE_ADD(pce, front, numFront, element);
				}
				break;
			case NAAC_ELEMENT_CPE:
				if (pce->numFront == 0)
					return PRCONFIG_ERROR(253, "CPE may not be the first element in this configuration");
				if (placed > 2) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					PCE_ADD(pce, front, numFront, element);
					placed += 2;
				}
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_LFE:
				PCE_ADD(pce, lfe, numLfe, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(276, "wrong syntactic element for this configuration");
			}
		}
		if (pce->numLfe != 1)
			return PRCONFIG_ERROR(279, "configuration must contain an LFE");
		return 0;
	case 8:
		if (speakers != 8)
			return PRCONFIG_ERROR(284, "this configuration contains eight speakers");
		placed = 0;
		for (i = 0; i < numElements; i++) {
			element = mapping->elements[*order++];
			switch (element->type) {
			case NAAC_ELEMENT_SCE:
				if (placed > 2) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					placed++;
					PCE_ADD(pce, front, numFront, element);
				}
				break;
			case NAAC_ELEMENT_CPE:
				if (pce->numFront == 0)
					return PRCONFIG_ERROR(302, "CPE may not be the first element in this configuration");
				if (placed <= 2) {
					PCE_ADD(pce, front, numFront, element);
					placed += 2;
				} else if (placed > 4) {
					PCE_ADD(pce, back, numBack, element);
				} else {
					placed += 2;
					PCE_ADD(pce, side, numSide, element);
				}
				break;
			case NAAC_ELEMENT_CCE:
				PCE_ADD(pce, cc, numCc, element);
				break;
			case NAAC_ELEMENT_LFE:
				PCE_ADD(pce, lfe, numLfe, element);
				break;
			case NAAC_ELEMENT_DSE:
				PCE_ADD(pce, assocData, numAssocData, element);
				break;
			default:
				return PRCONFIG_ERROR(328, "wrong syntactic element for this configuration");
			}
		}
		if (pce->numLfe != 1)
			return PRCONFIG_ERROR(331, "configuration must contain an LFE");
		return 0;
	default:
		return PRCONFIG_ERROR(335, "this speaker mapping is not yet supported");
	}
}
