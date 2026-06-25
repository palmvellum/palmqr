/*
 * PalmQR Card — turn a manually-entered contact into a QR code that an
 * iPhone / Android camera scans as a MECARD contact.
 *
 * Palm OS classic (m68k). Built with prc-tools (m68k-palmos-gcc + pilrc).
 * QR encoding: Nayuki qrcodegen (MIT), capped at version 10 to stay within
 * Palm's small stack/heap and 16-bit int range.
 */

#include <PalmOS.h>
#include "palmqr_res.h"
#include "qrcodegen.h"

/* Cap the QR size: version 10 = 57x57 modules, plenty for a MECARD. */
#define QR_MAXVER       10
#define QR_BUFLEN       qrcodegen_BUFFER_LEN_FOR_VERSION(QR_MAXVER)

#define MECARD_CAP      512

/* Memo Pad source database (type/creator) + picker limits. */
#define memoDbType      'DATA'
#define memoDbCreator   'memo'
#define MEMO_MAX_ITEMS  60          /* rows shown in the picker */
#define MEMO_TITLE_LEN  40          /* chars of the first line shown */
#define MEMO_TEXT_CAP   600         /* bytes we attempt to encode */

#define appFileCreator  'PQRc'
#define appPrefID       0x00
#define appPrefVersion  2          /* v2: 5-card storage */

#define NUM_CARDS       5

/* ---- Globals ---- */
/* qrcodegen needs two byte buffers; keep them global to avoid blowing the
 * tiny Palm stack. ~408 bytes each at version 10. */
static uint8_t  gQr[QR_BUFLEN];
static uint8_t  gTmp[QR_BUFLEN];
static Boolean  gQrValid = false;     /* gQr holds a rendered code */

/* One saved contact. */
typedef struct {
    char name[64];
    char phone[48];
    char email[64];
    char org[64];
} PalmQRCard;

/* Persisted blob: 5 cards plus the last-selected slot. */
typedef struct {
    PalmQRCard card[NUM_CARDS];
    UInt8      current;
} PalmQRPrefs;

/* In-memory working copy of all cards + the active slot (0..NUM_CARDS-1). */
static PalmQRCard gCards[NUM_CARDS];
static UInt8      gCurrent = 0;

/* Memo picker state (valid only while MemoForm is open). */
static DmOpenRef  gMemoDb = NULL;
static UInt16     gMemoCount = 0;
static UInt16     gMemoRec[MEMO_MAX_ITEMS];     /* record index per list row */
static char      *gMemoTitle[MEMO_MAX_ITEMS];   /* allocated first-line titles */

/* ---------------------------------------------------------------- */
/* Helpers                                                          */
/* ---------------------------------------------------------------- */

/* Append src to dst[*pos], MECARD-escaping \ ; : , and bounding to cap. */
static void AppendEscaped(char *dst, UInt16 *pos, UInt16 cap, const char *src)
{
    if (src == NULL)
        return;
    while (*src != '\0' && *pos < (cap - 2)) {
        char c = *src++;
        if (c == '\\' || c == ';' || c == ':' || c == ',')
            dst[(*pos)++] = '\\';
        dst[(*pos)++] = c;
    }
}

/* Append a literal (already-safe) string. */
static void AppendLit(char *dst, UInt16 *pos, UInt16 cap, const char *src)
{
    while (*src != '\0' && *pos < (cap - 1))
        dst[(*pos)++] = *src++;
}

/* Read a field's text (may be NULL when empty). */
static const char *GetFieldText(FormType *frm, UInt16 fieldID)
{
    FieldType *fld = (FieldType *)FrmGetObjectPtr(frm,
                        FrmGetObjectIndex(frm, fieldID));
    return (const char *)FldGetTextPtr(fld);
}

/* Programmatically set a field's text via a fresh handle. */
static void SetFieldText(FormType *frm, UInt16 fieldID, const char *str)
{
    FieldType *fld = (FieldType *)FrmGetObjectPtr(frm,
                        FrmGetObjectIndex(frm, fieldID));
    UInt16 len = StrLen(str);
    MemHandle h = MemHandleNew(len + 1);
    char *p;
    MemHandle old;

    if (h == NULL)
        return;
    p = (char *)MemHandleLock(h);
    StrCopy(p, str);
    MemHandleUnlock(h);

    old = FldGetTextHandle(fld);
    FldSetTextHandle(fld, h);
    if (old != NULL)
        MemHandleFree(old);
}

/* Build a MECARD string from a saved card.
 * Returns length, or 0 if nothing to encode. */
static UInt16 BuildMecard(const PalmQRCard *card, char *buf, UInt16 cap)
{
    const char *name  = card->name;
    const char *phone = card->phone;
    const char *email = card->email;
    const char *org   = card->org;
    UInt16 pos = 0;

    if ((name == NULL || name[0] == '\0') &&
        (phone == NULL || phone[0] == '\0') &&
        (email == NULL || email[0] == '\0') &&
        (org == NULL || org[0] == '\0'))
        return 0;

    AppendLit(buf, &pos, cap, "MECARD:");
    if (name && name[0]) {
        AppendLit(buf, &pos, cap, "N:");
        AppendEscaped(buf, &pos, cap, name);
        AppendLit(buf, &pos, cap, ";");
    }
    if (phone && phone[0]) {
        AppendLit(buf, &pos, cap, "TEL:");
        AppendEscaped(buf, &pos, cap, phone);
        AppendLit(buf, &pos, cap, ";");
    }
    if (email && email[0]) {
        AppendLit(buf, &pos, cap, "EMAIL:");
        AppendEscaped(buf, &pos, cap, email);
        AppendLit(buf, &pos, cap, ";");
    }
    if (org && org[0]) {
        AppendLit(buf, &pos, cap, "ORG:");
        AppendEscaped(buf, &pos, cap, org);
        AppendLit(buf, &pos, cap, ";");
    }
    AppendLit(buf, &pos, cap, ";");   /* MECARD terminator */
    buf[pos] = '\0';
    return pos;
}

/* ---------------------------------------------------------------- */
/* QR drawing                                                       */
/* ---------------------------------------------------------------- */

/* Draw gQr centred in the form, scaled to the largest whole module size
 * that fits. Drawn in low-res (160) coordinates so a single binary works on
 * both 160x160 and hi-res devices (the OS upscales hi-res automatically). */
static void DrawQr(void)
{
    int qrSize, quiet, total, modPx, gridPx, originX, originY, x, y;
    RectangleType r;
    const int areaTop = 16;     /* below title */
    const int areaBot = 142;    /* above Done button */
    const int areaW   = 160;
    int availH;

    if (!gQrValid)
        return;

    qrSize = qrcodegen_getSize(gQr);
    quiet  = 2;                          /* quiet-zone modules each side */
    total  = qrSize + quiet * 2;
    availH = areaBot - areaTop;

    modPx = areaW / total;
    if ((availH / total) < modPx)
        modPx = availH / total;
    if (modPx < 1)
        modPx = 1;

    gridPx  = modPx * total;
    originX  = (areaW - gridPx) / 2;
    originY  = areaTop + (availH - gridPx) / 2;

    /* White card background (includes quiet zone). */
    r.topLeft.x = originX;
    r.topLeft.y = originY;
    r.extent.x  = gridPx;
    r.extent.y  = gridPx;
    WinEraseRectangle(&r, 0);

    /* Black modules. */
    r.extent.x = modPx;
    r.extent.y = modPx;
    for (y = 0; y < qrSize; y++) {
        for (x = 0; x < qrSize; x++) {
            if (qrcodegen_getModule(gQr, x, y)) {
                r.topLeft.x = originX + (quiet + x) * modPx;
                r.topLeft.y = originY + (quiet + y) * modPx;
                WinDrawRectangle(&r, 0);
            }
        }
    }
}

/* ---------------------------------------------------------------- */
/* Prefs                                                            */
/* ---------------------------------------------------------------- */

static void CopyField(char *dst, UInt16 cap, const char *src)
{
    if (src == NULL) { dst[0] = '\0'; return; }
    StrNCopy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

/* Load all saved cards from prefs into gCards/gCurrent.
 * Starts from a clean (empty) set when no compatible prefs exist. */
static void LoadAllPrefs(void)
{
    PalmQRPrefs prefs;
    UInt16 size = sizeof(prefs);
    Int16 ver;

    MemSet(gCards, sizeof(gCards), 0);
    gCurrent = 0;

    ver = PrefGetAppPreferences(appFileCreator, appPrefID, &prefs, &size, true);
    if (ver != appPrefVersion || size != sizeof(prefs))
        return;
    MemMove(gCards, prefs.card, sizeof(gCards));
    if (prefs.current < NUM_CARDS)
        gCurrent = prefs.current;
}

/* Write gCards/gCurrent back to prefs. */
static void SaveAllPrefs(void)
{
    PalmQRPrefs prefs;
    MemMove(prefs.card, gCards, sizeof(gCards));
    prefs.current = gCurrent;
    PrefSetAppPreferences(appFileCreator, appPrefID, appPrefVersion,
                          &prefs, sizeof(prefs), true);
}

/* Copy a card's values into the on-screen fields. */
static void FieldsFromCard(FormType *frm, const PalmQRCard *card)
{
    SetFieldText(frm, NameField,  card->name);
    SetFieldText(frm, PhoneField, card->phone);
    SetFieldText(frm, EmailField, card->email);
    SetFieldText(frm, OrgField,   card->org);
}

/* Capture the on-screen fields into a card. */
static void CardFromFields(FormType *frm, PalmQRCard *card)
{
    CopyField(card->name,  sizeof(card->name),  GetFieldText(frm, NameField));
    CopyField(card->phone, sizeof(card->phone), GetFieldText(frm, PhoneField));
    CopyField(card->email, sizeof(card->email), GetFieldText(frm, EmailField));
    CopyField(card->org,   sizeof(card->org),   GetFieldText(frm, OrgField));
}

/* ---------------------------------------------------------------- */
/* Generate                                                         */
/* ---------------------------------------------------------------- */

/* Capture edits into the active card, persist, and encode it into gQr.
 * Returns true on success. */
static Boolean GenerateQr(void)
{
    static char mecard[MECARD_CAP];
    FormType *frm = FrmGetActiveForm();
    UInt16 len;

    CardFromFields(frm, &gCards[gCurrent]);
    SaveAllPrefs();

    len = BuildMecard(&gCards[gCurrent], mecard, MECARD_CAP);
    if (len == 0)
        return false;

    gQrValid = qrcodegen_encodeText(mecard, gTmp, gQr,
                    qrcodegen_Ecc_LOW, 1, QR_MAXVER,
                    qrcodegen_Mask_AUTO, true);
    return gQrValid;
}

/* Switch the active card slot: commit current edits, load the new slot. */
static void SwitchCard(FormType *frm, UInt8 idx)
{
    if (idx >= NUM_CARDS || idx == gCurrent)
        return;
    CardFromFields(frm, &gCards[gCurrent]);
    gCurrent = idx;
    FieldsFromCard(frm, &gCards[gCurrent]);
    FrmDrawForm(frm);
}

/* Pop up the system keyboard for the field that currently has focus. */
static void ShowKeyboard(FormType *frm)
{
    if (FrmGetFocus(frm) == noFocus)
        FrmSetFocus(frm, FrmGetObjectIndex(frm, NameField));
    SysKeyboardDialog(kbdDefault);
}

/* ---------------------------------------------------------------- */
/* Memo Pad -> QR                                                   */
/* ---------------------------------------------------------------- */

/* Release the title strings allocated for the picker and close the DB. */
static void MemoCleanup(void)
{
    UInt16 i;
    for (i = 0; i < gMemoCount; i++) {
        if (gMemoTitle[i] != NULL) {
            MemPtrFree(gMemoTitle[i]);
            gMemoTitle[i] = NULL;
        }
    }
    gMemoCount = 0;
    if (gMemoDb != NULL) {
        DmCloseDatabase(gMemoDb);
        gMemoDb = NULL;
    }
}

/* Open Memo Pad's database and fill the list with each memo's first line. */
static void MemoBuildList(FormType *frm)
{
    ListType *lst = (ListType *)FrmGetObjectPtr(frm,
                        FrmGetObjectIndex(frm, MemoList));
    UInt16 total, i, n = 0;

    gMemoCount = 0;
    gMemoDb = DmOpenDatabaseByTypeCreator(memoDbType, memoDbCreator,
                                          dmModeReadOnly);
    if (gMemoDb == NULL) {
        LstSetListChoices(lst, NULL, 0);
        return;
    }

    total = DmNumRecords(gMemoDb);
    for (i = 0; i < total && n < MEMO_MAX_ITEMS; i++) {
        MemHandle h = DmQueryRecord(gMemoDb, i);
        char *txt, *t;
        UInt16 k = 0;

        if (h == NULL)
            continue;
        txt = (char *)MemHandleLock(h);
        t = (char *)MemPtrNew(MEMO_TITLE_LEN + 1);
        if (t != NULL) {
            while (txt != NULL && txt[k] != '\0' && txt[k] != '\n' &&
                   k < MEMO_TITLE_LEN) {
                t[k] = txt[k];
                k++;
            }
            t[k] = '\0';
            if (k == 0)
                StrCopy(t, "(blank memo)");
            gMemoTitle[n] = t;
            gMemoRec[n] = i;
            n++;
        }
        MemHandleUnlock(h);
    }

    gMemoCount = n;
    LstSetListChoices(lst, gMemoTitle, gMemoCount);
    LstSetSelection(lst, -1);
}

/* Encode the chosen memo's full text into gQr. Returns true on success. */
static Boolean GenerateQrFromMemo(UInt16 row)
{
    static char buf[MEMO_TEXT_CAP];
    MemHandle h;
    char *txt;

    if (row >= gMemoCount || gMemoDb == NULL)
        return false;
    h = DmQueryRecord(gMemoDb, gMemoRec[row]);
    if (h == NULL)
        return false;
    txt = (char *)MemHandleLock(h);
    StrNCopy(buf, txt, MEMO_TEXT_CAP - 1);
    buf[MEMO_TEXT_CAP - 1] = '\0';
    MemHandleUnlock(h);

    if (buf[0] == '\0')
        return false;

    gQrValid = qrcodegen_encodeText(buf, gTmp, gQr,
                    qrcodegen_Ecc_LOW, 1, QR_MAXVER,
                    qrcodegen_Mask_AUTO, true);
    return gQrValid;
}

/* ---------------------------------------------------------------- */
/* Event handlers                                                   */
/* ---------------------------------------------------------------- */

static Boolean MainFormHandleEvent(EventType *e)
{
    Boolean handled = false;
    FormType *frm = FrmGetActiveForm();

    switch (e->eType) {
    case frmOpenEvent:
        FieldsFromCard(frm, &gCards[gCurrent]);
        FrmSetControlGroupSelection(frm, CardGroup, Card1Button + gCurrent);
        FrmDrawForm(frm);
        /* Give a field the insertion point so Graffiti / the silkscreen
         * keyboard icon have a target to type into. */
        FrmSetFocus(frm, FrmGetObjectIndex(frm, NameField));
        handled = true;
        break;

    case frmCloseEvent:
        CardFromFields(frm, &gCards[gCurrent]);  /* commit edits */
        SaveAllPrefs();                          /* persist on navigate / quit */
        break;

    case ctlSelectEvent:
        {
            UInt16 id = e->data.ctlSelect.controlID;
            if (id == GenButton) {
                if (GenerateQr())
                    FrmGotoForm(QRForm);
                else
                    FrmAlert(TooBigAlert);
                handled = true;
            } else if (id >= Card1Button && id <= Card5Button) {
                SwitchCard(frm, (UInt8)(id - Card1Button));
                handled = true;
            }
        }
        break;

    case menuEvent:
        switch (e->data.menu.itemID) {
        case ClearCmd:
            MemSet(&gCards[gCurrent], sizeof(gCards[gCurrent]), 0);
            FieldsFromCard(frm, &gCards[gCurrent]);
            FrmDrawForm(frm);
            handled = true;
            break;
        case KeyboardCmd:
            ShowKeyboard(frm);
            handled = true;
            break;
        case MemoCmd:
            CardFromFields(frm, &gCards[gCurrent]);  /* keep edits */
            SaveAllPrefs();
            FrmGotoForm(MemoForm);
            handled = true;
            break;
        case AboutCmd:
            FrmAlert(AboutAlert);
            handled = true;
            break;
        }
        break;

    default:
        break;
    }
    return handled;
}

static Boolean QRFormHandleEvent(EventType *e)
{
    Boolean handled = false;
    FormType *frm = FrmGetActiveForm();

    switch (e->eType) {
    case frmOpenEvent:
        FrmDrawForm(frm);
        DrawQr();
        handled = true;
        break;

    case frmUpdateEvent:
        FrmDrawForm(frm);
        DrawQr();
        handled = true;
        break;

    case ctlSelectEvent:
        if (e->data.ctlSelect.controlID == DoneButton) {
            FrmGotoForm(MainForm);
            handled = true;
        }
        break;

    default:
        break;
    }
    return handled;
}

static Boolean MemoFormHandleEvent(EventType *e)
{
    Boolean handled = false;
    FormType *frm = FrmGetActiveForm();

    switch (e->eType) {
    case frmOpenEvent:
        MemoBuildList(frm);
        FrmDrawForm(frm);
        if (gMemoCount == 0)
            FrmAlert(NoMemoAlert);
        handled = true;
        break;

    case frmCloseEvent:
        MemoCleanup();
        break;

    case lstSelectEvent:
        if (e->data.lstSelect.listID == MemoList) {
            if (GenerateQrFromMemo(e->data.lstSelect.selection))
                FrmGotoForm(QRForm);
            else
                FrmAlert(TooBigAlert);
            handled = true;
        }
        break;

    case ctlSelectEvent:
        if (e->data.ctlSelect.controlID == MemoCancelBtn) {
            FrmGotoForm(MainForm);
            handled = true;
        }
        break;

    default:
        break;
    }
    return handled;
}

static Boolean AppHandleEvent(EventType *e)
{
    if (e->eType == frmLoadEvent) {
        UInt16 formID = e->data.frmLoad.formID;
        FormType *frm = FrmInitForm(formID);
        FrmSetActiveForm(frm);
        switch (formID) {
        case MainForm:
            FrmSetEventHandler(frm, MainFormHandleEvent);
            break;
        case QRForm:
            FrmSetEventHandler(frm, QRFormHandleEvent);
            break;
        case MemoForm:
            FrmSetEventHandler(frm, MemoFormHandleEvent);
            break;
        }
        return true;
    }
    return false;
}

static void EventLoop(void)
{
    EventType e;
    UInt16 err;

    do {
        EvtGetEvent(&e, evtWaitForever);
        if (!SysHandleEvent(&e))
            if (!MenuHandleEvent(NULL, &e, &err))
                if (!AppHandleEvent(&e))
                    FrmDispatchEvent(&e);
    } while (e.eType != appStopEvent);
}

/* ---------------------------------------------------------------- */
/* Entry point                                                      */
/* ---------------------------------------------------------------- */

UInt32 PilotMain(UInt16 cmd, MemPtr cmdPBP, UInt16 launchFlags)
{
    if (cmd == sysAppLaunchCmdNormalLaunch) {
        LoadAllPrefs();
        FrmGotoForm(MainForm);
        EventLoop();
        /* Triggers frmCloseEvent on open forms, which persists field edits. */
        FrmCloseAllForms();
    }
    return 0;
}
