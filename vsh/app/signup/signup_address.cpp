#include <common/char_encoding.h>
#include <std/string.h>
#include "signup_account_models.h"

using namespace paf;

extern "C" {
int32_t SceNpCommerce2_B70BF176(void *ctx, const void *buf, uint32_t size);
int32_t SceNpCommerce2_C3B1179E(const void *ctx, uint32_t index, void *out);
int32_t SceNpCommerce2_F682B145(const void *state, uint32_t index, void *out);
}

#define RCO_MSG_STATE_TW		0xA202F521U
#define RCO_MSG_STATE_HK		0xCDBA8ADEU
#define RCO_MSG_ADDR1_KR		0x4DC129F7U
#define RCO_MSG_ADDR2_KR		0xE5318E62U

/* ELF table 0x8107eda8 (8 x 7 address field indices, -1 = unused) */
static const int32_t s_addressFieldOrder[8][7] = {
	{ 0, 1, 2, 3, 4, 5, 6 },
	{ 0, 1, 2, 3, 4, 6, -1 },
	{ 0, 1, 2, 4, 3, 6, -1 },
	{ 0, 1, 2, 3, 5, 6, -1 },
	{ 6, 5, 4, 3, 0, 1, 2 },
	{ 0, 1, 2, 5, 4, 6, -1 },
	{ 0, 1, 2, 4, 6, -1, -1 },
	{ 0, 1, 2, 5, 6, -1, -1 }
};

/* ELF table 0x8107ee88 (7 address field label RCO IDs) */
static const uint32_t s_addressFieldRcoIds[7] = {
	0x3D817FC0U, 0xAFC05904U, 0x9112A28CU, 0xA0092E3EU,
	0x95208B77U, 0x8273F53BU, 0x07431CEFU
};

struct NpCommerceStateListCtx {
	uint8_t opaque[0x5C];
	uint32_t count;
};

struct NpCommerceStateEntry {
	uint8_t opaque[0x5C];
	const char *name;
	const char *code;
	uint32_t cityCount;
};

struct NpCommerceCityEntry {
	uint8_t opaque[0x5C];
	const char *name;
	const char *code;
};

static paf::vector<SignupStateListEntry> s_stateTable;
static SignupCountryModel s_addressCountry;

/* ---- State / City tables & models ---- */

void SignupStateTableClear()
{
	s_stateTable.clear();
}

int32_t SignupStateTableReload(const void *buf, uint32_t size)
{
	SignupAccountInfoModel *info = g_signupAccountInfo;
	int32_t stateIdx = -1;
	int32_t cityIdx = -1;
	if (info != NULL) {
		AddressFieldBase *stateField = info->m_address.GetField(4);
		if (stateField->m_kind == ADDR_FIELD_LIST)
			stateIdx = static_cast<AddressListFieldBase *>(stateField)->GetListModel()->m_selectedIndex;
		AddressFieldBase *cityField = info->m_address.GetField(3);
		if (cityField->m_kind == ADDR_FIELD_LIST)
			cityIdx = static_cast<AddressListFieldBase *>(cityField)->GetListModel()->m_selectedIndex;
	}
	int32_t ret = SignupStateTableLoad(buf, size);
	if (ret < 0)
		return ret;
	if (stateIdx >= 0)
		info->m_address.SetListSelection(info->m_address.GetField(4), stateIdx);
	if (cityIdx >= 0)
		info->m_address.SetListSelection(info->m_address.GetField(3), cityIdx);
	return 0;
}

int32_t SignupStateTableLoad(const void *buf, uint32_t size)
{
	SignupStateTableClear();
	NpCommerceStateListCtx ctx;
	int32_t ret = SceNpCommerce2_B70BF176(&ctx, buf, size);
	if (ret < 0)
		return ret;
	if (ctx.count == 0)
		return 0;

	s_stateTable.reserve(ctx.count);
	for (uint32_t i = 0; i < ctx.count; ++i) {
		NpCommerceStateEntry stateRaw;
		ret = SceNpCommerce2_C3B1179E(&ctx, i, &stateRaw);
		if (ret < 0)
			return ret;

		SignupStateListEntry stateEntry;
		stateEntry.code = (stateRaw.code != NULL) ? stateRaw.code : "";
		paf::common::Utf8ToUtf16(stateRaw.name, &stateEntry.name);

		for (uint32_t j = 0; j < stateRaw.cityCount; ++j) {
			NpCommerceCityEntry cityRaw;
			ret = SceNpCommerce2_F682B145(&stateRaw, j, &cityRaw);
			if (ret < 0)
				return ret;
			SignupCityEntry cityEntry;
			cityEntry.code = (cityRaw.code != NULL) ? cityRaw.code : "";
			paf::common::Utf8ToUtf16(cityRaw.name, &cityEntry.name);
			stateEntry.cities.push_back(cityEntry);
		}
		s_stateTable.push_back(stateEntry);
	}
	return 0;
}

bool SignupStateTableHasCities()
{
	return s_stateTable.size() > 0 && s_stateTable[0].cities.size() != 0;
}

int32_t StateListModel::GetCount()
{
	return static_cast<int32_t>(s_stateTable.size());
}

const wchar_t *StateListModel::GetLabel(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return SignupGetString(IDParam("", 0xAF471967U));
	return s_stateTable[index].name.c_str();
}

const char *StateListModel::GetCode(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return s_stateTable[index].code.c_str();
}

void CityListModel::BindState(int32_t stateIndex)
{
	if (stateIndex >= 0 && stateIndex < static_cast<int32_t>(s_stateTable.size()))
		m_state = &s_stateTable[stateIndex];
	else
		m_state = NULL;
	m_selectedIndex = -1;
}

int32_t CityListModel::GetCount()
{
	return (m_state != NULL) ? static_cast<int32_t>(m_state->cities.size()) : 0;
}

const wchar_t *CityListModel::GetLabel(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return SignupGetString(IDParam("", 0xAF471967U));
	return m_state->cities[index].name.c_str();
}

const char *CityListModel::GetCode(int32_t index)
{
	if (index < 0 || index >= GetCount())
		return NULL;
	return m_state->cities[index].code.c_str();
}

/* ---- Address fields & AddressModel ---- */

uint32_t AddressFieldBase::GetLabelRcoId() const
{
	if (m_fieldId < 0 || m_fieldId >= 7)
		return 0;

	const uint32_t taiwan = 0x7774U;
	const uint32_t hongKong = 0x6B68U;
	const uint32_t korea = 0x726BU;
	if (m_fieldId == 4) {
		if (s_addressCountry.EqualsCodeRaw(&taiwan))
			return RCO_MSG_STATE_TW;
		if (s_addressCountry.EqualsCodeRaw(&hongKong))
			return RCO_MSG_STATE_HK;
	} else if (m_fieldId == 1) {
		if (s_addressCountry.EqualsCodeRaw(&korea))
			return RCO_MSG_ADDR1_KR;
	} else if (m_fieldId == 2) {
		if (s_addressCountry.EqualsCodeRaw(&korea))
			return RCO_MSG_ADDR2_KR;
	}
	return s_addressFieldRcoIds[m_fieldId];
}

const wchar_t *AddressCountryField::GetText() const
{
	if (g_signupRegion != NULL)
		return g_signupRegion->m_country.GetLabel(g_signupRegion->m_country.m_selectedIndex);
	return L"";
}

void AddressCountryField::GetUtf8(paf::string *out) const
{
	const SignupCountryEntry *entry = s_addressCountry.GetEntry(s_addressCountry.m_selectedIndex);
	*out = reinterpret_cast<const char *>(entry);
}

static AddressFieldBase *CloneAddressField(const AddressFieldBase *src)
{
	if (src == NULL)
		return NULL;
	if (src->m_kind == ADDR_FIELD_TEXT) {
		const AddressTextField *textSrc = static_cast<const AddressTextField *>(src);
		AddressTextField *copy = new AddressTextField(
			textSrc->m_fieldId, textSrc->m_text.m_maxLen, textSrc->m_text.m_fieldType);
		copy->m_text.SetWide(textSrc->m_text.m_buf);
		return copy;
	}
	if (src->m_kind == ADDR_FIELD_LIST) {
		if (src->m_fieldId == 3) {
			const AddressStateField *stateSrc = static_cast<const AddressStateField *>(src);
			AddressStateField *copy = new AddressStateField();
			copy->m_state.m_selectedIndex = stateSrc->m_state.m_selectedIndex;
			copy->m_reserved = stateSrc->m_reserved;
			return copy;
		}
		const AddressCityField *citySrc = static_cast<const AddressCityField *>(src);
		AddressCityField *copy = new AddressCityField();
		copy->m_city.m_selectedIndex = citySrc->m_city.m_selectedIndex;
		copy->m_city.m_state = citySrc->m_city.m_state;
		return copy;
	}
	return new AddressCountryField();
}

AddressModel::AddressModel(const AddressModel &src)
	: m_status(src.m_status),
	  m_error(src.m_error)
{
	for (int32_t i = 0; i < 7; ++i)
		m_fields[i] = CloneAddressField(src.m_fields[i]);
	for (int32_t i = 0; i < 7; ++i) {
		int32_t fieldIdx = s_addressFieldOrder[g_addressFormatIndex][i];
		if (fieldIdx < 0)
			break;
		m_activeFields.push_back(m_fields[fieldIdx]);
	}
}

void AddressModel::InitFields()
{
	s_addressCountry.m_selectedIndex = g_signupRegion->m_country.m_selectedIndex;

	m_fields[0] = new AddressTextField(0, 32, 0);
	m_fields[1] = new AddressTextField(1, 32, 0);
	m_fields[2] = new AddressTextField(2, 32, 0);
	if (SignupStateTableHasCities())
		m_fields[3] = new AddressStateField();
	else
		m_fields[3] = new AddressTextField(3, 32, 0);
	if (s_stateTable.size() != 0)
		m_fields[4] = new AddressCityField();
	else
		m_fields[4] = new AddressTextField(4, 32, 0);
	m_fields[5] = new AddressTextField(5, 10, g_postalInputMode);
	m_fields[6] = new AddressCountryField();

	for (int32_t i = 0; i < 7; ++i) {
		int32_t fieldIdx = s_addressFieldOrder[g_addressFormatIndex][i];
		if (fieldIdx < 0)
			break;
		m_activeFields.push_back(m_fields[fieldIdx]);
	}
}
