/*
 * Extended common dialogs for ScePsnMail:
 *   CalendarReviewDialog (0x8105394C..0x81053C8C)
 *   CameraImportDialog   (0x81053C8C..0x8105452C)
 *   ProgressDialog       (0x8105590E..0x81055F44)
 *   NetCheckDialog       (0x81055F44..0x81056198)
 *   PhotoImportDialog    (0x81056198..0x8105655C)
 *   PhotoReviewDialog    (0x8105655C..0x810568CA)
 *   ProfileDialog        (0x810568CA..0x81056C16)
 */
#ifndef VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOGS_EXT_H
#define VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOGS_EXT_H

#include <stdint.h>
#include <scetypes.h>
#include <std/string>
#include <std/memory>
#include <thread/thread.h>
#include <widget/w_button_base.h>
#include <widget/w_dialog.h>
#include <photoimport_dialog.h>
#include <vsh/app/common/include/common_gui_dialog/common_gui_dialog.h>
#include "common/include/mail_dialog.h"

/* the photo review dialog's errors */
enum {
	PHOTO_REVIEW_ERROR_DECODE = 0x80103701u,
	PHOTO_REVIEW_ERROR_NO_SPACE = 0x80103702u,
	PHOTO_REVIEW_ERROR_UNSUPPORTED_FILE = 0x80103705u
};

/* the calendar review dialog's errors: the first and the last of those it returns for the file */
enum {
	CALENDAR_REVIEW_ERROR_FILE_FIRST = 0x80108901u,
	CALENDAR_REVIEW_ERROR_FILE_LAST = 0x80108905u
};

namespace mail {

class Address;

/* CalendarReviewDialog (0x34 bytes, dialogId 0x105) */
class CalendarReviewDialog : public MailDialogBase {
public:
	CalendarReviewDialog(const paf::string &filePath, bool readOnly)
		: MailDialogBase()
		, m_isRegistered(false)
		, m_result(0)
		, m_filePath(filePath)
		, m_readOnly(readOnly)
		, m_memBlockId(-1)
		, m_memBase(NULL)
	{
	}
	virtual ~CalendarReviewDialog()
	{
	}

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x105; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static int32_t Show(const paf::string &filePath, bool readOnly);
	void OnUpdate();
	static void OnUpdateCb(void *arg);

	bool m_isRegistered;		/* +0x15 */
	int32_t m_result;		/* +0x18 */
	paf::string m_filePath;		/* +0x1C */
	bool m_readOnly;		/* +0x28 */
	SceUID m_memBlockId;		/* +0x2C */
	void *m_memBase;		/* +0x30 */
};

/* CameraImportDialog (0x44 bytes, dialogId 0x103) */
class CameraImportDialog : public MailDialogBase, public paf::thread::Thread {
public:
	CameraImportDialog();
	virtual ~CameraImportDialog();

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x103; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();
	virtual void EntryFunction();

	static int32_t Show();
	static int32_t GetImportedFilePath(paf::intrusive_ptr<paf::common::RefObj> obj,
					   paf::string *outPath);

	bool m_isOpen;			/* +0x23 (packed after Thread) */
	int32_t m_result;		/* +0x24 */
	paf::string m_filePath;		/* +0x28 */
	SceUID m_workMemId;		/* +0x34 */
	SceUID m_outMemId;		/* +0x38 */
	void *m_workBase;		/* +0x3C */
	void *m_outBase;		/* +0x40 */
};

/* ProgressDialog (0x4C bytes, dialogId 0x201) */
class ProgressDialog : public MailDialogBase {
public:
	ProgressDialog(CommonGuiDialogLayout layout,
				       uint32_t msgId, uint32_t btnId,
				       int32_t okEventId, int32_t cancelEventId,
				       uint32_t delaySec, int32_t maxValue, int32_t labelMode)
		: MailDialogBase()
		, m_layout(layout)
		, m_msgId(msgId)
		, m_btnId(btnId)
		, m_okEventId(okEventId)
		, m_cancelEventId(cancelEventId)
		, m_delaySec(delaySec)
		, m_maxValue(maxValue)
		, m_labelMode(labelMode)
		, m_dialogId(-1)
		, m_dialogWidget(NULL)
		, m_result(-1)
	{
	}
	virtual ~ProgressDialog()
	{
		Close();
	}

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x201; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static int32_t Show(CommonGuiDialogLayout layout,
			    uint32_t msgId, uint32_t btnId,
			    int32_t okEventId, int32_t cancelEventId,
			    uint32_t delaySec, bool flag, int32_t requestId,
			    int32_t maxValue, int32_t labelMode);
	static void UpdateProgress(const paf::IDParam &requestId, int32_t value,
				   bool anim, bool closeOnDone);

	int32_t OpenCommonDialog();
	void OnDialogButton(int32_t value, int32_t button);
	static void OnDialogButtonCb(int32_t value, int32_t button, void *userData);
	static void OnDelayTimerCb(int32_t eventId, paf::ui::Handler *handler,
				   paf::ui::Event *ev, void *userData);

	CommonGuiDialogLayout m_layout;	/* +0x18 */
	uint32_t m_msgId;		/* +0x24 */
	uint32_t m_btnId;		/* +0x28 */
	int32_t m_okEventId;		/* +0x2C */
	int32_t m_cancelEventId;	/* +0x30 */
	uint32_t m_delaySec;		/* +0x34 */
	int32_t m_maxValue;		/* +0x38 */
	int32_t m_labelMode;		/* +0x3C */
	int32_t m_dialogId;		/* +0x40 */
	paf::ui::Dialog *m_dialogWidget;/* +0x44 */
	int32_t m_result;		/* +0x48 */
};

/* NetCheckDialog (0x1C bytes, dialogId 0x101) */
class NetCheckDialog : public MailDialogBase {
public:
	NetCheckDialog()
		: MailDialogBase()
		, m_isRegistered(false)
		, m_result(0)
	{
	}
	virtual ~NetCheckDialog()
	{
	}

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x101; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static int32_t Show();
	int32_t AbortIfRunning();
	void OnUpdate();
	static void OnUpdateCb(void *arg);

	bool m_isRegistered;		/* +0x15 */
	int32_t m_result;		/* +0x18 */
};

/* PhotoImportDialog (0x30 bytes, dialogId 0x103) */
class PhotoImportDialog : public MailDialogBase {
public:
	PhotoImportDialog()
		: MailDialogBase()
		, m_isRegistered(false)
		, m_result(0)
		, m_items(NULL)
		, m_filePath()
	{
	}
	virtual ~PhotoImportDialog()
	{
		sce_paf_free(m_items);
	}

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x103; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static int32_t Show();
	static int32_t GetImportedFilePath(paf::intrusive_ptr<paf::common::RefObj> obj,
					   paf::string *outPath);
	void OnUpdate();
	static void OnUpdateCb(void *arg);

	bool m_isRegistered;		/* +0x15 */
	int32_t m_result;		/* +0x18 */
	ScePhotoImportDialogItemData *m_items;	/* +0x1C */
	paf::string m_filePath;		/* +0x20 */
	SceUID m_memBlockId;		/* +0x2C: not used */
};

/* PhotoReviewDialog (0x40 bytes, dialogId 0x104) */
class PhotoReviewDialog : public MailDialogBase {
public:
	PhotoReviewDialog(const paf::string &filePath, const paf::string &title,
			  bool readOnly);
	virtual ~PhotoReviewDialog();

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x104; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static int32_t Show(const paf::string &filePath, const paf::string &title,
			    bool readOnly);
	void OnUpdate();
	static void OnUpdateCb(void *arg);

	bool m_isRegistered;		/* +0x15 */
	int32_t m_result;		/* +0x18 */
	paf::string m_filePath;		/* +0x1C */
	paf::string m_title;		/* +0x28 */
	SceUID m_memBlockId;		/* +0x34 */
	void *m_memBase;		/* +0x38 */
	bool m_readOnly;		/* +0x3C */
};

/* ProfileDialog (0x24 bytes, dialogId 0x106) */
class ProfileDialog : public MailDialogBase {
public:
	explicit ProfileDialog(paf::intrusive_ptr<Address> address);
	virtual ~ProfileDialog()
	{
	}

	virtual int32_t GetResult() const { return m_result; }
	virtual uint32_t GetDialogId() const { return 0x106; }
	virtual int32_t OpenImpl(MailView *view);
	virtual int32_t CloseImpl();

	static void OpenForAddress(paf::intrusive_ptr<Address> address,
				   paf::ui::ButtonBase *button);
	void OnUpdate();
	static void OnUpdateCb(void *arg);

	paf::intrusive_ptr<Address> m_address;	/* +0x18 */
	bool m_isRegistered;			/* +0x1C */
	int32_t m_result;			/* +0x20 */
};

} /* namespace mail */

#endif /* VSH_APP_MAIL_MAILCLIENTS_COMMON_MAIL_DIALOGS_EXT_H */
