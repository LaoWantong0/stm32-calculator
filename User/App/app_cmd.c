#include "app_cmd.h"
#include "Calculator.h"
#include "Serial.h"
#include "Ui.h"

/* 大小写不敏感比较（两侧都转小写，字面量含大写字母也能匹配） */
uint8_t Str_Eq_CI(const char *expr, const char *s)
{
    int i = 0;
    for (;;)
    {
        char a = expr[i];
        char b = s[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
        if (b == '\0') return 1;
        i++;
    }
}

/* 进制名 */
const char *Base_Name(uint8_t base)
{
    switch (base)
    {
        case 16: return "HEX";
        case 8:  return "OCT";
        case 2:  return "BIN";
        default: return "DEC";
    }
}

/* 记忆值变化后，同时更新串口与屏幕状态条 */
void App_MemShow(void)
{
    char buf[64];
    Calc_FloatToString(Calc_MemRecall(), buf);
    Serial_Printf("\r\nM = %s\r\n> ", buf);
    Ui_SetMemText(buf);
    Ui_ClearInfo();
}

void App_MemAdd(void)
{
    double ans;
    if (!Calc_GetAns(&ans)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    Calc_MemAdd(ans);
    App_MemShow();
}

void App_MemSub(void)
{
    double ans;
    if (!Calc_GetAns(&ans)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    Calc_MemSub(ans);
    App_MemShow();
}

void App_MemClear(void)
{
    Calc_MemClear();
    Serial_Printf("\r\nM cleared\r\n> ");
    Ui_SetMemText("");
    Ui_ClearInfo();
}

/* 把上次结果存入变量 v */
void App_VarStore(char v)
{
    char buf[64];
    if (!Calc_VarStore(v)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    Calc_FloatToString(Calc_VarGet(v), buf);
    Serial_Printf("\r\n%c = %s\r\n> ", v, buf);
    Ui_ClearInfo();
}

/* 把上次结果按进制 base 显示 */
void App_BaseConv(uint8_t base)
{
    char   buf[64];
    double ans;
    if (!Calc_GetAns(&ans)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    if (!Calc_ToBase(ans, base, buf))
    {
        Serial_Printf("\r\nNeeds integer within 32-bit range\r\n> ");
        return;
    }
    Serial_Printf("\r\n[%s] %s\r\n> ", Base_Name(base), buf);
    Ui_ShowResult(buf);
    Ui_ClearInfo();
}

/* 显示转换 */
void App_Disp(const char *mode)
{
    char   buf[64];
    double ans;
    int    ok;
    if (!Calc_GetAns(&ans)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    if      (Str_Eq_CI(mode, "frac")) ok = Calc_ToFrac(ans, 10000, buf, 0);
    else if (Str_Eq_CI(mode, "abc"))  ok = Calc_ToFrac(ans, 10000, buf, 1);
    else if (Str_Eq_CI(mode, "dms"))  ok = Calc_ToDms(ans, buf);
    else if (Str_Eq_CI(mode, "eng"))  ok = Calc_ToEng(ans, buf);
    else if (Str_Eq_CI(mode, "sci"))  ok = Calc_ToSci(ans, buf);
    else                              ok = 0;
    if (!ok) { Serial_Printf("\r\nCannot convert\r\n> "); return; }
    Serial_Printf("\r\n[%s] %s\r\n> ", mode, buf);
    Ui_ShowResult(buf);
    Ui_ClearInfo();
}

/* 统计操作 */
void App_Stat(const char *sub)
{
    double ans;
    if (Str_Eq_CI(sub, "clr"))
    {
        Calc_StatClear();
        Serial_Printf("\r\n[Stat] cleared (0 data)\r\n> ");
        Ui_ClearInfo();
        return;
    }
    if (!Calc_GetAns(&ans)) { Serial_Printf("\r\nNo result yet\r\n> "); return; }
    if (Str_Eq_CI(sub, "addx"))
    {
        Calc_StatAddX(ans);
        Serial_Printf("\r\n[Stat] X added (n=%u)\r\n> ", (unsigned)Calc_StatCount());
        Ui_ClearInfo();
        return;
    }
    Calc_StatAdd(ans);
    Serial_Printf("\r\n[Stat] n=%u\r\n> ", (unsigned)Calc_StatCount());
    Ui_ClearInfo();
}
