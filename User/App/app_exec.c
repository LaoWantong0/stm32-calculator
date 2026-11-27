#include "app_exec.h"
#include "app_cmd.h"
#include "Calculator.h"
#include "Serial.h"
#include "Ui.h"

/* 求值并显示 */
void App_Eval(void)
{
    double result;
    char   buf[64];
    if (Calc_GetExpr()[0] == '\0') return;
    if (Mem_Cmd_Check()) { Calc_Reset(); Ui_ShowExpr(""); return; }
    Serial_Printf("\r\n%s = ", Calc_GetExpr());
    if (Calc_Evaluate(&result))
    {
        Calc_FloatToString(result, buf);
        Serial_Printf("%s\r\n> ", buf);
        Ui_ShowResult(buf);
        Ui_ClearInfo();
    }
    else
    {
        Serial_Printf("%s\r\n> ", Calc_LastError());
        Ui_ShowResult("");
        Ui_ShowError(Calc_LastError());
    }
    Calc_Reset();
}

/* 清零 */
void App_Clear(void)
{
    Calc_Reset();
    Serial_Printf("\r\n0\r\n> ");
    Ui_ShowExpr("");
    Ui_ShowResult("0");
    Ui_ClearInfo();
}

/* 退格 */
void App_Back(void)
{
    if (Calc_GetExpr()[0] != '\0')
    {
        Calc_Backspace();
        Serial_Printf("\b \b");
        Ui_ShowExpr(Calc_GetExpr());
    }
}

/* 记忆/变量命令检查 */
uint8_t Mem_Cmd_Check(void)
{
    const char *expr = Calc_GetExpr();
    static const char vars[] = "ABDFXY";
    int i;
    if (Str_Eq_CI(expr, "m+")) { App_MemAdd();   return 1; }
    if (Str_Eq_CI(expr, "m-")) { App_MemSub();   return 1; }
    if (Str_Eq_CI(expr, "mc")) { App_MemClear(); return 1; }
    for (i = 0; vars[i] != '\0'; i++)
    {
        char cmd[5];
        cmd[0] = 's'; cmd[1] = 't'; cmd[2] = 'o'; cmd[3] = vars[i]; cmd[4] = '\0';
        if (Str_Eq_CI(expr, cmd)) { App_VarStore(vars[i]); return 1; }
    }
    return 0;
}

/* 执行功能键 */
void FnKey_Exec(const FnKey *k, uint8_t echo)
{
    if (k->kind == FNKT_INSERT)
    {
        const char *p = k->insert;
        while (*p)
        {
            if (Calc_Input(*p) && echo) Serial_Printf("%c", *p);
            p++;
        }
        return;
    }
    switch (k->kind)
    {
        case FNKT_EQ:     App_Eval();     break;
        case FNKT_CLEAR:  App_Clear();    break;
        case FNKT_BACK:   App_Back();     break;
        case FNKT_MPLUS:  App_MemAdd();   break;
        case FNKT_MMINUS: App_MemSub();   break;
        case FNKT_MC:     App_MemClear(); break;
        case FNKT_ANS:
            if (Calc_HasAns() && Calc_SeedAns() && echo)
                Serial_Printf("%s", Calc_GetExpr());
            break;
        case FNKT_ANGLE:
        {
            uint8_t d = Calc_ToggleAngle();
            Serial_Printf("\r\n[Angle: %s]\r\n> ", d ? "DEG" : "RAD");
            break;
        }
        case FNKT_STORE:
            App_VarStore(k->insert ? k->insert[0] : '?');
            break;
        case FNKT_BASE:
        {
            uint8_t     b = 0;
            const char *p = k->insert;
            while (p && *p) { b = (uint8_t)(b * 10 + (uint8_t)(*p - '0')); p++; }
            App_BaseConv(b);
            break;
        }
        case FNKT_DISP:
            App_Disp(k->insert ? k->insert : "frac");
            break;
        case FNKT_STAT:
            App_Stat(k->insert ? k->insert : "add");
            break;
        default: break;
    }
}

uint8_t Fn_Run_ByName(const char *name, uint8_t echo)
{
    const FnKey *k = FnKey_Find(name);
    if (!k) return 0;
    FnKey_Exec(k, echo);
    return 1;
}
