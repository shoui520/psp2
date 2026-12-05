/*
 * SceTwitterDialogPlugin: TwitterSession REST/image client wrapper.
 */
#include <stddef.h>
#include <stdint.h>
#include <scetypes.h>
#include <std/string.h>
#include "tw_lx_api.h"
#include "tw_image_loader.h"
#include "twitter_dialog.h"

using namespace paf;

/* LxTwitterUser */
__attribute__((noinline)) LxTwitterUser::LxTwitterUser(const LxVariant *variant)
	: m_variant(variant)
{
}

__attribute__((noinline)) const LxString &LxTwitterUser::GetProfileImageUrl() const
{
	const LxVariant &imgUrl = LxVariantGetMember(*m_variant, LxString("profile_image_url"));

	if (imgUrl.m_type == LxVariant::TYPE_STRING && imgUrl.m_value.strVal != NULL)
		return *imgUrl.m_value.strVal;
	return g_lxEmptyStringObj;
}

/* TwitterSession */
TwitterSession::TwitterSession()
	: m_profileImageUrl(), m_screenName()
{
	LxLoginSession session;

	session.InitHeap();
}

TwitterSession::~TwitterSession()
{
	m_profileImageUrl.Assign(NULL, 0);
	m_screenName.Assign(NULL, 0);
	LxLoginSession session;

	session.TermHeap();
}

void TwitterSession::Init(Plugin *plugin)
{
	LxLoginSession session;

	session.Init(plugin);
}

void TwitterSession::Term()
{
	LxLoginSession session;

	session.Term();
}

LxString TwitterSession::ReplaceNormalWithBigger(const LxString &url) const
{
	const char *str = url.CStr();
	const char *pos = NULL;

	if (str != NULL) {
		for (const char *p = str; (p = sce_paf_strchr(p, '_')) != NULL; ++p) {
			if (sce_paf_strncmp(p, "_normal", 7) == 0) {
				pos = p;
				break;
			}
		}
	}
	if (pos == NULL)
		return url;
	SceSize prefixLen = (SceSize)(pos - str);
	LxString out(url);

	out.Replace(prefixLen, 7, "_bigger", 0, 7);
	return out;
}

SceInt32 TwitterSession::VerifyAccount(TwJobItem *job, LxString &outProfileUrl,
				       LxString &outScreenName, LxString &outErrorMsg)
{
	LxJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	SceInt32 ret = client.VerifyCredentials(json);

	if (ret >= 0) {
		LxTwitterUser user(&json);
		const LxString &imgUrl = user.GetProfileImageUrl();

		if (!imgUrl.Empty())
			outProfileUrl = ReplaceNormalWithBigger(imgUrl);

		const LxVariant &name = LxVariantGetMember(json, LxString("screen_name"));

		if (name.m_type == LxVariant::TYPE_STRING && name.m_value.strVal != NULL)
			outScreenName = *name.m_value.strVal;
	} else {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

SceInt32 TwitterSession::VerifyAccount(TwJobItem *job, LxString &outErrorMsg)
{
	return VerifyAccount(job, m_profileImageUrl, m_screenName, outErrorMsg);
}

SceInt32 TwitterSession::GetMediaConfig(TwJobItem *job, SceInt32 *outCharsPerMedia,
					SceInt32 *outShortUrlLen,
					SceInt32 *outShortUrlHttpsLen,
					LxString &outErrorMsg)
{
	LxJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	SceInt32 ret = client.GetConfiguration(json);

	if (ret == 0) {
		const LxVariant &media = LxVariantEnsureMember(
			json, LxString("characters_reserved_per_media"));
		const LxVariant &httpLen =
			LxVariantEnsureMember(json, LxString("short_url_length"));
		const LxVariant &httpsLen =
			LxVariantEnsureMember(json, LxString("short_url_length_https"));

		*outCharsPerMedia = (SceInt32)media.m_value.intVal;
		*outShortUrlLen = (SceInt32)httpLen.m_value.intVal;
		*outShortUrlHttpsLen = (SceInt32)httpsLen.m_value.intVal;
	} else {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

SceInt32 TwitterSession::DownloadFaceIcon(TwJobItem *job,
					  intrusive_ptr<graph::Surface> &outSurface,
					  LxString &outErrorMsg)
{
	(void)outErrorMsg;
	graph::Surface::LoadOption opt;

	opt.scale.w = 78;
	opt.scale.h = 78;
	opt.keep_aspect = true;
	opt.resize_type = image::ImageResizeType_NearestNeighbor;
	opt.image_order = (ImageOrder)-1;
	return TwLoadImageSurface(outSurface, m_profileImageUrl.CStr(), opt, job);
}

SceInt32 TwitterSession::PostStatus(TwJobItem *job, const char *statusText,
				    const char *mediaPath, LxString &outErrorMsg)
{
	LxJobAbortCondition abortCond(job);
	LxOAuthConfig config(&abortCond, 0);
	LxTwitterApiClient client(config);
	LxVariant json;
	LxTweetOptions opts;

	if (mediaPath != NULL && mediaPath[0] != '\0')
		opts.mediaPath.Assign(mediaPath, sce_paf_strlen(mediaPath));

	SceInt32 ret = client.PostTweet(json, statusText, opts);

	if (ret < 0) {
		SceInt32 httpStatus = 0;

		LxTwitterApiClient::ExtractHttpError(json, &httpStatus, outErrorMsg);
	}
	return ret;
}

__attribute__((noinline)) const char *TwitterSession::GetScreenName() const
{
	return m_screenName.CStr();
}
