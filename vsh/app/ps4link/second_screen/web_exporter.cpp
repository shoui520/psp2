#include "second_screen.h"
#include <std/stdio.h>
#include <std/string.h>
#include <libbase64.h>

using paf::Url;
using paf::string;
using paf::ui::WebView;

WebExporter *g_webExporter;

static string BuildImageChunkJs(int index, const string &chunk)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)index);
	return string("javascript:") + "scePsApp2ndScreenExImage" + "[" + string(buf) + "]='" +
	       chunk + "';";
}

size_t GetWebExporterChunkSize()
{
	size_t overhead = BuildImageChunkJs(999999, string("")).size();
	size_t avail = 2048 - overhead;
	if (avail >= 78)
		return 57 * (avail / 78);
	return 0;
}

static string BuildArrayInitJs(int count)
{
	char buf[64];
	sce_paf_snprintf(buf, sizeof(buf), "%lld", (long long)count);
	return string("javascript:") + "var " + "scePsApp2ndScreenExImage" + "=new Array(" +
	       string(buf) + ");";
}

static string BuildSuccessJs(const string &callback, int format)
{
	string ext;
	if (format == 1)
		ext = "jpg";
	else
		ext = "png";
	return string("javascript:") + callback + "('data:image/" + ext + ";base64,' + " +
	       "scePsApp2ndScreenExImage" + ".join(''));" + "scePsApp2ndScreenExImage" + "=null;";
}

static string BuildFinishErrorJs(const string &callback, int errCode)
{
	string js = string("javascript:") + callback + "('error:";
	const char *msg;
	switch (errCode) {
	case 2:
		msg = "user canceled";
		break;
	case 3:
		msg = "busy";
		break;
	case 4:
		msg = "exceeded";
		break;
	case 5:
		msg = "unknown format";
		break;
	default:
		msg = "unknown";
		break;
	}
	return js + msg + "');" + "scePsApp2ndScreenExImage" + "=null;";
}

WebExporter::WebExporter(const WebExporterParam &param)
	: m_view(param.view), m_callback(param.callback),
	  m_format(param.format), m_totalSize(param.totalSize),
	  m_workBuf(NULL), m_written(0), m_chunkIndex(0)
{
	size_t chunkBytes = GetWebExporterChunkSize();
	m_workBuf = WebBridgeMemBlock::Create(
		"sceSecondScreenWebExporter", 1, 4 * ((chunkBytes + 2) / 3) + 1);
}

WebExporter::~WebExporter()
{
	if (m_workBuf != NULL) {
		WebBridgeMemBlock::Destroy(m_workBuf);
		m_workBuf = NULL;
	}
}

uint32_t WebExporter::GetChunkCount() const
{
	size_t chunkBytes = GetWebExporterChunkSize();
	return (uint32_t)((m_totalSize + chunkBytes - 1) / chunkBytes);
}

WebExporter *WebExporter::Start(const WebExporterParam &param)
{
	WebExporter *exp = new WebExporter(param);
	if (exp == NULL)
		return NULL;
	if (exp->m_workBuf == NULL) {
		delete exp;
		return NULL;
	}
	if (exp->GetChunkCount() > 1000000) {
		delete exp;
		return NULL;
	}
	exp->m_written = 0;
	exp->m_chunkIndex = 0;

	string js = BuildArrayInitJs((int)exp->GetChunkCount());
	int ret = exp->m_view->LoadUrl(Url(js));
	if (ret < 0) {
		delete exp;
		return NULL;
	}
	g_webExporter = exp;
	return exp;
}

int WebExporter::SendFinish(int errCode)
{
	m_written = 0;
	m_chunkIndex = 0;
	if (errCode == 1)
		return 0;

	string js;
	if (errCode == 0) {
		js = BuildSuccessJs(m_callback, m_format);
	} else if (errCode < 0 || errCode >= 7) {
		js = BuildFinishErrorJs(m_callback, 6);
	} else {
		js = BuildFinishErrorJs(m_callback, errCode);
	}
	return m_view->LoadUrl(Url(js));
}

int WebExporter::Finish(WebExporter *exp, int errCode)
{
	int ret = exp->SendFinish(errCode);
	delete exp;
	g_webExporter = NULL;
	return ret;
}

int WebExporter::WriteChunk(const void *data, size_t size)
{
	if (size == 0)
		return 0;
	sceBase64Encoder(static_cast<char *>(m_workBuf->m_base), data, (SceUInt32)size);
	string encoded(static_cast<const char *>(m_workBuf->m_base));
	string js = BuildImageChunkJs(m_chunkIndex, encoded);
	int ret = m_view->LoadUrl(Url(js));
	if (ret >= 0) {
		m_written += size;
		m_chunkIndex++;
	}
	return ret;
}

int WebExporter::Write(WebExporter *exp, const void *data, size_t size)
{
	return exp->WriteChunk(data, size);
}
