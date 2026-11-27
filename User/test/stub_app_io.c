#include "stub_app_io.h"
#include "Serial.h"
#include "Ui.h"
#include "Key.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ============================ 串口输出 ============================ */

#define STUB_OUT_MAX 16384

static char   s_out[STUB_OUT_MAX];
static size_t s_outLen = 0;

#define STUB_IN_MAX 64
static char s_in[STUB_IN_MAX];
static int  s_inHead = 0;
static int  s_inTail = 0;

void Serial_Printf(const char *fmt, ...)
{
    va_list ap;
    int     n;

    if (s_outLen >= STUB_OUT_MAX - 1) return;

    va_start(ap, fmt);
    n = vsnprintf(s_out + s_outLen, STUB_OUT_MAX - s_outLen, fmt, ap);
    va_end(ap);

    if (n < 0) return;
    if ((size_t)n > STUB_OUT_MAX - 1 - s_outLen)
        s_outLen = STUB_OUT_MAX - 1;
    else
        s_outLen += (size_t)n;
}

int Serial_GetChar(void)
{
    if (s_inHead == s_inTail) return -1;      /* 队列空 */
    {
        char c = s_in[s_inTail];
        s_inTail = (s_inTail + 1) % STUB_IN_MAX;
        return (int)(unsigned char)c;
    }
}

void StubIo_Reset(void)
{
    s_out[0] = '\0';
    s_outLen = 0;
    s_inHead = s_inTail = 0;
}

void StubIo_PushChar(char c)
{
    int next = (s_inHead + 1) % STUB_IN_MAX;
    if (next == s_inTail) return;             /* 队列满：丢弃 */
    s_in[s_inHead] = c;
    s_inHead = next;
}

const char *StubIo_Text(void)
{
    s_out[s_outLen] = '\0';
    return s_out;
}

int StubIo_Contains(const char *sub)
{
    return strstr(StubIo_Text(), sub) != 0;
}

int StubIo_Count(const char *sub)
{
    const char *p = StubIo_Text();
    int         n = 0;
    size_t      len = strlen(sub);

    if (len == 0) return 0;
    while ((p = strstr(p, sub)) != 0) { n++; p += len; }
    return n;
}

/* ============================== UI ============================== */

#define STUB_UI_TEXT_MAX 128

static uint8_t s_layer = 0;
static char    s_mem[STUB_UI_TEXT_MAX]    = "";
static char    s_expr[STUB_UI_TEXT_MAX]   = "";
static char    s_result[STUB_UI_TEXT_MAX] = "";
static char    s_error[STUB_UI_TEXT_MAX]  = "";
static int     s_clearInfoCount = 0;
static int     s_showResultCount = 0;

static void CopyText(char *dst, const char *src)
{
    if (!src) src = "";
    strncpy(dst, src, STUB_UI_TEXT_MAX - 1);
    dst[STUB_UI_TEXT_MAX - 1] = '\0';
}

void Ui_Init(void) { }
void Ui_SetLayer(uint8_t layer) { s_layer = layer; }
void Ui_SetMemText(const char *numText) { CopyText(s_mem, numText); }
void Ui_ShowExpr(const char *expr) { CopyText(s_expr, expr); }
void Ui_ShowResult(const char *result) { CopyText(s_result, result); s_showResultCount++; }
void Ui_ShowError(const char *msg) { CopyText(s_error, msg); }
void Ui_ClearInfo(void) { s_error[0] = '\0'; s_clearInfoCount++; }

void StubUi_Reset(void)
{
    s_layer = 0;
    s_mem[0] = '\0';
    s_expr[0] = '\0';
    s_result[0] = '\0';
    s_error[0] = '\0';
    s_clearInfoCount = 0;
    s_showResultCount = 0;
}

uint8_t     StubUi_Layer(void) { return s_layer; }
const char *StubUi_MemText(void) { return s_mem; }
const char *StubUi_Expr(void) { return s_expr; }
const char *StubUi_Result(void) { return s_result; }
const char *StubUi_Error(void) { return s_error; }
int         StubUi_ClearInfoCount(void) { return s_clearInfoCount; }
int         StubUi_ShowResultCount(void) { return s_showResultCount; }

/* ============================= 按键 ============================= */

#define STUB_KEY_MAX 32

typedef struct
{
    KeyEvent_t ev;
    char       key;
} StubKeyItem;

static StubKeyItem s_keys[STUB_KEY_MAX];
static int         s_keyHead = 0;
static int         s_keyTail = 0;

KeyEvent_t Key_Scan(char *outKey)
{
    StubKeyItem it;

    if (s_keyHead == s_keyTail) return KEY_EV_NONE;
    it = s_keys[s_keyTail];
    s_keyTail = (s_keyTail + 1) % STUB_KEY_MAX;
    if (outKey) *outKey = it.key;
    return it.ev;
}

uint32_t Key_ReadRaw(void) { return 0; }

int Key_DecodeRaw(uint32_t mask, char *out, int maxLen)
{
    (void)mask;
    if (out && maxLen > 0) out[0] = '\0';
    return 0;
}

void StubKey_Reset(void)
{
    s_keyHead = s_keyTail = 0;
}

void StubKey_Push(KeyEvent_t ev, char key)
{
    int next = (s_keyHead + 1) % STUB_KEY_MAX;
    if (next == s_keyTail) return;            /* 队列满：丢弃 */
    s_keys[s_keyHead].ev = ev;
    s_keys[s_keyHead].key = key;
    s_keyHead = next;
}

int StubKey_Pending(void)
{
    return (s_keyHead - s_keyTail + STUB_KEY_MAX) % STUB_KEY_MAX;
}
