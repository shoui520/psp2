/*
 * SceInvitationDlgImplPlugin (vs0:sys/external/libcdlg_invitation_impl.suprx):
 * Shared formatting, lowercase, and surface decode utilities (0x810269a8..0x81026dc0).
 */
#include <stddef.h>
#include <string.h>
#include <scetypes.h>
#include <std/stdio.h>
#include <std/stdlib.h>
#include <std/string.h>
#include <wchar.h>
#include <rtc/rtc.h>
#include <datetime/datetime.h>
#include <graphics/surface/surface.h>
#include "si_common.h"

namespace si_dlg {

paf::wstring FormatUtcDateTime(SceUInt64 utcTick, const wchar_t *fmt)
{
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcTick, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, fmt, false);
	return paf::wstring(buf);
}

paf::wstring FormatCurrentLocalDateTime()
{
	SceUInt64 nowUtc = 0;
	paf::rtc::GetCurrentTick(&nowUtc);
	SceUInt64 utcCopy = nowUtc;
	SceUInt64 localTick = 0;
	paf::rtc::DateTime dt;
	paf::rtc::ConvertUtcToLocalTime(&utcCopy, &localTick);
	paf::rtc::ConvertTickToDateTime(&localTick, &dt, NULL);

	paf::datetime::DateTime pdt(dt.year, dt.month, dt.day,
				    dt.hour, dt.minute, dt.second, 0);
	wchar_t buf[64];
	buf[0] = L'\0';
	memset(&buf[1], 0, sizeof(buf) - sizeof(wchar_t));
	pdt.Format(buf, 64, L"%x %X", false);
	return paf::wstring(buf);
}

paf::string ToLowerAscii(const paf::string &src)
{
	SceSize allocSize = src.size() + 1;
	char *buf = static_cast<char *>(sce_paf_malloc(allocSize));
	if (buf != NULL)
		sce_paf_memset(buf, 0, allocSize);

	if (buf == NULL)
		return paf::string("");

	sce_paf_strncpy(buf, src.c_str(), src.size());
	SceSize len = src.size();
	for (SceSize i = 0; i < len; ++i) {
		if (buf[i] >= 'A' && buf[i] <= 'Z')
			buf[i] = static_cast<char>(buf[i] + 32);
	}
	paf::string out(buf);
	sce_paf_free(buf);
	return out;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromFile(
	paf::common::SharedPtr<paf::File> &file, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::intrusive_ptr<paf::graph::Surface> surf;
	if (!file) {
		*outError = -1;
		return surf;
	}

	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	surf = paf::graph::Surface::Load(plugin->m_surface_pool, file, &opt);
	file->Close();
	file.reset();
	return surf;
}

paf::intrusive_ptr<paf::graph::Surface> DecodeSurfaceFromBuffer(
	const void *buf, SceInt64 size, paf::Plugin *plugin,
	SceInt32 *outError, void *cancelCtx, SceInt32 kind)
{
	*outError = 0;
	paf::graph::Surface::LoadOption opt;
	opt.cancel_userdata = cancelCtx;
	opt.keep_aspect = true;
	opt.resize_type = paf::image::ImageResizeType_Linear;
	if (kind == 2) {
		opt.scale.w = 96;
		opt.scale.h = 96;
	} else if (kind == 3) {
		opt.scale.w = 220;
		opt.scale.h = 124;
	}

	return paf::graph::Surface::Load(
		plugin->m_surface_pool, const_cast<void *>(buf), size, &opt);
}

} /* namespace si_dlg */
