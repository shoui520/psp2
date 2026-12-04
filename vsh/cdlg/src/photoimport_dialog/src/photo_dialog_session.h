/*
 * ScePhotoImportDialogPlugin: Dialog session state machine, import parameter
 * validation, mount-point management (ux0:/picture <-> photo0:), DB recovery
 * coordination, and ScePhotoImportDialogItemData packaging (0x8100000A..0x8100267C).
 */
#ifndef PHOTOIMPORT_PHOTO_DIALOG_SESSION_H
#define PHOTOIMPORT_PHOTO_DIALOG_SESSION_H

#include <scetypes.h>
#include <common_dialog.h>
#include <photoimport_dialog.h>
#include <std/string>
#include <std/vector>
#include <plugin.h>
#include "photo_db.h"
#include "photo_query_builder.h"

enum PhotoDialogSessionState {
	PHOTO_SESSION_UNINITIALIZED = 0,
	PHOTO_SESSION_MOUNTING,
	PHOTO_SESSION_OPENING_DB,
	PHOTO_SESSION_RECOVERING_DB,
	PHOTO_SESSION_BROWSING,
	PHOTO_SESSION_RESOLVING_RESULT,
	PHOTO_SESSION_SHOWING_ERROR,
	PHOTO_SESSION_COMPLETED,
	PHOTO_SESSION_CANCELED
};

struct PhotoImportNormalizedConfig {
	PhotoImportNormalizedConfig()
		: dialogMode(0)
		, visibleCategoryMask(SCE_PHOTOIMPORT_DIALOG_CATEGORY_DEFAULT)
		, allowedCodecMask(0xFFFFFFFFu)
		, maxSelectCount(SCE_PHOTOIMPORT_DIALOG_MAX_ITEM_NUM)
		, multiSelect(false)
		, includeVideo(false)
		, includePanorama(true)
		, usePhotoMount(true)
		, drawPriority(0)
	{
		bgColor.r = 38;
		bgColor.g = 40;
		bgColor.b = 40;
		bgColor.a = 255;
	}

	SceInt32 dialogMode;
	SceUInt32 visibleCategoryMask;
	SceUInt32 allowedCodecMask;
	SceUInt32 maxSelectCount;
	bool multiSelect;
	bool includeVideo;
	bool includePanorama;
	bool usePhotoMount;
	SceInt32 drawPriority;
	SceCommonDialogColor bgColor;
	paf::string mountPoint;
	paf::string dbPath;
	paf::string initialCategory;
};

class PhotoImportDialogSession {
public:
	PhotoImportDialogSession(paf::Plugin *plugin);
	~PhotoImportDialogSession();

	SceInt32 ConfigureFromPluginArgs(const ScePhotoImportDialogParam *param,
					 SceInt32 drawPriority,
					 const SceCommonDialogColor *bgColor);
	SceInt32 MountPhotoStorage();
	void UnmountPhotoStorage();
	SceInt32 OpenAndVerifyDatabase(PhotoDBManager *dbManager);
	SceInt32 HandleDatabaseError(PhotoDBManager *dbManager, SceInt32 dbError);
	SceInt32 CommitSelection(PhotoDBManager *dbManager, SceInt64 mrid,
				 ScePhotoImportDialogResult &outResult,
				 ScePhotoImportDialogItemData &outItemData);
	void CancelSession();
	void OnFrameUpdate(float deltaSeconds);
	SceInt32 BuildSortMenuOptions(SceInt32 viewKind,
				      paf::vector<PhotoSortOrder> &outOrders,
				      paf::vector<paf::wstring> &outLabels) const;
	SceInt32 BuildTimezoneGroupedQuery(SceInt32 tzOffsetMinutes,
					   bool groupByYear,
					   PhotoSortOrder sortOrder,
					   paf::string &outSql) const;
	SceInt32 CollectCategoryPreviewMrids(PhotoDBManager *dbManager,
					     const paf::string &whereClause,
					     SceUInt32 maxThumbs,
					     paf::vector<SceInt64> &outMrids) const;
	SceInt32 QueryDatabaseSummaryCounts(PhotoDBManager *dbManager,
					    SceInt32 &outTotalPhotos,
					    SceInt32 &outCameraPhotos,
					    SceInt32 &outScreenshots,
					    SceInt32 &outPlaylists) const;

	PhotoDialogSessionState GetState() const { return m_state; }
	const PhotoImportNormalizedConfig &GetConfig() const { return m_config; }
	const paf::string &GetActiveMountPoint() const { return m_activeMountPoint; }
	SceInt32 GetLastError() const { return m_lastError; }
	bool IsFinished() const;
	bool IsStorageMounted() const { return m_storageMounted; }

	static SceInt32 ValidateImportParam(const ScePhotoImportDialogParam *param);
	static SceUInt32 ResolveVisibleCategories(const ScePhotoImportDialogParam *param);
	static SceUInt32 ResolveAllowedCodecs(const ScePhotoImportDialogParam *param);
	static ScePhotoImportDialogFormatType CodecToFormatType(SceInt32 codecType);
	static ScePhotoImportDialogOrientation IntToOrientation(SceInt32 orientationType);
	static void FillItemDataFromRecord(const PhotoRecordInfo &record,
					   ScePhotoImportDialogItemData &outItemData);

private:
	void TransitionTo(PhotoDialogSessionState nextState);
	bool ProbeDatabaseReadable(const char *path) const;

	paf::Plugin *m_plugin;
	PhotoDialogSessionState m_state;
	PhotoImportNormalizedConfig m_config;
	paf::string m_activeMountPoint;
	SceInt32 m_lastError;
	SceInt32 m_recoveryAttempts;
	SceUInt32 m_frameCounter;
	float m_elapsedSeconds;
	bool m_storageMounted;
	ScePhotoImportDialogResult m_committedResult;
	ScePhotoImportDialogItemData m_committedItemData;
};

#endif
