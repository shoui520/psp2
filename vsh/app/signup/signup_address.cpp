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

static paf::vector<SignupStateListEntry> s_stateTable((paf::allocator<SignupStateListEntry>()));
SignupCountryModel s_addressCountry;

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
		AddressFieldBase *stateField = info->m_address.m_fields[4];
		if (stateField->m_kind == ADDR_FIELD_LIST)
			stateIdx = static_cast<AddressListFieldBase *>(stateField)->GetListModel()->m_selectedIndex;
		AddressFieldBase *cityField = info->m_address.m_fields[3];
		if (cityField->m_kind == ADDR_FIELD_LIST)
			cityIdx = static_cast<AddressListFieldBase *>(cityField)->GetListModel()->m_selectedIndex;
	}
	int32_t ret = SignupStateTableLoad(buf, size);
	if (ret < 0)
		return ret;
	if (stateIdx >= 0)
		info->m_address.SetListSelection(info->m_address.m_fields[4], stateIdx);
	if (cityIdx >= 0)
		info->m_address.SetListSelection(info->m_address.m_fields[3], cityIdx);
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

	if (s_stateTable.limit < ctx.count)
		s_stateTable.reserve(ctx.count);
	for (uint32_t i = 0; i < ctx.count; ++i) {
		NpCommerceStateEntry stateRaw;
		ret = SceNpCommerce2_C3B1179E(&ctx, i, &stateRaw);
		if (ret < 0)
			return ret;

		SignupStateListEntry stateEntry;
		stateEntry.code.assign(stateRaw.code, stateRaw.code != NULL ? sce_paf_strlen(stateRaw.code) : 0);
		paf::common::Utf8ToUtf16(stateRaw.name, &stateEntry.name);

		for (uint32_t j = 0; j < stateRaw.cityCount; ++j) {
			NpCommerceCityEntry cityRaw;
			ret = SceNpCommerce2_F682B145(&stateRaw, j, &cityRaw);
			if (ret < 0)
				return ret;
			SignupCityEntry cityEntry;
			cityEntry.code.assign(cityRaw.code, cityRaw.code != NULL ? sce_paf_strlen(cityRaw.code) : 0);
			paf::common::Utf8ToUtf16(cityRaw.name, &cityEntry.name);
			stateEntry.cities.push_back(cityEntry);
		}
		s_stateTable.push_back(stateEntry);
	}
	return 0;
}

bool SignupStateTableHasCities()
{
	return s_stateTable.count > 0 && s_stateTable.ptr != NULL &&
	       s_stateTable.ptr[0].cities.count != 0;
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
	ListModel *list = &s_addressCountry;
	return list->GetLabel(list->m_selectedIndex);
}

void AddressCountryField::GetUtf8(paf::string *out) const
{
	const SignupCountryEntry *entry = s_addressCountry.GetEntry(s_addressCountry.m_selectedIndex);
	*out = reinterpret_cast<const char *>(entry);
}

bool AddressCountryField::IsEmpty() const
{
	return s_addressCountry.m_selectedIndex < 0;
}

AddressModel::AddressModel(const AddressModel &src)
{
	m_fields[0] = new AddressLine1Field(*static_cast<const AddressLine1Field *>(src.m_fields[0]));
	m_fields[1] = new AddressLine2Field(*static_cast<const AddressLine2Field *>(src.m_fields[1]));
	m_fields[2] = new AddressLine3Field(*static_cast<const AddressLine3Field *>(src.m_fields[2]));
	if (SignupStateTableHasCities())
		m_fields[3] = new AddressCityField(*static_cast<const AddressCityField *>(src.m_fields[3]));
	else
		m_fields[3] = new AddressCityTextField(*static_cast<const AddressCityTextField *>(src.m_fields[3]));
	if (s_stateTable.size() != 0)
		m_fields[4] = new AddressStateField(*static_cast<const AddressStateField *>(src.m_fields[4]));
	else
		m_fields[4] = new AddressStateTextField(*static_cast<const AddressStateTextField *>(src.m_fields[4]));
	m_fields[5] = new AddressPostalField(*static_cast<const AddressPostalField *>(src.m_fields[5]));
	m_fields[6] = new AddressCountryField(*static_cast<const AddressCountryField *>(src.m_fields[6]));

	const int32_t *fieldIdx = s_addressFieldOrder[g_addressFormatIndex];
	for (int32_t i = 0; i < 7; ++i, ++fieldIdx) {
		if (*fieldIdx == -1)
			break;
		m_activeFields.push_back(m_fields[*fieldIdx]);
	}
	m_status = src.m_status;
	m_error = src.m_error;
}

void AddressModel::InitFields()
{
	s_addressCountry.m_selectedIndex = g_signupRegion->m_country.m_selectedIndex;

	m_fields[0] = new AddressLine1Field();
	m_fields[1] = new AddressLine2Field();
	m_fields[2] = new AddressLine3Field();
	if (SignupStateTableHasCities())
		m_fields[3] = new AddressCityField();
	else
		m_fields[3] = new AddressCityTextField();
	if (s_stateTable.size() != 0)
		m_fields[4] = new AddressStateField();
	else
		m_fields[4] = new AddressStateTextField();
	m_fields[5] = new AddressPostalField(g_postalInputMode);
	m_fields[6] = new AddressCountryField();

	const int32_t *fieldIdx = s_addressFieldOrder[g_addressFormatIndex];
	for (int32_t i = 0; i < 7; ++i, ++fieldIdx) {
		if (*fieldIdx == -1)
			break;
		m_activeFields.push_back(m_fields[*fieldIdx]);
	}
}
