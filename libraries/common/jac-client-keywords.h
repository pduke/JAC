/* JAC - JSON Automation Console | Paul Duke | MIT
 * Permanent wire dictionary. Never reuse or change an assigned code.
 * Retired codes permanently reserved: AN (APPLICATION), AY (DEVELOPMENT),
 * BZ (MODE), MO (SETMODE). Never assign them again.
 * Only the selected representation is emitted by the client compiler.
 */
#ifndef JAC_CLIENT_KEYWORDS_H
#define JAC_CLIENT_KEYWORDS_H

/* JSON mode: 0 = Verbose, 1 = Compact.
 * Arduino IDE users may edit this default in the installed library (shipped as 1).
 * A compiler flag such as -DJAC_CLIENT_COMPACT=1 takes precedence. */
#ifndef JAC_CLIENT_COMPACT
#define JAC_CLIENT_COMPACT 0
#endif

#define JAC_CODE_ACTION             "AC"
#define JAC_CODE_ADDBUTTON          "AB"
#define JAC_CODE_ADDCHECK           "AA"
#define JAC_CODE_ADDCOLOR           "AD"
#define JAC_CODE_ADDCOLORDISPLAY    "AE"
#define JAC_CODE_ADDEDIT            "AF"
#define JAC_CODE_ADDLINE            "AG"
#define JAC_CODE_ADDLIST            "AH"
#define JAC_CODE_ADDLISTITEM        "AI"
#define JAC_CODE_ADDRADIOBUTTON     "AJ"
#define JAC_CODE_ADDSEEK            "AK"
#define JAC_CODE_ADDSPACE           "AS"
#define JAC_CODE_ADDSWITCH          "AL"
#define JAC_CODE_ADDTEXT            "AT"
#define JAC_CODE_ANDROID            "AM"
#define JAC_CODE_BGCOLOR            "BG"
#define JAC_CODE_BLANK              "AO"
#define JAC_CODE_BORDERCOLOR        "BC"
#define JAC_CODE_BOTTOM             "AP"
#define JAC_CODE_BOX                "AQ"
#define JAC_CODE_CENTER             "AR"
#define JAC_CODE_CIRCLE             "AU"
#define JAC_CODE_COLOR              "AV"
#define JAC_CODE_CONNECT            "CN"
#define JAC_CODE_DATETIME           "DT"
#define JAC_CODE_DAY                "AW"
#define JAC_CODE_DECIMAL            "AX"
#define JAC_CODE_DEFAULT            "DF"
#define JAC_CODE_DISCONNECT         "DC"
#define JAC_CODE_DURATION           "AZ"
#define JAC_CODE_FGCOLOR            "FG"
#define JAC_CODE_FILL               "FL"
#define JAC_CODE_GETBUTTON          "BA"
#define JAC_CODE_GETCHECK           "BB"
#define JAC_CODE_GETCOLOR           "BD"
#define JAC_CODE_GETCONSOLE         "BE"
#define JAC_CODE_GETEDIT            "BF"
#define JAC_CODE_GETLIST            "BH"
#define JAC_CODE_GETLISTTEXT        "BI"
#define JAC_CODE_GETRADIOGROUP      "BJ"
#define JAC_CODE_GETSEEK            "BK"
#define JAC_CODE_GETSWITCH          "BL"
#define JAC_CODE_GRAVITY            "GV"
#define JAC_CODE_HEIGHT             "HT"
#define JAC_CODE_HORIZONTAL         "BM"
#define JAC_CODE_HOUR               "BN"
#define JAC_CODE_ID                 "ID"
#define JAC_CODE_INDEX              "BO"
#define JAC_CODE_INTEGER            "BP"
#define JAC_CODE_LARGE              "LG"
#define JAC_CODE_LEFT               "BQ"
#define JAC_CODE_LENGTH             "BR"
#define JAC_CODE_LEVEL              "BS"
#define JAC_CODE_LINUX              "LX"
#define JAC_CODE_LISTTIMEZONES      "BT"
#define JAC_CODE_LIVE               "BU"
#define JAC_CODE_LOG                "LO"
#define JAC_CODE_LOGWRITE           "LW"
#define JAC_CODE_MACOS              "BV"
#define JAC_CODE_MAX                "BW"
#define JAC_CODE_MEDIUM             "MD"
#define JAC_CODE_MIN                "BX"
#define JAC_CODE_MINUTE             "BY"
#define JAC_CODE_MONTH              "CA"
#define JAC_CODE_NEWLINE            "NL"
#define JAC_CODE_NO                 "NO"
#define JAC_CODE_OFF                "OF"
#define JAC_CODE_ON                 "ON"
#define JAC_CODE_ORIENTATION        "CB"
#define JAC_CODE_PASSWORD           "PW"
#define JAC_CODE_PLATFORM           "CC"
#define JAC_CODE_RADIOGROUP         "CD"
#define JAC_CODE_RATE               "CE"
#define JAC_CODE_REP                "RP"
#define JAC_CODE_REQ                "RQ"
#define JAC_CODE_RIGHT              "CF"
#define JAC_CODE_SECOND             "CG"
#define JAC_CODE_SELECTED           "CH"
#define JAC_CODE_SETBUTTON          "SB"
#define JAC_CODE_SETCHECK           "CI"
#define JAC_CODE_SETCOLOR           "CJ"
#define JAC_CODE_SETCOLORDISPLAY    "CK"
#define JAC_CODE_SETEDIT            "CL"
#define JAC_CODE_SETLIST            "CM"
#define JAC_CODE_SETRADIOGROUP      "CO"
#define JAC_CODE_SETSEEK            "CP"
#define JAC_CODE_SETSTYLE           "SS"
#define JAC_CODE_SETSWITCH          "CQ"
#define JAC_CODE_SETTEXT            "ST"
#define JAC_CODE_SETTITLE           "TT"
#define JAC_CODE_SHAPE              "CR"
#define JAC_CODE_SIGNED_DECIMAL     "CS"
#define JAC_CODE_SIGNED_INTEGER     "CT"
#define JAC_CODE_SIZE               "SZ"
#define JAC_CODE_SMALL              "SM"
#define JAC_CODE_STATE              "SA"
#define JAC_CODE_TEXT               "TX"
#define JAC_CODE_TEXT_NORMAL        "CU"
#define JAC_CODE_TEXT_UPPER         "CV"
#define JAC_CODE_TIMEZONE           "CW"
#define JAC_CODE_TITLE              "TI"
#define JAC_CODE_TOAST              "CX"
#define JAC_CODE_TOP                "CY"
#define JAC_CODE_TYPE               "CZ"
#define JAC_CODE_VALIGN             "VA"
#define JAC_CODE_VERSION            "DA"
#define JAC_CODE_VERTICAL           "DB"
#define JAC_CODE_WEEKDAY            "DD"
#define JAC_CODE_WEIGHT             "WT"
#define JAC_CODE_WIDTH              "DE"
#define JAC_CODE_WINDOWS            "DG"
#define JAC_CODE_YEAR               "DH"
#define JAC_CODE_YES                "YS"

#define JAC_KEYWORD_LIST(X) \
    X(ACTION) \
    X(ADDBUTTON) \
    X(ADDCHECK) \
    X(ADDCOLOR) \
    X(ADDCOLORDISPLAY) \
    X(ADDEDIT) \
    X(ADDLINE) \
    X(ADDLIST) \
    X(ADDLISTITEM) \
    X(ADDRADIOBUTTON) \
    X(ADDSEEK) \
    X(ADDSPACE) \
    X(ADDSWITCH) \
    X(ADDTEXT) \
    X(ANDROID) \
    X(BGCOLOR) \
    X(BLANK) \
    X(BORDERCOLOR) \
    X(BOTTOM) \
    X(BOX) \
    X(CENTER) \
    X(CIRCLE) \
    X(COLOR) \
    X(CONNECT) \
    X(DATETIME) \
    X(DAY) \
    X(DECIMAL) \
    X(DEFAULT) \
    X(DISCONNECT) \
    X(DURATION) \
    X(FGCOLOR) \
    X(FILL) \
    X(GETBUTTON) \
    X(GETCHECK) \
    X(GETCOLOR) \
    X(GETCONSOLE) \
    X(GETEDIT) \
    X(GETLIST) \
    X(GETLISTTEXT) \
    X(GETRADIOGROUP) \
    X(GETSEEK) \
    X(GETSWITCH) \
    X(GRAVITY) \
    X(HEIGHT) \
    X(HORIZONTAL) \
    X(HOUR) \
    X(ID) \
    X(INDEX) \
    X(INTEGER) \
    X(LARGE) \
    X(LEFT) \
    X(LENGTH) \
    X(LEVEL) \
    X(LINUX) \
    X(LISTTIMEZONES) \
    X(LIVE) \
    X(LOG) \
    X(LOGWRITE) \
    X(MACOS) \
    X(MAX) \
    X(MEDIUM) \
    X(MIN) \
    X(MINUTE) \
    X(MONTH) \
    X(NEWLINE) \
    X(NO) \
    X(OFF) \
    X(ON) \
    X(ORIENTATION) \
    X(PASSWORD) \
    X(PLATFORM) \
    X(RADIOGROUP) \
    X(RATE) \
    X(REP) \
    X(REQ) \
    X(RIGHT) \
    X(SECOND) \
    X(SELECTED) \
    X(SETBUTTON) \
    X(SETCHECK) \
    X(SETCOLOR) \
    X(SETCOLORDISPLAY) \
    X(SETEDIT) \
    X(SETLIST) \
    X(SETRADIOGROUP) \
    X(SETSEEK) \
    X(SETSTYLE) \
    X(SETSWITCH) \
    X(SETTEXT) \
    X(SETTITLE) \
    X(SHAPE) \
    X(SIGNED_DECIMAL) \
    X(SIGNED_INTEGER) \
    X(SIZE) \
    X(SMALL) \
    X(STATE) \
    X(TEXT) \
    X(TEXT_NORMAL) \
    X(TEXT_UPPER) \
    X(TIMEZONE) \
    X(TITLE) \
    X(TOAST) \
    X(TOP) \
    X(TYPE) \
    X(VALIGN) \
    X(VERSION) \
    X(VERTICAL) \
    X(WEEKDAY) \
    X(WEIGHT) \
    X(WIDTH) \
    X(WINDOWS) \
    X(YEAR) \
    X(YES)

#if defined(JAC_CLIENT_COMPACT) && JAC_CLIENT_COMPACT
#define JAC_WIRE_WORD(name) JAC_CODE_##name
#else
#define JAC_WIRE_WORD(name) #name
#endif
#endif
