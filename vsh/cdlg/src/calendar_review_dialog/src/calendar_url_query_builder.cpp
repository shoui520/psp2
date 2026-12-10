/*
 * Sony CalendarCore URL query parameter builder (0x81053c40..0x8105454c).
 */
#include "calendar_nsx_types.h"

static const paf::string kUrlQueryGet("GET");
static const paf::string kUrlQueryFields("fields");
static const paf::string kUrlQueryEntry("entry");
static const paf::string kUrlQueryUpdatedMin("updated-min");
static const paf::string kUrlQueryMaxResults("max-results");
static const paf::string kUrlQueryShowDeleted("showdeleted");
static const paf::string kUrlQueryGCalUid("gCal:uid");
static const paf::string kUrlQueryGdEventStatus("gd:eventStatus");

CalUrlQueryParam::CalUrlQueryParam(const paf::string &key,
				   const paf::vector<paf::string> &values,
				   const paf::string &group)
{
	m_key = key;
	m_group = group;
	m_values = values;
}

CalUrlQueryParam::CalUrlQueryParam(const paf::string &key, const paf::string &value)
{
	m_key = key;
	m_group = "";
	paf::vector<paf::string> vals;
	vals.push_back(value);
	m_values = vals;
}

void CalUrlQueryParam::AppendTo(paf::string &out)
{
	if (m_values.size() == 0)
		return;

	if (!m_group.empty()) {
		out.append(m_key + "=" + m_group + "(");
		for (paf::vector<paf::string>::iterator it = m_values.begin();
		     it != m_values.end(); ++it) {
			if (it != m_values.begin())
				out += ",";
			out.append(*it);
		}
		out += ")";
	} else {
		out.append(m_key + "=" + m_values.at(0));
	}
}

int CalBuildUrlQueryString(paf::vector<CalUrlQueryParam> &params, paf::string &out)
{
	paf::vector<CalUrlQueryParam>::iterator it = params.begin();
	if (it != params.end()) {
		out += "?";
		for (;;) {
			it->AppendTo(out);
			++it;
			if (it == params.end())
				break;
			out += "&";
		}
	}
	return 0;
}
