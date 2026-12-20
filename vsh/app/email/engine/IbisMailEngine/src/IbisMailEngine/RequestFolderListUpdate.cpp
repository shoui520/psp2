#define EMAIL_FOLDER_NOINLINE_SETTERS
#include "RequestFolderListUpdate.h"
#include "../Data/Account.h"
#include "../Data/Folder.h"
#include "../Protocol/ImapProtocol.h"
#include "../Protocol/MailReceiveManager.h"
#include "../Utility/AutoPtr.h"
#include "../Utility/BufferedInputStream.h"
#include "../Utility/ByteArrayInputStream.h"
#include "../Utility/ByteArrayOutputStream.h"
#include "../Utility/CharsetConverter.h"
#include "../Utility/EngineEnvironment.h"
#include "../Utility/ImapUtf7Decoder.h"
#include "../Utility/Integer.h"
#include "../Utility/List.h"
#include "../Utility/Mutex.h"
#include "../Utility/SqlQuery.h"
#include "../Utility/SqliteDatabase.h"
#include "../Utility/SqlitePreparedStatement.h"
#include "../Utility/SqliteResultSet.h"
#include "../Utility/StringBase.h"
#include "../Utility/System.h"
#include <std/string.h>

extern "C" void *memcpy(void *, const void *, SceSize);

#define REQUEST_SOURCE EMAIL_ENGINE_SOURCE("RequestFolderListUpdate.cpp")

template <>
__attribute__((noinline)) int
IbisPointerVector<IbisHashtable<StringBase, StringBase> >::GetCount() const
{
	IbisScopedLock lock(m_mutex);
	return m_count;
}

template <>
__attribute__((noinline)) int
IbisPointerVector<EmailFolder>::GetCount() const
{
	IbisScopedLock lock(m_mutex);
	return m_count;
}

template <>
__attribute__((noinline)) IbisHashtable<StringBase, StringBase> *
IbisPointerVector<IbisHashtable<StringBase, StringBase> >::GetAt(int index) const
{
	IbisScopedLock lock(m_mutex);
	if (!m_items)
		return NULL;
	if (index < 0 || index >= m_count)
		return NULL;
	return m_items[index];
}

template <>
__attribute__((noinline)) void IbisPointerVector<ImapListEntry>::Add(ImapListEntry *item)
{
	InsertAt(m_count, item);
}

static const char *const kSentFolderNames[70] = {
	"Sent",
	"\xe9\x80\x81\xe4\xbf\xa1\xe6\xb8\x88",
	"Gesendet",
	"Send",
	"Envoy\xc3\xa9",
	"Verstuurd",
	"Inviata",
	"Enviado",
	"\xd0\x9e\xd1\x82\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd1\x8b\xd0\xb5",
	"Enviado",
	"\xe5\xb7\xb2\xe5\x8f\x91\xe9\x80\x81\xe9\x82\xae\xe4\xbb\xb6",
	"\xe5\xb7\xb2\xe7\x99\xbc\xe9\x80\x81\xe9\x83\xb5\xe4\xbb\xb6",
	"\xeb\xb3\xb4\xea\xb4\x80\xed\x95\xa8",
	"Surat Terkirim",
	"Mel Dihantar",
	"Enviats",
	"Odeslan\xc3\xa1 po\xc5\xa1ta",
	"Negeseuon a anfonwyd",
	"Sendte e-mails",
	"Gesendet",
	"Saadetud kirjad",
	"Sent Mail",
	"Sent Mail",
	"Enviados",
	"Enviados",
	"Bidalitako mezuak",
	"Ipinadalang Mail",
	"Messages envoy\xc3\xa9s",
	"Poslana po\xc5\xa1ta",
	"Posta inviata",
	"Sendur p\xc3\xb3stur",
	"Barua Zilizotumwa",
	"Nos\xc5\xabtne",
	"I\xc5\xa1si\xc5\xb3sti lai\xc5\xa1kai",
	"Elk\xc3\xbcld\xc3\xb6tt levelek",
	"Verzonden berichten",
	"Sendt e-post",
	"Wys\xc5\x82" "ane",
	"E-mails enviados",
	"Correio enviado",
	"Mesaje trimise",
	"Odoslan\xc3\xa9 spr\xc3\xa1vy",
	"Poslano",
	"L\xc3\xa4hetetyt viestit",
	"Skickade mail",
	"Th\xc6\xb0 \xc4\x91\xc3\xa3 g\xe1\xbb\xadi",
	"G\xc3\xb6nderilmi\xc5\x9f Postalar",
	"\xce\x91\xcf\x80\xce\xb5\xcf\x83\xcf\x84\xce\xb1\xce\xbb\xce\xbc\xce\xad\xce\xbd\xce\xb1",
	"\xd0\x9e\xd1\x82\xd0\xbf\xd1\x80\xd0\xb0\xd0\xb2\xd0\xbb\xd0\xb5\xd0\xbd\xd0\xbd\xd1\x8b\xd0\xb5",
	"\xd0\x9f\xd0\xbe\xd1\x81\xd0\xbb\xd0\xb0\xd1\x82\xd0\xb5",
	"\xd0\x9d\xd0\xb0\xd0\xb4\xd1\x96\xd1\x81\xd0\xbb\xd0\xb0\xd0\xbd\xd1\x96",
	"\xd0\x98\xd0\xb7\xd0\xbf\xd1\x80\xd0\xb0\xd1\x82\xd0\xb5\xd0\xbd\xd0\xb8",
	"\xd7\x93\xd7\x95\xd7\x90\xd7\xa8 \xd7\x99\xd7\x95\xd7\xa6\xd7\x90",
	"\xd8\xa8\xd8\xb1\xd9\x8a\xd8\xaf \xd9\x85\xd8\xb1\xd8\xb3\xd9\x84",
	"\xd9\x86\xd8\xa7\xd9\x85\xd9\x87\xe2\x80\x8c\xd9\x87\xd8\xa7\xdb\x8c \xd9\x81\xd8\xb1\xd8\xb3\xd8\xaa\xd8\xa7\xd8\xaf\xd9\x87 \xd8\xb4\xd8\xaf\xd9\x87",
	"\xd8\xa8\xda\xbe\xdb\x8c\xd8\xac\xdb\x92 \xda\xaf\xd8\xa6\xdb\x92 \xd9\xbe\xdb\x8c\xd8\xba\xd8\xa7\xd9\x85\xd8\xa7\xd8\xaa",
	"\xe0\xa4\xaa\xe0\xa4\xbe\xe0\xa4\xa0\xe0\xa4\xb5\xe0\xa4\xb2\xe0\xa5\x87\xe0\xa4\xb2\xe0\xa5\x87 \xe0\xa4\xae\xe0\xa5\x87\xe0\xa4\xb2",
	"\xe0\xa4\xad\xe0\xa5\x87\xe0\xa4\x9c\xe0\xa5\x80 \xe0\xa4\x97\xe0\xa4\x88 \xe0\xa4\xae\xe0\xa5\x87\xe0\xa4\xb2",
	"\xe0\xa6\xaa\xe0\xa7\x8d\xe0\xa6\xb0\xe0\xa7\x87\xe0\xa6\xb0\xe0\xa6\xbf\xe0\xa6\xa4 \xe0\xa6\xae\xe0\xa7\x87\xe0\xa6\xb2",
	"\xe0\xaa\xae\xe0\xab\x8b\xe0\xaa\x95\xe0\xaa\xb2\xe0\xab\x87\xe0\xaa\xb2\xe0\xaa\xbe \xe0\xaa\xae\xe0\xab\x87\xe0\xaa\x87\xe0\xaa\xb2",
	"\xe0\xae\x85\xe0\xae\xa9\xe0\xaf\x81\xe0\xae\xaa\xe0\xaf\x8d\xe0\xae\xaa\xe0\xae\xbf\xe0\xae\xaf \xe0\xae\x85\xe0\xae\x9e\xe0\xaf\x8d\xe0\xae\x9a\xe0\xae\xb2\xe0\xaf\x8d",
	"\xe0\xb0\xaa\xe0\xb0\x82\xe0\xb0\xaa\xe0\xb0\xbf\xe0\xb0\xa8 \xe0\xb0\xb8\xe0\xb0\x82\xe0\xb0\xa6\xe0\xb1\x87\xe0\xb0\xb6\xe0\xb0\xbe\xe0\xb0\xb2\xe0\xb1\x81",
	"\xe0\xb2\x95\xe0\xb2\xb3\xe0\xb3\x81\xe0\xb2\xb9\xe0\xb2\xbf\xe0\xb2\xb8\xe0\xb2\xbf\xe0\xb2\xa6 \xe0\xb2\xae\xe0\xb3\x87\xe0\xb2\xb2\xe0\xb3\x8d",
	"\xe0\xb4\x85\xe0\xb4\xaf\xe0\xb4\x9a\xe0\xb5\x8d\xe0\xb4\x9a \xe0\xb4\xae\xe0\xb5\x86\xe0\xb4\xaf\xe0\xb4\xbf\xe0\xb4\xb2\xe0\xb5\x8d\xe2\x80\x8d",
	"\xe0\xb8\x88\xe0\xb8\x94\xe0\xb8\xab\xe0\xb8\xa1\xe0\xb8\xb2\xe0\xb8\xa2\xe0\xb8\x97\xe0\xb8\xb5\xe0\xb9\x88\xe0\xb8\xaa\xe0\xb9\x88\xe0\xb8\x87\xe0\xb9\x81\xe0\xb8\xa5\xe0\xb9\x89\xe0\xb8\xa7",
	"\xe1\x8b\xa8\xe1\x89\xb0\xe1\x88\x8b\xe1\x8a\xa8 \xe1\x8a\xa2\xe1\x88\x9c\xe1\x8b\xad\xe1\x88\x8d",
	"\xe5\xaf\x84\xe4\xbb\xb6\xe5\x82\x99\xe4\xbb\xbd",
	"\xe5\xb7\xb2\xe5\x8f\x91\xe9\x82\xae\xe4\xbb\xb6",
	"\xe9\x80\x81\xe4\xbf\xa1\xe6\xb8\x88\xe3\x81\xbf\xe3\x83\xa1\xe3\x83\xbc\xe3\x83\xab",
	"\xeb\xb3\xb4\xeb\x82\xb8\xed\x8e\xb8\xec\xa7\x80\xed\x95\xa8",
};

static const char *const kDraftFolderNames[69] = {
	"Drafts",
	"Draft",
	"\xe4\xb8\x8b\xe6\x9b\xb8\xe3\x81\x8d",
	"Entw\xc3\xbcrfe",
	"Brouillon",
	"Concept",
	"Bozza",
	"Rascunho",
	"\xd0\xa7\xd0\xb5\xd1\x80\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8\xd0\xba\xd0\xb8",
	"Borrador",
	"\xe8\x8d\x89\xe7\xa8\xbf",
	"\xec\x9e\x84\xec\x8b\x9c\xed\x95\xa8",
	"Draf",
	"Draf",
	"Esborranys",
	"Koncepty",
	"Drafft",
	"Kladder",
	"Entw\xc3\xbcrfe",
	"Mustandid",
	"Drafts",
	"Drafts",
	"Borradores",
	"Borradores",
	"Zirriborroak",
	"Mga Draft",
	"Brouillons",
	"Skice",
	"Bozze",
	"Dr\xc3\xb6g",
	"Rasimu",
	"Melnraksti",
	"Juodra\xc5\xa1\xc4\x8diai",
	"Piszkozatok",
	"Concepten",
	"Utkast",
	"Wersje robocze",
	"Rascunhos",
	"Rascunhos",
	"Mesaje nefinalizate",
	"Rozp\xc3\xadsan\xc3\xa9 spr\xc3\xa1vy",
	"Osnutki",
	"Luonnokset",
	"Utkast",
	"Th\xc6\xb0 nha\xcc\x81p",
	"Taslaklar",
	"\xce\xa0\xcf\x81\xcf\x8c\xcf\x87\xce\xb5\xce\xb9\xcf\x81\xce\xb1",
	"\xd0\xa7\xd0\xb5\xd1\x80\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8\xd0\xba\xd0\xb8",
	"\xd0\x9d\xd0\xb5\xd0\xb4\xd0\xbe\xd0\xb2\xd1\x80\xd1\x88\xd0\xb5\xd0\xbd\xd0\xb5",
	"\xd0\xa7\xd0\xb5\xd1\x80\xd0\xbd\xd0\xb5\xd1\x82\xd0\xba\xd0\xb8",
	"\xd0\xa7\xd0\xb5\xd1\x80\xd0\xbd\xd0\xbe\xd0\xb2\xd0\xb8",
	"\xd7\x98\xd7\x99\xd7\x95\xd7\x98\xd7\x95\xd7\xaa",
	"\xd9\x85\xd8\xb3\xd9\x88\xd8\xaf\xd8\xa7\xd8\xaa",
	"\xd9\xbe\xdb\x8c\xd8\xb4\xe2\x80\x8c\xd9\x86\xd9\x88\xdb\x8c\xd8\xb3\xe2\x80\x8c\xd9\x87\xd8\xa7",
	"\xd9\x85\xd8\xb3\xd9\x88\xd8\xaf\xdb\x81 \xd8\xb3",
	"\xe0\xa4\xae\xe0\xa4\xb8\xe0\xa5\x81\xe0\xa4\xa6\xe0\xa5\x87",
	"\xe0\xa4\xbe\xe0\xa4\xab",
	"\xe0\xa6\x96\xe0\xa6\xb8\xe0\xa7\x9c\xe0\xa6\xbe\xe0\xa6\x97\xe0\xa7\x81\xe0\xa6\xb2\xe0\xa6\xbf",
	"\xe0\xaa\xa1\xe0\xab\x8d\xe0\xaa\xb0\xe0\xaa\xbe\xe0\xaa\xab\xe0\xab\x8d\xe0\xaa\x9f\xe0\xab\x8d\xe0\xaa\xb8",
	"\xe0\xae\xb5\xe0\xae\xb0\xe0\xaf\x88\xe0\xae\xb5\xe0\xaf\x81\xe0\xae\x95\xe0\xae\xb3\xe0\xaf\x8d",
	"\xe0\xb0\x9a\xe0\xb0\xbf\xe0\xb0\xa4\xe0\xb1\x8d\xe0\xb0\xa4\xe0\xb1\x81\xe0\xb0\xaa\xe0\xb1\x8d\xe0\xb0\xb0\xe0\xb0\xa4\xe0\xb1\x81\xe0\xb0\xb2\xe0\xb1\x81",
	"\xe0\xb2\xa1\xe0\xb3\x8d\xe0\xb2\xb0\xe0\xb2\xbe\xe0\xb2\xab\xe0\xb3\x8d\xe0\xb2\x9f\xe0\xb3\x8d\xe2\x80\x8c\xe0\xb2\x97\xe0\xb2\xb3\xe0\xb3\x81",
	"\xe0\xb4\xa1\xe0\xb5\x8d\xe0\xb4\xb0\xe0\xb4\xbe\xe0\xb4\xab\xe0\xb5\x8d\xe0\xb4\xb1\xe0\xb5\x8d\xe0\xb4\xb1\xe0\xb5\x81\xe0\xb4\x95\xe0\xb4\xb3\xe0\xb5\x8d",
	"\xe0\xb8\xa3\xe0\xb9\x88\xe0\xb8\xb2\xe0\xb8\x87\xe0\xb8\x88\xe0\xb8\x94\xe0\xb8\xab\xe0\xb8\xa1\xe0\xb8\xb2\xe0\xb8\xa2",
	"\xe1\x88\xa8\xe1\x89\x82\xe1\x89\x86\xe1\x89\xbd",
	"\xe8\x8d\x89\xe7\xa8\xbf",
	"\xe8\x8d\x89\xe7\xa8\xbf",
	"\xe4\xb8\x8b\xe6\x9b\xb8\xe3\x81\x8d",
	"\xec\x9e\x84\xec\x8b\x9c\xeb\xb3\xb4\xea\xb4\x80\xed\x95\xa8",
};

static const char *const kTrashFolderNames[69] = {
	"Trash",
	"Deleted",
	"\xe3\x82\xb4\xe3\x83\x9f\xe7\xae\xb1",
	"Papierkorb",
	"Corbeille",
	"Prullenmand",
	"Cestino",
	"Lixo",
	"\xd0\x9a\xd0\xbe\xd1\x80\xd0\xb7\xd0\xb8\xd0\xbd\xd0\xb0",
	"Basura",
	"\xe5\x9e\x83\xe5\x9c\xbe\xe7\xae\xb1",
	"\xed\x9c\xb4\xec\xa7\x80\xed\x86\xb5",
	"Tong Sampah",
	"Sampah",
	"Paperera",
	"Ko\xc5\xa1",
	"Bin sbwriel",
	"Papirkurv",
	"Papierkorb",
	"Pr\xc3\xbcgikast",
	"Bin",
	"Trash",
	"Papelera",
	"Papelera",
	"Zaborrontzia",
	"Basurahan",
	"Corbeille",
	"Otpad",
	"Cestino",
	"Rusl",
	"Tupio",
	"Miskaste",
	"\xc5\xa0iuk\xc5\xa1liad\xc4\x97\xc5\xbe\xc4\x97",
	"Kuka",
	"Prullenbak",
	"Papirkurv",
	"Kosz",
	"Lixeira",
	"Caixote do Lixo",
	"Co\xc5\x9f de gunoi",
	"K\xc3\xb4\xc5\xa1",
	"Smetnjak",
	"Roskakori",
	"Papperskorgen",
	"Th\xc3\xb9ng r\xc3\xa1" "c",
	"\xc3\x87\xc3\xb6p kutusu",
	"\xce\x9a\xce\xac\xce\xb4\xce\xbf\xcf\x82 \xce\xb1\xcf\x80\xce\xbf\xcf\x81\xcf\x81\xce\xb9\xce\xbc\xce\xbc\xce\xac\xcf\x84\xcf\x89\xce\xbd",
	"\xd0\x9a\xd0\xbe\xd1\x80\xd0\xb7\xd0\xb8\xd0\xbd\xd0\xb0",
	"\xd0\x9e\xd1\x82\xd0\xbf\xd0\xb0\xd0\xb4",
	"\xd0\x9a\xd0\xbe\xd1\x88\xd0\xb8\xd0\xba",
	"\xd0\x9a\xd0\xbe\xd1\x88\xd1\x87\xd0\xb5",
	"\xd7\x90\xd7\xa9\xd7\xa4\xd7\x94",
	"\xd8\xa7\xd9\x84\xd9\x85\xd9\x87\xd9\x80\xd9\x85\xd9\x84\xd8\xa7\xd8\xaa",
	"\xd8\xad\xd8\xb0\xd9\x81 \xd8\xb4\xd8\xaf\xd9\x87\xe2\x80\x8c\xd9\x87\xd8\xa7",
	"\xda\xa9\xd9\x88\xda\x91\xdb\x92 \xda\xa9\xdb\x8c \xd9\xb9\xd9\x88\xda\xa9\xd8\xb1\xdb\x8c",
	"\xe0\xa4\x95\xe0\xa4\x9a\xe0\xa4\xb0\xe0\xa4\xbe",
	"\xe0\xa4\x95\xe0\xa5\x82\xe0\xa5\x9c\xe0\xa5\x87\xe0\xa4\xa6\xe0\xa4\xbe\xe0\xa4\xa8",
	"\xe0\xa6\xbe\xe0\xa6\xb6",
	"\xe0\xab\x87\xe0\xaa\xb6",
	"\xe0\xae\x95\xe0\xaf\x81\xe0\xae\xaa\xe0\xaf\x8d\xe0\xae\xaa\xe0\xaf\x88",
	"\xe0\xb0\xbe\xe0\xb0\xb7",
	"\xe0\xb2\x85\xe0\xb2\xa8\xe0\xb3\x81\xe0\xb2\xaa\xe0\xb2\xaf\xe0\xb3\x81\xe0\xb2\x95\xe0\xb3\x8d\xe0\xb2\xa4",
	"\xe0\xb4\x9f\xe0\xb5\x8d\xe0\xb4\xb0\xe0\xb4\xbe\xe0\xb4\xb7\xe0\xb5\x8d",
	"\xe0\xb8\x96\xe0\xb8\xb1\xe0\xb8\x87\xe0\xb8\x82\xe0\xb8\xa2\xe0\xb8\xb0",
	"\xe1\x8c\xa3\xe1\x88\x8d",
	"\xe5\x9e\x83\xe5\x9c\xbe\xe6\xa1\xb6",
	"\xe5\xb7\xb2\xe5\x88\xa0\xe9\x99\xa4\xe9\x82\xae\xe4\xbb\xb6",
	"\xe3\x82\xb4\xe3\x83\x9f\xe7\xae\xb1",
	"\xed\x9c\xb4\xec\xa7\x80\xed\x86\xb5",
};

static inline __attribute__((always_inline)) ImapListEntry *CloneImapListEntry(const ImapListEntry *src)
{
	ImapListEntry *copy = new ImapListEntry();
	copy->name = new StringBase(src->name->GetString(), -1);
	copy->delimiter = new StringBase(src->delimiter->GetString(), -1);
	copy->attributes = new StringBase(src->attributes->GetString(), -1);
	return copy;
}

RequestFolderListUpdate::RequestFolderListUpdate(int sequenceId)
	: EventRequest(sequenceId, 440, 446)
	, m_accountId(0)
	, m_mode(0)
	, m_imapPathPrefix(NULL)
	, m_autoAssignSpecial(false)
	, m_draftCandidates(NULL)
	, m_trashCandidates(NULL)
	, m_sentCandidates(NULL)
	, m_listener(NULL)
{
}

void RequestFolderListUpdate::ClearParameter()
{
	if (m_imapPathPrefix != NULL) {
		delete m_imapPathPrefix;
		m_imapPathPrefix = NULL;
	}
	if (m_sentCandidates != NULL) {
		while (m_sentCandidates->GetCount() > 0)
			m_sentCandidates->RemoveAt(0, false);
		delete m_sentCandidates;
		m_sentCandidates = NULL;
	}
	if (m_draftCandidates != NULL) {
		while (m_draftCandidates->GetCount() > 0)
			m_draftCandidates->RemoveAt(0, false);
		delete m_draftCandidates;
		m_draftCandidates = NULL;
	}
	if (m_trashCandidates != NULL) {
		while (m_trashCandidates->GetCount() > 0)
			m_trashCandidates->RemoveAt(0, false);
		delete m_trashCandidates;
		m_trashCandidates = NULL;
	}
}

RequestFolderListUpdate::~RequestFolderListUpdate()
{
	ClearParameter();
}

void RequestFolderListUpdate::UpdateImapPathPrefix(SqliteDatabase *db, int accountId,
						   StringBase *prefix, int *outErr)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateImapPathPrefix());
	if (ret < 0) {
		*outErr = ret;
		db->Unlock();
		return;
	}
	stmt->BindText(":IMAPPathPrefix", prefix->GetString());
	stmt->BindInt(":AccountID", accountId);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	*outErr = (updated < 0) ? updated : 0;
}

void RequestFolderListUpdate::UpdateAccountUnreadCount(SqliteDatabase *db, int accountId,
						       int unreadCount, int *outErr)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::UpdateAccountUnreadCount(0));
	if (ret < 0) {
		*outErr = ret;
		db->Unlock();
		return;
	}
	stmt->BindInt(":UnreadCount", unreadCount);
	stmt->BindInt(":AccountID", accountId);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	*outErr = (updated < 0) ? updated : 0;
}

int RequestFolderListUpdate::SelectAccountUnreadSum(SqliteDatabase *db, int accountId,
						    int *outUnreadCount)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectAccountUnreadSumNonRoot());
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	ret = 0;
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	if (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> sumVal(rs->GetInt(0, &ret));
		*outUnreadCount = sumVal->value;
	} else {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	stmt->Close();
	db->Unlock();
	return 0;
}

void RequestFolderListUpdate::InsertFolder(SqliteDatabase *db, EmailFolder *folder, int *outErr)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertFolder(1));
	if (ret < 0) {
		*outErr = ret;
		db->Unlock();
		return;
	}
	stmt->BindInt(":AccountID", folder->accountId);
	stmt->BindInt(":FolderID", folder->folderId);
	stmt->BindText(":FolderUID", folder->folderUid ? folder->folderUid->GetString() : NULL);
	stmt->BindText(":FolderName", folder->folderName ? folder->folderName->GetString() : NULL);
	stmt->BindInt(":ParentFolderID", folder->parentId);
	stmt->BindText(":FolderPath", folder->folderPath ? folder->folderPath->GetString() : NULL);
	stmt->BindInt(":UnreadCount", folder->unreadCount);
	stmt->BindInt(":UnreadCountDisplayFlag", folder->unreadCountDisplayFlag);
	stmt->BindInt(":Flag", folder->flags);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	*outErr = (updated < 0) ? updated : 0;
}

void RequestFolderListUpdate::DeleteAllFolders(SqliteDatabase *db, int accountId, int *outErr)
{
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteFolder(0));
	if (ret < 0) {
		*outErr = ret;
		db->Unlock();
		return;
	}
	stmt->BindInt(":AccountID", accountId);
	int updated = stmt->ExecuteUpdate();
	stmt->Close();
	db->Unlock();
	*outErr = (updated < 0) ? updated : 0;
}

int RequestFolderListUpdate::ReplaceFolders(SqliteDatabase *db, int accountId,
					    IbisPointerVector<EmailFolder> *folders)
{
	int err = 0x80106A01;
	DeleteAllFolders(db, accountId, &err);
	if (err != 0)
		return err;
	for (int i = 0; i < folders->GetCount(); ++i) {
		InsertFolder(db, folders->GetAt(i), &err);
		if (err != 0)
			return err;
	}
	for (int i = folders->GetCount() - 1; i >= 0; --i) {
		if (folders->GetAt(i)->folderId == 0)
			folders->RemoveAt(i, true);
	}
	return 0;
}

int RequestFolderListUpdate::AssignFolderIdsAndParents(
	IbisPointerVector<EmailFolder> *folders,
	IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList)
{
	int maxId = 0;
	for (int i = 0; i < folders->GetCount(); ++i) {
		int id = folders->GetAt(i)->folderId;
		if (id > 0 && maxId < id)
			maxId = id;
	}
	int nextId = maxId + 1;
	for (int i = 0; i < folders->GetCount(); ++i) {
		if (folders->GetAt(i)->folderId == -100)
			folders->GetAt(i)->folderId = nextId++;
	}
	if (IsCanceled(false))
		return 0x80106A02;

	for (int i = 0; i < folders->GetCount(); ++i) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *cur = folders->GetAt(i);
		if (cur->parentId != -100)
			continue;
		cur->parentId = 0;

		IbisAutoPtr<StringBase> curName(
			new StringBase(cur->folderName ? cur->folderName->GetString() : NULL, -1));
		IbisAutoPtr<StringBase> curPath(
			new StringBase(cur->folderPath ? cur->folderPath->GetString() : NULL, -1));

		int metaIdx = -1;
		for (int m = 0; m < metaList->GetCount(); ++m) {
			StringBase *metaPath = metaList->GetAt(m)->Get("path");
			if (curPath->Equals(metaPath)) {
				metaIdx = m;
				break;
			}
		}

		IbisAutoPtr<StringBase> delim;
		if (metaIdx >= 0)
			delim.Reset(new StringBase(metaList->GetAt(metaIdx)->Get("delimiter")));
		else
			delim.Reset(new StringBase(metaList->GetAt(0)->Get("delimiter")));

		int lastDelim = curPath->LastIndexOf(delim->GetString(), -1);
		if (lastDelim >= 0) {
			IbisAutoPtr<StringBase> parentPath(curPath->Substring(0, lastDelim));
			int curId = cur->folderId;
			for (int j = 0; j < folders->GetCount(); ++j) {
				EmailFolder *cand = folders->GetAt(j);
				if (cand->folderId == curId)
					continue;
				IbisAutoPtr<StringBase> candPath(
					new StringBase(cand->folderPath ? cand->folderPath->GetString() : NULL, -1));
				if (parentPath->Equals(candPath.Get())) {
					cur->parentId = cand->folderId;
					break;
				}
			}
		}
	}
	return 0;
}

int RequestFolderListUpdate::EnsureDefaultSpecialFolders(IbisPointerVector<EmailFolder> *folders,
							 int accountId)
{
	bool hasSent = false;
	bool hasDrafts = false;
	bool hasTrash = false;
	for (int i = 0; i < folders->GetCount(); ++i) {
		switch (folders->GetAt(i)->folderId) {
		case -2:
			hasSent = true;
			break;
		case -4:
			hasDrafts = true;
			break;
		case -5:
			hasTrash = true;
			break;
		default:
			break;
		}
	}

	if (!hasSent) {
		EmailFolder *f = new EmailFolder();
		f->accountId = accountId;
		f->folderId = -2;
		f->SetFolderUid(NULL, -1);
		f->SetFolderName(NULL, -1);
		f->SetFolderPath(NULL, -1);
		f->parentId = 0;
		f->unreadCount = 0;
		f->unreadCountDisplayFlag = 0;
		f->flags = 0;
		folders->Add(f);
	}
	if (!hasDrafts) {
		EmailFolder *f = new EmailFolder();
		f->accountId = accountId;
		f->folderId = -4;
		f->SetFolderUid(NULL, -1);
		f->SetFolderName(NULL, -1);
		f->SetFolderPath(NULL, -1);
		f->parentId = 0;
		f->unreadCount = 0;
		f->unreadCountDisplayFlag = 0;
		f->flags = 0;
		folders->Add(f);
	}
	if (!hasTrash) {
		EmailFolder *f = new EmailFolder();
		f->accountId = accountId;
		f->folderId = -5;
		f->SetFolderUid(NULL, -1);
		f->SetFolderName(NULL, -1);
		f->SetFolderPath(NULL, -1);
		f->parentId = 0;
		f->unreadCount = 0;
		f->unreadCountDisplayFlag = 0;
		f->flags = 0;
		folders->Add(f);
	}
	return 0;
}

StringBase *RequestFolderListUpdate::DecodeModifiedUtf7(const StringBase *src)
{
	StringBase *result = new StringBase("", -1);
	if (src != NULL && src->GetLength() > 0) {
		const char *raw = src->GetString();
		IbisAutoPtr<ByteArrayInputStream> bais(
			new ByteArrayInputStream(raw, 0, (int)email_strlen(raw), false));
		IbisAutoPtr<ImapUtf7Decoder> decoder(new ImapUtf7Decoder(bais.Get()));
		IbisAutoPtr<BufferedInputStream> bis(
			new BufferedInputStream(decoder->GetInputStream(), 32, true));
		IbisAutoPtr<CharsetConverter> conv(new CharsetConverter(bis.Get(), 3));
		IbisAutoPtr<IbisInputStream> in(conv->GetInputStream(true));
		IbisAutoPtr<ByteArrayOutputStream> baos(new ByteArrayOutputStream());
		char buf[16];
		for (;;) {
			int n = in->Read(buf, 0, 16);
			if (n <= 0)
				break;
			baos->Write(buf, 0, n);
		}
		delete result;
		result = new StringBase(baos->GetBuffer(), -1);
	}
	return result;
}

int RequestFolderListUpdate::AssignSpecialFolders(
	int accountId, bool isInitial, bool autoAssign,
	IbisPointerVector<EmailFolder> *mergedFolders,
	IbisPointerVector<EmailFolder> *localOnlyFolders,
	IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList)
{
	bool foundOutbox = false;
	for (int i = 0; i < localOnlyFolders->GetCount(); ++i) {
		if (localOnlyFolders->GetAt(i)->folderId == -3) {
			foundOutbox = true;
			mergedFolders->Add(localOnlyFolders->GetAt(i));
			localOnlyFolders->RemoveAt(i, false);
			break;
		}
	}
	if (IsCanceled(false))
		return 0x80106A02;

	if (!foundOutbox) {
		EmailFolder *outbox = new EmailFolder();
		outbox->accountId = accountId;
		outbox->folderId = -3;
		outbox->SetFolderUid(NULL, -1);
		outbox->SetFolderName(NULL, -1);
		outbox->SetFolderPath(NULL, -1);
		outbox->parentId = 0;
		outbox->unreadCount = 0;
		outbox->unreadCountDisplayFlag = 0;
		outbox->flags = 0;
		mergedFolders->Add(outbox);
	}

	IbisAutoPtr<StringBase> bestInboxPath;
	int bestInboxIdx = -900;
	const char *inboxNames[1] = { "INBOX" };

	for (int i = 0; i < mergedFolders->GetCount(); ++i) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *f = mergedFolders->GetAt(i);
		if (f->IsFolderPathEmpty() || f->folderId == 0)
			continue;

		const char *pathStr = f->folderPath->GetString();
		IbisAutoPtr<StringBase> pathCopy(new StringBase(pathStr, (int)email_strlen(pathStr)));
		IbisAutoPtr<StringBase> decoded(DecodeModifiedUtf7(pathCopy.Get()));

		int metaIdx = -1;
		for (int m = 0; m < metaList->GetCount(); ++m) {
			const char *metaPath = metaList->GetAt(m)->Get("path")->GetString();
			if (email_strcasecmp(pathStr, metaPath) == 0) {
				metaIdx = m;
				break;
			}
		}
		IbisAutoPtr<StringBase> delim(
			new StringBase(metaList->GetAt(metaIdx)->Get("delimiter")));
		int lastDelim = decoded->LastIndexOf(delim->GetString(), (int)email_strlen(pathStr));
		IbisAutoPtr<StringBase> leaf(new StringBase(decoded.Get()));
		if (lastDelim != -1)
			leaf.Reset(decoded->Substring(lastDelim + 1));

		if (bestInboxPath.Get() == NULL ||
		    bestInboxPath->GetLength() > decoded->GetLength()) {
			for (int k = 0; k < 1; ++k) {
				if (email_strcasecmp(leaf->GetString(), inboxNames[k]) == 0) {
					bestInboxIdx = i;
					bestInboxPath.Reset(new StringBase(decoded.Get()));
				}
			}
		}
	}

	if (bestInboxIdx != -900)
		mergedFolders->GetAt(bestInboxIdx)->folderId = -1;

	if (autoAssign && isInitial) {
		bool foundSentAttr = false;
		bool foundTrashAttr = false;
		bool foundDraftAttr = false;
		const char *sentNames[70];
		const char *draftNames[69];
		const char *trashNames[69];
		email_memcpy(sentNames, kSentFolderNames, sizeof(sentNames));
		email_memcpy(draftNames, kDraftFolderNames, sizeof(draftNames));
		email_memcpy(trashNames, kTrashFolderNames, sizeof(trashNames));

		IbisAutoPtr<StringBase> bestDraftPath;
		IbisAutoPtr<StringBase> bestSentPath;
		IbisAutoPtr<StringBase> bestTrashPath;
		int bestSentIdx = -900;
		int bestDraftIdx = -900;
		int bestTrashIdx = -900;

		for (int i = 0; i < mergedFolders->GetCount(); ++i) {
			if (IsCanceled(false))
				return 0x80106A02;
			EmailFolder *f = mergedFolders->GetAt(i);
			if (f->IsFolderPathEmpty() || f->folderId == 0)
				continue;

			if (!foundSentAttr && f->selected) {
				foundSentAttr = true;
				bestSentIdx = i;
				continue;
			}
			if (!foundTrashAttr && f->synced) {
				foundTrashAttr = true;
				bestTrashIdx = i;
				continue;
			}
			if (!foundDraftAttr && f->dirty) {
				foundDraftAttr = true;
				bestDraftIdx = i;
				continue;
			}
			if (foundSentAttr && foundTrashAttr && foundDraftAttr)
				break;

			const char *pathStr = f->folderPath->GetString();
			IbisAutoPtr<StringBase> pathCopy(
				new StringBase(pathStr, (int)email_strlen(pathStr)));
			IbisAutoPtr<StringBase> decoded(DecodeModifiedUtf7(pathCopy.Get()));

			int metaIdx = -1;
			for (int m = 0; m < metaList->GetCount(); ++m) {
				const char *metaPath = metaList->GetAt(m)->Get("path")->GetString();
				if (email_strcasecmp(pathStr, metaPath) == 0) {
					metaIdx = m;
					break;
				}
			}
			IbisAutoPtr<StringBase> delim(
				new StringBase(metaList->GetAt(metaIdx)->Get("delimiter")));
			int lastDelim = decoded->LastIndexOf(delim->GetString(),
							     (int)email_strlen(pathStr));
			IbisAutoPtr<StringBase> leaf(new StringBase(decoded.Get()));
			if (lastDelim != -1)
				leaf.Reset(decoded->Substring(lastDelim + 1));

			if (!foundSentAttr && (bestSentPath.Get() == NULL ||
					       bestSentPath->GetLength() > decoded->GetLength())) {
				for (int k = 0; k < 70; ++k) {
					if (leaf->IndexOf(sentNames[k], 0) != -1) {
						bestSentIdx = i;
						bestSentPath.Reset(new StringBase(decoded.Get()));
					}
				}
			}
			if (!foundDraftAttr && (bestDraftPath.Get() == NULL ||
						bestDraftPath->GetLength() > decoded->GetLength())) {
				for (int k = 0; k < 69; ++k) {
					if (leaf->IndexOf(draftNames[k], 0) != -1) {
						bestDraftIdx = i;
						bestDraftPath.Reset(new StringBase(decoded.Get()));
					}
				}
			}
			if (!foundTrashAttr && (bestTrashPath.Get() == NULL ||
						bestTrashPath->GetLength() > decoded->GetLength())) {
				for (int k = 0; k < 69; ++k) {
					if (leaf->IndexOf(trashNames[k], 0) != -1) {
						bestTrashIdx = i;
						bestTrashPath.Reset(new StringBase(decoded.Get()));
					}
				}
			}
		}

		if (bestSentIdx != -900) {
			for (int i = 0; i < mergedFolders->GetCount(); ++i) {
				if (i != bestSentIdx && mergedFolders->GetAt(i)->folderId == -2) {
					mergedFolders->GetAt(i)->folderId = -100;
					mergedFolders->GetAt(i)->parentId = -100;
				}
			}
			mergedFolders->GetAt(bestSentIdx)->folderId = -2;
		}
		if (bestDraftIdx != -900) {
			for (int i = 0; i < mergedFolders->GetCount(); ++i) {
				if (i != bestDraftIdx && mergedFolders->GetAt(i)->folderId == -4) {
					mergedFolders->GetAt(i)->folderId = -100;
					mergedFolders->GetAt(i)->parentId = -100;
				}
			}
			mergedFolders->GetAt(bestDraftIdx)->folderId = -4;
		}
		if (bestTrashIdx != -900) {
			for (int i = 0; i < mergedFolders->GetCount(); ++i) {
				if (i != bestTrashIdx && mergedFolders->GetAt(i)->folderId == -5) {
					mergedFolders->GetAt(i)->folderId = -100;
					mergedFolders->GetAt(i)->parentId = -100;
				}
			}
			mergedFolders->GetAt(bestTrashIdx)->folderId = -5;
		}
	} else {
		for (int i = 0; i < localOnlyFolders->GetCount(); ++i) {
			if (localOnlyFolders->GetAt(i)->folderId == -2) {
				mergedFolders->Add(localOnlyFolders->GetAt(i));
				localOnlyFolders->RemoveAt(i, false);
				break;
			}
		}
		for (int i = 0; i < localOnlyFolders->GetCount(); ++i) {
			if (localOnlyFolders->GetAt(i)->folderId == -4) {
				mergedFolders->Add(localOnlyFolders->GetAt(i));
				localOnlyFolders->RemoveAt(i, false);
				break;
			}
		}
		for (int i = 0; i < localOnlyFolders->GetCount(); ++i) {
			if (localOnlyFolders->GetAt(i)->folderId == -5) {
				mergedFolders->Add(localOnlyFolders->GetAt(i));
				localOnlyFolders->RemoveAt(i, false);
				break;
			}
		}
	}
	return 0;
}

int RequestFolderListUpdate::GetFolderMessageIds(SqliteDatabase *db,
						 IbisPointerVector<IbisInteger> *outIds,
						 int accountId, int folderId)
{
	if (db == NULL)
		return 0x80106A04;
	db->Lock();
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectMessageList(1));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		stmt->Close();
		db->Unlock();
		return 0x80106A04;
	}
	while (rs->Next(&ret)) {
		IbisInteger *msgId = rs->GetInt(2, &ret);
		if (ret != 0) {
			stmt->Close();
			db->Unlock();
			delete msgId;
			return ret;
		}
		outIds->Add(msgId);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

void RequestFolderListUpdate::DeleteFolderAndMessages(SqliteDatabase *db, int accountId,
						      int folderId, int *outErr)
{
	IbisAutoPtr<IbisPointerVector<IbisInteger> > msgIds(
		new IbisPointerVector<IbisInteger>(false, true));
	GetFolderMessageIds(db, msgIds.Get(), accountId, folderId);

	IbisAutoPtr<SqlitePreparedStatement> stmt;
	for (int i = 0; i < msgIds->GetCount(); ++i) {
		if (!db->BeginTransaction()) {
			*outErr = db->GetLastError();
			return;
		}
		int messageId = msgIds->GetAt(i)->value;
		*outErr = MarkMessagePartDeleted(db, accountId, folderId, messageId);
		if (*outErr != 0) {
			db->RollbackTransaction();
			return;
		}
		*outErr = MarkMessageListDeleted(db, accountId, folderId, messageId);
		if (*outErr != 0) {
			db->RollbackTransaction();
			return;
		}
		if (!db->CommitTransaction()) {
			*outErr = db->GetLastError();
			db->RollbackTransaction();
			return;
		}

		int ret = DeleteMessagePartFiles(db, accountId, folderId, messageId);
		if (ret < 0) {
			*outErr = ret;
			return;
		}

		if (!db->BeginTransaction()) {
			*outErr = db->GetLastError();
			return;
		}
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessagePart(2));
		if (ret < 0) {
			db->RollbackTransaction();
			*outErr = ret;
			return;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", folderId);
		stmt->BindInt(":MessageID", messageId);
		ret = stmt->ExecuteUpdate();
		if (ret < 0) {
			stmt->Close();
			stmt.Reset(NULL);
			db->RollbackTransaction();
			*outErr = ret;
			return;
		}
		stmt->Close();

		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteMessageList(2));
		if (ret < 0) {
			db->RollbackTransaction();
			*outErr = ret;
			return;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", folderId);
		stmt->BindInt(":MessageID", messageId);
		ret = stmt->ExecuteUpdate();
		if (ret < 0) {
			stmt->Close();
			db->RollbackTransaction();
			*outErr = ret;
			return;
		}
		stmt->Close();
		if (!db->CommitTransaction()) {
			*outErr = db->GetLastError();
			db->RollbackTransaction();
			return;
		}
	}

	if (!db->BeginTransaction()) {
		*outErr = db->GetLastError();
		return;
	}
	int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::DeleteFolder(1));
	if (ret < 0) {
		*outErr = ret;
		db->RollbackTransaction();
		return;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);
	ret = stmt->ExecuteUpdate();
	if (ret < 0) {
		stmt->Close();
		db->RollbackTransaction();
		*outErr = ret;
		return;
	}
	if (!db->CommitTransaction()) {
		*outErr = db->GetLastError();
		db->RollbackTransaction();
		return;
	}
	*outErr = 0;
}

int RequestFolderListUpdate::MergeFolderLists(SqliteDatabase *db,
					      IbisPointerVector<EmailFolder> *serverFolders,
					      IbisPointerVector<EmailFolder> *localFolders,
					      IbisPointerVector<EmailFolder> *outMerged,
					      IbisPointerVector<EmailFolder> *outLocalOnly,
					      bool isInitial)
{
	int err = 0;
	if (!isInitial) {
		for (int i = 0; i < localFolders->GetCount(); ) {
			EmailFolder *f = localFolders->GetAt(i);
			if (f->folderPath == NULL || f->folderPath->IsEmpty()) {
				outLocalOnly->Add(f);
				localFolders->RemoveAt(i, false);
			} else {
				++i;
			}
		}
	}

	for (int i = 0; i < serverFolders->GetCount(); ) {
		if (serverFolders->GetAt(i)->folderId == 0) {
			outMerged->Add(serverFolders->GetAt(i));
			serverFolders->RemoveAt(i, false);
		} else {
			++i;
		}
	}

	if (IsCanceled(false))
		return 0x80106A02;

	for (int i = 0; i < serverFolders->GetCount(); ) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *srv = serverFolders->GetAt(i);
		bool matched = false;
		for (int j = 0; j < localFolders->GetCount(); ++j) {
			EmailFolder *loc = localFolders->GetAt(j);
			const char *srvPath = srv->folderPath ? srv->folderPath->GetString() : NULL;
			const char *locPath = loc->folderPath ? loc->folderPath->GetString() : NULL;
			if (email_strcasecmp(srvPath, locPath) == 0) {
				const char *srvUid = srv->folderUid ? srv->folderUid->GetString() : NULL;
				const char *locUid = loc->folderUid ? loc->folderUid->GetString() : NULL;
				if (email_strcasecmp(srvUid, locUid) == 0) {
					EmailFolder *merged = new EmailFolder();
					merged->accountId = loc->accountId;
					merged->folderId = loc->folderId;
					merged->SetFolderUid(locUid, -1);
					merged->SetFolderName(
						srv->folderName ? srv->folderName->GetString() : NULL, -1);
					merged->parentId = -100;
					merged->SetFolderPath(locPath, -1);
					merged->unreadCount = srv->unreadCount;
					merged->unreadCountDisplayFlag = loc->unreadCountDisplayFlag;
					merged->flags = srv->flags;
					merged->selected = srv->selected;
					merged->synced = srv->synced;
					merged->dirty = srv->dirty;
					outMerged->Add(merged);
					serverFolders->RemoveAt(i, true);
					localFolders->RemoveAt(j, true);
					matched = true;
					break;
				}
			}
		}
		if (!matched)
			++i;
	}

	for (int i = 0; i < serverFolders->GetCount(); ) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *srv = serverFolders->GetAt(i);
		bool matched = false;
		for (int j = 0; j < localFolders->GetCount(); ++j) {
			EmailFolder *loc = localFolders->GetAt(j);
			const char *srvPath = srv->folderPath ? srv->folderPath->GetString() : NULL;
			const char *locPath = loc->folderPath ? loc->folderPath->GetString() : NULL;
			if (email_strcasecmp(srvPath, locPath) != 0) {
				const char *srvUid = srv->folderUid ? srv->folderUid->GetString() : NULL;
				const char *locUid = loc->folderUid ? loc->folderUid->GetString() : NULL;
				if (email_strcasecmp(srvUid, locUid) == 0) {
					EmailFolder *merged = new EmailFolder();
					merged->accountId = loc->accountId;
					merged->folderId = loc->folderId;
					merged->SetFolderUid(locUid, -1);
					merged->SetFolderName(
						srv->folderName ? srv->folderName->GetString() : NULL, -1);
					merged->parentId = -100;
					merged->SetFolderPath(srvPath, -1);
					merged->unreadCount = srv->unreadCount;
					merged->unreadCountDisplayFlag = loc->unreadCountDisplayFlag;
					merged->flags = srv->flags;
					merged->selected = srv->selected;
					merged->synced = srv->synced;
					merged->dirty = srv->dirty;
					outMerged->Add(merged);
					serverFolders->RemoveAt(i, true);
					localFolders->RemoveAt(j, true);
					matched = true;
					break;
				}
			}
		}
		if (!matched)
			++i;
	}

	while (serverFolders->GetCount() > 0) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *srv = serverFolders->GetAt(0);
		EmailFolder *added = new EmailFolder();
		added->accountId = srv->accountId;
		added->folderId = -100;
		added->SetFolderUid(srv->folderUid ? srv->folderUid->GetString() : NULL, -1);
		added->SetFolderName(srv->folderName ? srv->folderName->GetString() : NULL, -1);
		added->parentId = -100;
		added->SetFolderPath(srv->folderPath ? srv->folderPath->GetString() : NULL, -1);
		added->unreadCount = srv->unreadCount;
		added->unreadCountDisplayFlag = 0;
		added->flags = srv->flags;
		added->selected = srv->selected;
		added->synced = srv->synced;
		added->dirty = srv->dirty;
		outMerged->Add(added);
		serverFolders->RemoveAt(0, true);
	}

	if (IsCanceled(false))
		return 0x80106A02;

	for (int i = 0; i < localFolders->GetCount(); ++i) {
		EmailFolder *loc = localFolders->GetAt(i);
		DeleteFolderAndMessages(db, loc->accountId, loc->folderId, &err);
		if (err != 0)
			return err;
	}
	return err;
}

int RequestFolderListUpdate::UpdateFolderStatuses(IbisPointerVector<EmailFolder> *folders)
{
	int err = 0;
	for (int i = 0; i < folders->GetCount(); ++i) {
		if (IsCanceled(false))
			return 0x80106A02;
		EmailFolder *f = folders->GetAt(i);
		if (f->folderPath != NULL && !f->folderPath->IsEmpty() && (f->flags & 1) != 0) {
			ImapStatusResult *st = new ImapStatusResult();
			st->uidValidity = new StringBase();
			st->unseen = 0;
			f->SetFolderUid(st->uidValidity->GetString(), -1);
			f->unreadCount = st->unseen;
			f->unreadCountDisplayFlag = 0;
			delete st;
		}
	}

	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		if (g_env.m_receiveManager != NULL) {
			err = 0;
			g_env.m_receiveManager->GetImapFolderStatusList(m_accountId, folders,
									"UIDVALIDITY UNSEEN", &err);
		} else {
			err = 0x80106A1D;
		}
	}
	return (err == 0) ? 0 : err;
}

int RequestFolderListUpdate::ParseImapListEntry(ImapListEntry *entry, EventListener *listener,
						IbisPointerVector<EmailFolder> *outFolders)
{
	const char *pathStr = entry->name->GetString();
	const char *delimStr = entry->delimiter->GetString();
	if (pathStr == NULL || delimStr == NULL)
		return 0;

	IbisAutoPtr<ByteArrayInputStream> bais(
		new ByteArrayInputStream(pathStr, 0, (int)email_strlen(pathStr), false));
	IbisAutoPtr<ImapUtf7Decoder> decoder(new ImapUtf7Decoder(bais.Get()));
	IbisAutoPtr<BufferedInputStream> bis(
		new BufferedInputStream(decoder->GetInputStream(), 32, true));
	IbisAutoPtr<CharsetConverter> conv(new CharsetConverter(bis.Get(), 3));
	IbisAutoPtr<IbisInputStream> in(conv->GetInputStream(true));
	IbisAutoPtr<ByteArrayOutputStream> baos(new ByteArrayOutputStream());
	char buf[16];
	for (;;) {
		int n = in->Read(buf, 0, 16);
		if (n <= 0)
			break;
		baos->Write(buf, 0, n);
	}

	IbisAutoPtr<StringBase> rawDecoded(new StringBase(baos->GetBuffer(), -1));
	IbisAutoPtr<StringBase> unescaped;
	if (rawDecoded->IndexOf("\\\"", 0) < 0) {
		unescaped.Reset(rawDecoded.Release());
	} else {
		unescaped.Reset(rawDecoded->Replace("\\\"", "\""));
	}

	in->Close();
	conv->ReleaseCodec();
	bis->Close();
	decoder->Reset();
	bais->Close();

	int lastDelim = unescaped->LastIndexOf(delimStr, -1);
	StringBase *leafName = unescaped->Substring(lastDelim + 1);

	EmailFolder *folder = new EmailFolder();
	folder->accountId = m_accountId;
	folder->folderId = 0;
	folder->SetFolderUid(NULL, -1);
	folder->SetFolderName(leafName->GetString(), -1);
	folder->SetFolderPath(pathStr, -1);
	folder->parentId = 0;

	int flags = (entry->attributes->IndexOf("\\Noselect", 0) >= 0) ? 1 : 0;
	if (entry->attributes->IndexOf("\\Noinferiors", 0) >= 0)
		flags |= 2;
	folder->flags = flags;
	if (entry->attributes->IndexOf("\\Sent", 0) >= 0)
		folder->selected = true;
	if (entry->attributes->IndexOf("\\Trash", 0) >= 0)
		folder->synced = true;
	if (entry->attributes->IndexOf("\\Draft", 0) >= 0)
		folder->dirty = true;
	folder->unreadCountDisplayFlag = 0;
	outFolders->Add(folder);

	if (listener != NULL)
		listener->OnSuccess(m_eventRequest, 445, leafName);
	else
		delete leafName;
	return 0;
}

void RequestFolderListUpdate::ReplaceEntryAt(
	int index, IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList,
	IbisPointerVector<ImapListEntry> *entries, ImapListEntry *entry)
{
	ImapListEntry *copy = CloneImapListEntry(entry);
	entries->RemoveAt(index, true);
	metaList->RemoveAt(index, true);

	StringBase *pathCopy = new StringBase(entry->name);
	StringBase *delimCopy = new StringBase(entry->delimiter);
	IbisHashtable<StringBase, StringBase> *meta = new IbisHashtable<StringBase, StringBase>();
	meta->Put("path", pathCopy);
	meta->Put("delimiter", delimCopy);

	entries->InsertAt(index, copy);
	metaList->InsertAt(index, meta);
}

void RequestFolderListUpdate::EnsureSpecialEntryIncluded(
	int *primaryIdx, ImapListEntry *primaryEntry,
	int *firstProtectedIdx, int *secondProtectedIdx, int *thirdProtectedIdx,
	IbisPointerVector<IbisHashtable<StringBase, StringBase> > *metaList,
	IbisPointerVector<ImapListEntry> *entries,
	ImapListEntry *fallbackEntry, int *fallbackIdx,
	int *firstFallbackIdx, int *secondFallbackIdx)
{
	if (primaryEntry != NULL) {
		if (*primaryIdx >= (int)g_env.m_maxFolderCount) {
			for (int slot = (int)g_env.m_maxFolderCount - 1; slot >= 0; --slot) {
				if (slot != *firstProtectedIdx && slot != *secondProtectedIdx &&
				    slot != *thirdProtectedIdx &&
				    (fallbackIdx == NULL || slot != *fallbackIdx) &&
				    (firstFallbackIdx == NULL || slot != *firstFallbackIdx)) {
					bool ok = true;
					if (secondFallbackIdx != NULL)
						ok = (slot != *secondFallbackIdx);
					if (ok) {
						ReplaceEntryAt(slot, metaList, entries, primaryEntry);
						*primaryIdx = slot;
						return;
					}
				}
			}
		}
	} else if (fallbackEntry != NULL && fallbackIdx != NULL) {
		if (*fallbackIdx >= (int)g_env.m_maxFolderCount) {
			for (int slot = entries->GetCount() - 1; slot >= 0; --slot) {
				if (slot != *firstProtectedIdx && slot != *secondProtectedIdx &&
				    slot != *thirdProtectedIdx &&
				    slot != *firstFallbackIdx && slot != *secondFallbackIdx) {
					ReplaceEntryAt(slot, metaList, entries, fallbackEntry);
					*fallbackIdx = slot;
					return;
				}
			}
		}
	}
}

bool RequestFolderListUpdate::MatchesFolderNameList(ImapListEntry *entry,
						    ImapListEntry *currentBest,
						    const char **names, int count)
{
	IbisAutoPtr<StringBase> decoded(DecodeModifiedUtf7(entry->name));
	int lastDelim = decoded->LastIndexOf(entry->delimiter->GetString(),
					     (int)email_strlen(decoded->GetString()));
	IbisAutoPtr<StringBase> leaf(decoded->Substring(lastDelim >= 0 ? lastDelim + 1 : 0));
	if (currentBest != NULL && currentBest->name->GetLength() <= entry->name->GetLength())
		return false;
	for (int i = 0; i < count; ++i) {
		if (email_strncasecmp(names[i], leaf->GetString(), email_strlen(names[i])) == 0)
			return true;
	}
	return false;
}

bool RequestFolderListUpdate::MatchesTrashName(ImapListEntry *entry, ImapListEntry *currentBest)
{
	const char *names[69];
	memcpy(names, kTrashFolderNames, sizeof(names));
	return MatchesFolderNameList(entry, currentBest, names, 69);
}

bool RequestFolderListUpdate::MatchesSentName(ImapListEntry *entry, ImapListEntry *currentBest)
{
	const char *names[70];
	memcpy(names, kSentFolderNames, sizeof(names));
	return MatchesFolderNameList(entry, currentBest, names, 70);
}

bool RequestFolderListUpdate::MatchesExistingSpecialFolder(
	int specialFolderId, ImapListEntry *entry, IbisPointerVector<EmailFolder> *localFolders)
{
	for (int i = 0; i < localFolders->GetCount(); ++i) {
		if (localFolders->GetAt(i)->folderId == specialFolderId) {
			EmailFolder *f = localFolders->GetAt(i);
			if (f == NULL)
				return false;
			const char *locPath = f->folderPath ? f->folderPath->GetString() : NULL;
			if (email_strcasecmp(entry->name->GetString(), locPath) == 0)
				return true;
			return false;
		}
	}
	return false;
}

bool RequestFolderListUpdate::MatchesInboxName(ImapListEntry *entry, ImapListEntry *currentBest)
{
	const char *names[1] = { "INBOX" };
	return MatchesFolderNameList(entry, currentBest, names, 1);
}

int RequestFolderListUpdate::FetchImapFolders(
	IbisPointerVector<EmailFolder> *outFolders,
	const StringBase *imapPathPrefix, StringBase *unusedPrefix,
	IbisPointerVector<IbisHashtable<StringBase, StringBase> > *outMetaList,
	IbisPointerVector<EmailFolder> *localFolders, bool isInitial,
	bool autoAssign, bool *outMaxExceeded, bool *outPathTooLong)
{
	*outMaxExceeded = false;
	*outPathTooLong = false;
	int err = 0;

	IbisAutoPtr<IbisPointerVector<ImapListEntry> > entries(
		new IbisPointerVector<ImapListEntry>(false, true));

	{
		IbisScopedLock lock(g_env.m_receiveProtocolMutex);
		IbisAutoPtr<ImapListInputStream> stream(
			g_env.m_receiveManager->ImapList(m_accountId, "", &err));
		if (stream.Get() == NULL)
			return (err < 0) ? err : 0x80106A04;

		IbisAutoPtr<ImapListEntry> bestInbox;
		IbisAutoPtr<ImapListEntry> bestSent;
		IbisAutoPtr<ImapListEntry> bestTrash;
		IbisAutoPtr<ImapListEntry> bestDraft;
		int bestInboxIdx = -1;
		int bestTrashIdx = -1;
		int bestDraftIdx = -1;
		int bestSentIdx = -1;

		IbisAutoPtr<ImapListEntry> fallbackSent;
		IbisAutoPtr<ImapListEntry> fallbackTrash;
		IbisAutoPtr<ImapListEntry> fallbackDraft;
		int fallbackTrashIdx = -1;
		int fallbackDraftIdx = -1;
		int fallbackSentIdx = -1;

		int validCount = 0;
		int totalRead = 0;
		for (;;) {
			if (IsCanceled(false)) {
				stream->Close();
				return 0x80106A02;
			}
			++totalRead;
			err = 0;
			IbisAutoPtr<ImapListEntry> entry(stream->ReadListEntry(&err));
			if (err == static_cast<int>(0x80106ABCu)) {
				*outPathTooLong = true;
				continue;
			}
			if (err != 0) {
				stream->Close();
				return err;
			}
			if (entry.Get() == NULL)
				break;

			int curIdx = validCount++;
			StringBase *pathCopy = new StringBase(entry->name);
			StringBase *delimCopy = new StringBase(entry->delimiter);

			if (MatchesInboxName(entry.Get(), bestInbox.Get())) {
				bestInbox.Reset(CloneImapListEntry(entry.Get()));
				bestInboxIdx = curIdx;
			} else if (isInitial && autoAssign) {
				if (MatchesSentName(entry.Get(), bestSent.Get())) {
					bestSent.Reset(CloneImapListEntry(entry.Get()));
					bestSentIdx = curIdx;
				} else if (MatchesTrashName(entry.Get(), bestTrash.Get())) {
					bestTrash.Reset(CloneImapListEntry(entry.Get()));
					bestTrashIdx = curIdx;
				} else {
					const char *draftNames[69];
					email_memcpy(draftNames, kDraftFolderNames, sizeof(draftNames));
					if (MatchesFolderNameList(entry.Get(), bestDraft.Get(),
								  draftNames, 69)) {
						bestDraft.Reset(CloneImapListEntry(entry.Get()));
						bestDraftIdx = curIdx;
					}
				}
			} else {
				if (bestSentIdx == -1 &&
				    MatchesExistingSpecialFolder(-2, entry.Get(), localFolders)) {
					bestSent.Reset(CloneImapListEntry(entry.Get()));
					bestSentIdx = curIdx;
				} else if (bestTrashIdx == -1 &&
					   MatchesExistingSpecialFolder(-5, entry.Get(), localFolders)) {
					bestTrash.Reset(CloneImapListEntry(entry.Get()));
					bestTrashIdx = curIdx;
				} else if (bestDraftIdx == -1 &&
					   MatchesExistingSpecialFolder(-4, entry.Get(), localFolders)) {
					bestDraft.Reset(CloneImapListEntry(entry.Get()));
					bestDraftIdx = curIdx;
				}

				const char *sentNames[70];
				email_memcpy(sentNames, kSentFolderNames, sizeof(sentNames));
				if (MatchesFolderNameList(entry.Get(), fallbackSent.Get(),
							  sentNames, 70)) {
					fallbackSent.Reset(CloneImapListEntry(entry.Get()));
					fallbackSentIdx = curIdx;
				} else {
					const char *trashNames[69];
					email_memcpy(trashNames, kTrashFolderNames, sizeof(trashNames));
					if (MatchesFolderNameList(entry.Get(), fallbackTrash.Get(),
								  trashNames, 69)) {
						fallbackTrash.Reset(CloneImapListEntry(entry.Get()));
						fallbackTrashIdx = curIdx;
					} else {
						const char *draftNames[69];
						email_memcpy(draftNames, kDraftFolderNames,
							     sizeof(draftNames));
						if (MatchesFolderNameList(entry.Get(),
									  fallbackDraft.Get(),
									  draftNames, 69)) {
							fallbackDraft.Reset(
								CloneImapListEntry(entry.Get()));
							fallbackDraftIdx = curIdx;
						}
					}
				}
			}

			if (validCount > (int)g_env.m_maxFolderCount) {
				delete delimCopy;
				delete pathCopy;
			} else {
				entries->Add(entry.Release());
				IbisHashtable<StringBase, StringBase> *meta =
					new IbisHashtable<StringBase, StringBase>();
				meta->Put("path", pathCopy);
				meta->Put("delimiter", delimCopy);
				outMetaList->Add(meta);
			}
		}

		if (totalRead > (int)g_env.m_maxFolderCount)
			*outMaxExceeded = true;

		stream->Close();
		if (IsCanceled(false))
			return 0x80106A02;

		EnsureSpecialEntryIncluded(&bestInboxIdx, bestInbox.Get(),
					   &bestSentIdx, &bestDraftIdx, &bestTrashIdx,
					   outMetaList, entries.Get(),
					   NULL, &fallbackSentIdx, &fallbackTrashIdx, &fallbackDraftIdx);
		EnsureSpecialEntryIncluded(&bestSentIdx, bestSent.Get(),
					   &bestInboxIdx, &bestDraftIdx, &bestTrashIdx,
					   outMetaList, entries.Get(),
					   fallbackSent.Get(), &fallbackSentIdx,
					   &fallbackTrashIdx, &fallbackDraftIdx);
		EnsureSpecialEntryIncluded(&bestDraftIdx, bestDraft.Get(),
					   &bestInboxIdx, &bestSentIdx, &bestTrashIdx,
					   outMetaList, entries.Get(),
					   fallbackDraft.Get(), &fallbackDraftIdx,
					   &fallbackSentIdx, &fallbackTrashIdx);
		EnsureSpecialEntryIncluded(&bestTrashIdx, bestTrash.Get(),
					   &bestInboxIdx, &bestSentIdx, &bestDraftIdx,
					   outMetaList, entries.Get(),
					   fallbackTrash.Get(), &fallbackTrashIdx,
					   &fallbackSentIdx, &fallbackDraftIdx);
	}

	IbisAutoPtr<StringBase> rootDelim(new StringBase(entries->GetAt(0)->delimiter));
	bool hasEmptyPath = false;
	for (int i = 0; i < outMetaList->GetCount(); ++i) {
		if (outMetaList->GetAt(i)->Get("path")->Equals("", -1)) {
			hasEmptyPath = true;
			break;
		}
	}
	if (!hasEmptyPath) {
		IbisHashtable<StringBase, StringBase> *rootMeta =
			new IbisHashtable<StringBase, StringBase>();
		rootMeta->Put("path", new StringBase("", -1));
		rootMeta->Put("delimiter", new StringBase(rootDelim.Get()));
		outMetaList->Add(rootMeta);
	}

	if (IsCanceled(false))
		return 0x80106A02;

	for (int i = 0; i < entries->GetCount(); ++i) {
		ImapListEntry *e = entries->GetAt(i);
		if (e == NULL)
			break;
		err = ParseImapListEntry(e, m_listener, outFolders);
		if (err != 0)
			break;
	}

	if (IsCanceled(false))
		return 0x80106A02;

	if (outFolders == NULL || outFolders->GetCount() == 0)
		return 0x80106A11;

	IbisAutoPtr<StringBase> prefix(new StringBase(imapPathPrefix));
	if (imapPathPrefix->Equals(rootDelim.Get()))
		prefix.Reset(new StringBase("", -1));
	if (imapPathPrefix->StartsWith(rootDelim->GetString(), 0))
		prefix.Reset(imapPathPrefix->Substring(1));

	if (prefix->Equals("", -1)) {
		for (int i = 0; i < outFolders->GetCount(); ++i) {
			EmailFolder *f = outFolders->GetAt(i);
			f->accountId = m_accountId;
			f->folderId = -100;
			f->parentId = -100;
			f->unreadCount = 0;
			f->unreadCountDisplayFlag = 0;
		}
		EmailFolder *root = new EmailFolder();
		root->accountId = m_accountId;
		root->folderId = 0;
		root->parentId = 0;
		root->unreadCount = 0;
		root->SetFolderUid(NULL, -1);
		root->SetFolderName(NULL, -1);
		root->SetFolderPath(NULL, -1);
		root->unreadCountDisplayFlag = 0;
		root->flags = 0;
		outFolders->Add(root);
	} else {
		for (int i = 0; i < outFolders->GetCount(); ) {
			EmailFolder *f = outFolders->GetAt(i);
			const char *pStr = f->folderPath ? f->folderPath->GetString() : NULL;
			IbisAutoPtr<StringBase> pCopy(
				new StringBase(pStr, (int)email_strlen(pStr)));
			IbisAutoPtr<StringBase> decoded(DecodeModifiedUtf7(pCopy.Get()));
			if (prefix->Equals(decoded.Get())) {
				f->accountId = m_accountId;
				f->folderId = 0;
				f->SetFolderName(NULL, -1);
				f->parentId = 0;
				f->unreadCount = 0;
				f->unreadCountDisplayFlag = 0;
				++i;
			} else if (decoded->StartsWith(prefix->GetString(), 0)) {
				f->accountId = m_accountId;
				f->folderId = -100;
				f->parentId = -100;
				f->unreadCount = 0;
				f->unreadCountDisplayFlag = 0;
				++i;
			} else {
				outFolders->RemoveAt(i, true);
			}
		}
		if (outFolders->GetCount() == 0)
			return 0x80106A92;
	}

	if (IsCanceled(false))
		return 0x80106A02;

	return UpdateFolderStatuses(outFolders);
}

int RequestFolderListUpdate::LoadLocalFolders(SqliteDatabase *db,
					      IbisPointerVector<EmailFolder> *outFolders,
					      int accountId, const StringBase *imapPathPrefix)
{
	int mode = 2;
	if (imapPathPrefix != NULL && imapPathPrefix->GetLength() == 0)
		mode = 4;

	int ret = 0;
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	db->Lock();
	if (mode == 2)
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFolders(mode));
	else
		ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::SelectFoldersByPath(0));
	if (ret < 0) {
		db->Unlock();
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	if (mode == 4) {
		IbisAutoPtr<StringBase> pattern(new StringBase(imapPathPrefix));
		pattern->Append("%", -1);
		stmt->BindText(":FolderPath", pattern->GetString());
	}

	IbisAutoPtr<SqliteResultSet> rs;
	ret = stmt->ExecuteQuery(rs.GetAddress());
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		return ret;
	}
	if (rs.Get() == NULL) {
		outFolders->Add(new EmailFolder());
		stmt->Close();
		db->Unlock();
		return 0;
	}

	while (rs->Next(&ret)) {
		IbisAutoPtr<IbisInteger> folderId(rs->GetInt(0, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> folderUid(rs->GetString(1, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> folderName(rs->GetString(2, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> parentId(rs->GetInt(3, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<StringBase> folderPath(rs->GetString(4, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> unreadCount(rs->GetInt(5, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> unreadDisplayFlag(rs->GetInt(6, &ret));
		if (ret != 0)
			break;
		IbisAutoPtr<IbisInteger> flags(rs->GetInt(7, &ret));
		if (ret != 0)
			break;

		EmailFolder *f = new EmailFolder();
		f->accountId = accountId;
		f->folderId = folderId->value;
		f->SetFolderUid(folderUid->GetString(), folderUid->GetLength());
		f->SetFolderName(folderName->GetString(), folderName->GetLength());
		f->parentId = parentId->value;
		f->SetFolderPath(folderPath->GetString(), folderPath->GetLength());
		f->unreadCount = unreadCount->value;
		f->unreadCountDisplayFlag = unreadDisplayFlag->value;
		f->flags = flags->value;
		outFolders->Add(f);
	}
	stmt->Close();
	db->Unlock();
	return ret;
}

int RequestFolderListUpdate::InsertDefaultFolders(SqliteDatabase *db, int accountId)
{
	int defaultIds[6] = { 0, -1, -2, -3, -4, -5 };
	IbisAutoPtr<SqlitePreparedStatement> stmt;
	for (int i = 0; i < 6; ++i) {
		int ret = db->PrepareStatement(stmt.GetAddress(), SqlQuery::InsertDefaultFolder());
		if (ret < 0) {
			db->RollbackTransaction();
			return ret;
		}
		stmt->BindInt(":AccountID", accountId);
		stmt->BindInt(":FolderID", defaultIds[i]);
		int updated = stmt->ExecuteUpdate();
		if (updated <= 0) {
			db->RollbackTransaction();
			return updated;
		}
		stmt->Close();
	}
	return 0;
}

int RequestFolderListUpdate::ResetAccountFolders(SqliteDatabase *db, int accountId)
{
	int err = 0;
	if (!db->BeginTransaction())
		return db->GetLastError();
	DeleteAllFolders(db, accountId, &err);
	if (err != 0)
		return err;
	int ret = InsertDefaultFolders(db, accountId);
	if (ret != 0)
		return ret;
	if (!db->CommitTransaction()) {
		err = db->GetLastError();
		db->RollbackTransaction();
	}
	return err;
}

int RequestFolderListUpdate::SelectFolderById(SqliteDatabase *db, EmailFolder *outFolder,
					      int accountId, int folderId)
{
	db->Lock();
	SqlitePreparedStatement *stmt = NULL;
	int ret = db->PrepareStatement(&stmt, SqlQuery::SelectFolderById());
	if (ret < 0) {
		db->Unlock();
		delete stmt;
		return ret;
	}
	stmt->BindInt(":AccountID", accountId);
	stmt->BindInt(":FolderID", folderId);

	SqliteResultSet *rs = NULL;
	ret = stmt->ExecuteQuery(&rs);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return ret;
	}
	if (rs == NULL) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A04;
	}
	if (!rs->Next(&ret)) {
		stmt->Close();
		db->Unlock();
		delete rs;
		delete stmt;
		return 0x80106A92;
	}

	IbisInteger *fid = rs->GetInt(0, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	StringBase *fuid = rs->GetString(1, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	StringBase *fname = rs->GetString(2, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	IbisInteger *pid = rs->GetInt(3, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete pid;
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	StringBase *fpath = rs->GetString(4, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete fpath;
		delete pid;
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	IbisInteger *unread = rs->GetInt(5, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete unread;
		delete fpath;
		delete pid;
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	IbisInteger *displayFlag = rs->GetInt(6, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete displayFlag;
		delete unread;
		delete fpath;
		delete pid;
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}
	IbisInteger *flags = rs->GetInt(7, &ret);
	if (ret != 0) {
		stmt->Close();
		db->Unlock();
		delete flags;
		delete displayFlag;
		delete unread;
		delete fpath;
		delete pid;
		delete fname;
		delete fuid;
		delete fid;
		delete rs;
		delete stmt;
		return ret;
	}

	outFolder->accountId = accountId;
	outFolder->folderId = fid->value;
	outFolder->SetFolderUid(fuid->GetString(), fuid->GetLength());
	outFolder->SetFolderName(fname->GetString(), fname->GetLength());
	outFolder->parentId = pid->value;
	outFolder->SetFolderPath(fpath->GetString(), fpath->GetLength());
	outFolder->unreadCount = unread->value;
	outFolder->unreadCountDisplayFlag = displayFlag->value;
	outFolder->flags = flags->value;

	delete flags;
	delete displayFlag;
	delete unread;
	delete fpath;
	delete pid;
	delete fname;
	delete fuid;
	delete fid;
	stmt->Close();
	db->Unlock();
	delete rs;
	delete stmt;
	return ret;
}

bool RequestFolderListUpdate::Execute(EventListener *listener)
{
	if (listener != NULL)
		listener->OnStart(m_eventRequest, m_eventRequest->GetStartEventId());
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (CheckParameter(listener))
		return false;

	m_listener = listener;
	SqliteDatabaseRef db;
	if (db.operator->() == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  SqliteDatabase::GetInitializeError(), 0, NULL,
					  REQUEST_SOURCE, 134);
		return false;
	}

	int ret = 0;
	IbisAutoPtr<EmailAccount> account(GetAccountDetail(db.operator->(), m_accountId, &ret));
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 142);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (account->enable == -1) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106AA6, 0,
					  NULL, REQUEST_SOURCE, 156);
		return false;
	}
	if (account->type != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A96, 0,
					  NULL, REQUEST_SOURCE, 477);
		return false;
	}

	IbisAutoPtr<EmailFolder> inboxFolder(new EmailFolder());
	ret = SelectFolderById(db.operator->(), inboxFolder.Get(), m_accountId, -1);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 170);
		return false;
	}

	bool isInitial = false;
	if (inboxFolder->accountId == -1 || inboxFolder->folderId == -6 ||
	    (inboxFolder->folderPath != NULL && !inboxFolder->folderPath->IsEmpty())) {
		isInitial = false;
		if (m_resetFolders) {
			ret = ResetAccountFolders(db.operator->(), m_accountId);
			if (ret != 0) {
				if (listener != NULL)
					listener->OnError(m_eventRequest,
							  m_eventRequest->GetEventId(), ret, 0,
							  NULL, REQUEST_SOURCE, 184);
				return false;
			}
			isInitial = true;
		}
	} else {
		isInitial = true;
	}

	IbisAutoPtr<IbisPointerVector<EmailFolder> > mergedFolders(
		new IbisPointerVector<EmailFolder>(false, true));
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (m_imapPathPrefix == NULL) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), 0x80106A03, 0,
					  NULL, REQUEST_SOURCE, 201);
		return false;
	}

	IbisAutoPtr<IbisPointerVector<EmailFolder> > localFolders(
		new IbisPointerVector<EmailFolder>(false, true));
	ret = LoadLocalFolders(db.operator->(), localFolders.Get(), m_accountId, m_imapPathPrefix);
	if (ret != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), ret, 0,
					  NULL, REQUEST_SOURCE, 220);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	for (int i = 0; i < localFolders->GetCount(); ++i) {
		int fid = localFolders->GetAt(i)->folderId;
		if (fid < -1 || fid > -5)
			localFolders->GetAt(i)->parentId = -100;
		else
			localFolders->GetAt(i)->parentId = 0;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	ret = AcquireReceiveConnection(db.operator->(), m_accountId, listener, this);
	if (ret != 0)
		return false;
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	int err = 0;
	IbisAutoPtr<EmailAccount> account2(GetAccountDetail(db.operator->(), m_accountId, &err));
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 266);
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	IbisAutoPtr<IbisPointerVector<EmailFolder> > serverFolders(
		new IbisPointerVector<EmailFolder>(false, true));
	IbisAutoPtr<StringBase> unusedPrefix(new StringBase("", -1));
	IbisAutoPtr<IbisPointerVector<IbisHashtable<StringBase, StringBase> > > metaList(
		new IbisPointerVector<IbisHashtable<StringBase, StringBase> >(false, true));
	bool maxExceeded = false;
	bool pathTooLong = false;
	err = FetchImapFolders(serverFolders.Get(), m_imapPathPrefix, unusedPrefix.Get(),
			       metaList.Get(), localFolders.Get(), isInitial,
			       m_autoAssignSpecial, &maxExceeded, &pathTooLong);
	if (err == static_cast<int>(0x80106A02u)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 301);
		db.Get()->Flush();
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	IbisAutoPtr<IbisPointerVector<EmailFolder> > localOnlyFolders(
		new IbisPointerVector<EmailFolder>(false, true));
	err = MergeFolderLists(db.operator->(), serverFolders.Get(), localFolders.Get(),
			       mergedFolders.Get(), localOnlyFolders.Get(), isInitial);
	if (err == static_cast<int>(0x80106A02u)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (err != 0) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 327);
		return false;
	}

	err = AssignSpecialFolders(m_accountId, isInitial, m_autoAssignSpecial,
				   mergedFolders.Get(), localOnlyFolders.Get(), metaList.Get());
	if (err == static_cast<int>(0x80106A02u)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	EnsureDefaultSpecialFolders(mergedFolders.Get(), m_accountId);
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	AssignFolderIdsAndParents(mergedFolders.Get(), metaList.Get());
	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	if (!db.Get()->BeginTransaction()) {
		err = db.Get()->GetLastError();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 373);
		return false;
	}
	err = ReplaceFolders(db.operator->(), m_accountId, mergedFolders.Get());
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 380);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 388);
		return false;
	}

	int unreadTotal = 0;
	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 398);
		return false;
	}
	err = SelectAccountUnreadSum(db.operator->(), m_accountId, &unreadTotal);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 405);
		return false;
	}
	UpdateAccountUnreadCount(db.operator->(), m_accountId, unreadTotal, &err);
	if (err != 0) {
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 411);
		return false;
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 419);
		return false;
	}

	if (!db.Get()->BeginTransaction()) {
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
					  db.Get()->GetLastError(), 0, NULL, REQUEST_SOURCE, 427);
		return false;
	}
	if (m_imapPathPrefix != NULL) {
		int prefixErr = 0;
		UpdateImapPathPrefix(db.operator->(), m_accountId, m_imapPathPrefix, &prefixErr);
		if (prefixErr != 0) {
			db.Get()->RollbackTransaction();
			if (listener != NULL)
				listener->OnError(m_eventRequest, m_eventRequest->GetEventId(),
						  prefixErr, 0, NULL, REQUEST_SOURCE, 438);
			return false;
		}
	}
	if (!db.Get()->CommitTransaction()) {
		err = db.Get()->GetLastError();
		db.Get()->RollbackTransaction();
		if (listener != NULL)
			listener->OnError(m_eventRequest, m_eventRequest->GetEventId(), err, 0,
					  NULL, REQUEST_SOURCE, 447);
		return false;
	}

	if (IsCanceled(false)) {
		if (listener != NULL)
			listener->OnCancel(m_eventRequest, m_eventRequest->GetEventId());
		return false;
	}

	if (listener != NULL) {
		IbisList *resultList = new IbisList(
			reinterpret_cast<IbisVector *>(mergedFolders.Release()));
		listener->OnComplete(m_eventRequest, m_eventRequest->GetEventId(), resultList);
	}
	return true;
}

void RequestFolderListUpdate::OnSocketEvent(int event)
{
	switch (event) {
	case 0:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 441, NULL);
		break;
	case 1:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 442, NULL);
		break;
	case 2:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 443, NULL);
		break;
	case 3:
		if (m_listener != NULL)
			m_listener->OnSuccess(m_eventRequest, 444, NULL);
		break;
	default:
		break;
	}
}

bool RequestFolderListUpdate::CheckParameter(EventListener *listener)
{
	return false;
}
