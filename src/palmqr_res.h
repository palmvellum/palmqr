/* Resource IDs — shared between palmqr.c and palmqr.rcp */
#ifndef PALMQR_RES_H
#define PALMQR_RES_H

/* Main entry form */
#define MainForm        1000
#define NameField       1010
#define PhoneField      1011
#define EmailField      1012
#define OrgField        1013
#define GenButton       1020

/* Card selector: 5 push buttons in one group (IDs must stay contiguous) */
#define Card1Button     1030
#define Card2Button     1031
#define Card3Button     1032
#define Card4Button     1033
#define Card5Button     1034
#define CardGroup       1

/* QR display form */
#define QRForm          1100
#define DoneButton      1110

/* Memo picker form */
#define MemoForm        1120
#define MemoList        1130
#define MemoCancelBtn   1140

/* Menu */
#define MainMenu        1200
#define ClearCmd        1210
#define AboutCmd        1220
#define MemoCmd         1230
#define KeyboardCmd     1240

/* String / alert */
#define AboutAlert      1300
#define TooBigAlert     1310
#define NoMemoAlert     1320

#endif /* PALMQR_RES_H */
