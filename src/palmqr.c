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

#define appFileCreator  'PQRc'
#define appPrefID       0x00
#define appPrefVersion  1

/* ---- Globals ---- */
/* qrcodegen needs two byte buffers; keep them global to avoid blowing the
 * tiny Palm stack. ~408 bytes each at version 10. */
static uint8_t  gQr[QR_BUFLEN];
static uint8_t  gTmp[QR_BUFLEN];
static Boolean  gQrValid = false;     /* gQr holds a rendered code */

/* Persisted field contents. */
typedef struct {
    char name[64];
    char phone[48];
    char email[64];
    char org[64];
} PalmQRPrefs;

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

/* Build a MECARD string from the current form fields.
 * Returns length, or 0 if nothing to encode. */
static UInt16 BuildMecard(FormType *frm, char *buf, UInt16 cap)
{
    const char *name  = GetFieldText(frm, NameField);
    const char *phone = GetFieldText(frm, PhoneField);
    const char *email = GetFieldText(frm, EmailField);
    const char *org   = GetFieldText(frm, OrgField);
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

static void LoadPrefsInto(FormType *frm)
{
    PalmQRPrefs prefs;
    UInt16 size = sizeof(prefs);
    Int16 ver;

    ver = PrefGetAppPreferences(appFileCreator, appPrefID, &prefs, &size, true);
    if (ver != appPrefVersion || size != sizeof(prefs))
        return;
    SetFieldText(frm, NameField,  prefs.name);
    SetFieldText(frm, PhoneField, prefs.phone);
    SetFieldText(frm, EmailField, prefs.email);
    SetFieldText(frm, OrgField,   prefs.org);
}

static void CopyField(char *dst, UInt16 cap, const char *src)
{
    if (src == NULL) { dst[0] = '\0'; return; }
    StrNCopy(dst, src, cap - 1);
    dst[cap - 1] = '\0';
}

static void SavePrefsFrom(FormType *frm)
{
    PalmQRPrefs prefs;
    CopyField(prefs.name,  sizeof(prefs.name),  GetFieldText(frm, NameField));
    CopyField(prefs.phone, sizeof(prefs.phone), GetFieldText(frm, PhoneField));
    CopyField(prefs.email, sizeof(prefs.email), GetFieldText(frm, EmailField));
    CopyField(prefs.org,   sizeof(prefs.org),   GetFieldText(frm, OrgField));
    PrefSetAppPreferences(appFileCreator, appPrefID, appPrefVersion,
                          &prefs, sizeof(prefs), true);
}

/* ---------------------------------------------------------------- */
/* Generate                                                         */
/* ---------------------------------------------------------------- */

/* Build MECARD from fields and encode into gQr. Returns true on success. */
static Boolean GenerateQr(void)
{
    static char mecard[MECARD_CAP];
    FormType *frm = FrmGetActiveForm();
    UInt16 len;

    len = BuildMecard(frm, mecard, MECARD_CAP);
    if (len == 0)
        return false;

    SavePrefsFrom(frm);

    gQrValid = qrcodegen_encodeText(mecard, gTmp, gQr,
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
        FrmDrawForm(frm);
        handled = true;
        break;

    case frmCloseEvent:
        SavePrefsFrom(frm);   /* persist edits on navigate-away / quit */
        break;

    case ctlSelectEvent:
        if (e->data.ctlSelect.controlID == GenButton) {
            if (GenerateQr())
                FrmGotoForm(QRForm);
            else
                FrmAlert(TooBigAlert);
            handled = true;
        }
        break;

    case menuEvent:
        switch (e->data.menu.itemID) {
        case ClearCmd:
            SetFieldText(frm, NameField,  "");
            SetFieldText(frm, PhoneField, "");
            SetFieldText(frm, EmailField, "");
            SetFieldText(frm, OrgField,   "");
            FrmDrawForm(frm);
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

static Boolean AppHandleEvent(EventType *e)
{
    if (e->eType == frmLoadEvent) {
        UInt16 formID = e->data.frmLoad.formID;
        FormType *frm = FrmInitForm(formID);
        FrmSetActiveForm(frm);
        switch (formID) {
        case MainForm:
            FrmSetEventHandler(frm, MainFormHandleEvent);
            LoadPrefsInto(frm);
            break;
        case QRForm:
            FrmSetEventHandler(frm, QRFormHandleEvent);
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
        FrmGotoForm(MainForm);
        EventLoop();
        /* Triggers frmCloseEvent on open forms, which persists field edits. */
        FrmCloseAllForms();
    }
    return 0;
}
