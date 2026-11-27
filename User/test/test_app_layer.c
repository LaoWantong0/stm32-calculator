/*
 * app_layer.c 的 PC 端单元测试
 * ------------------------------------------------------------------
 * 覆盖：AppLayer_Init / Get / Next / Show / Reset，
 *       以及“层号越界归一化”和“屏幕状态条同步”。
 * 编译（工程根目录）：
 *     gcc -std=c99 -Wall -I User/App -I User/UI -I User/test \
 *         User/App/app_layer.c User/test/stub_app_io.c \
 *         User/test/test_app_layer.c -o User/test/test_app_layer.exe
 */
#include <stdio.h>
#include <string.h>

#include "app_layer.h"
#include "stub_app_io.h"

static int g_pass = 0;
static int g_total = 0;

static void check(int cond, const char *name)
{
    g_total++;
    if (cond) { g_pass++; printf("[PASS] %s\n", name); }
    else      { printf("[FAIL] %s\n", name); }
}

static void state_reset(void)
{
    StubIo_Reset();
    StubUi_Reset();
    AppLayer_Init();
}

int main(void)
{
    int i;

    printf("==== App_layer 单元测试 ====\n");

    /* 初始化 */
    state_reset();
    check(AppLayer_Get() == APPLAYER_BASE,             "Init: 层号回到基础层 0");
    check(StubUi_Layer() == 0,                          "Init: 屏幕状态条同步 0");
    check(StubIo_Text()[0] == '\0',                     "Init: 静默（不打印提示）");

    /* Next 循环 */
    state_reset();
    AppLayer_Next();
    check(AppLayer_Get() == 1,                          "Next: 0 -> 1");
    check(StubUi_Layer() == 1,                          "Next: 屏幕状态条 1");
    check(StubIo_Contains("[Fn1:"),                     "Next: 打印 Fn1 提示");

    for (i = 0; i < 7; i++) AppLayer_Next();
    check(AppLayer_Get() == 8,                          "Next: 连续 8 次到 Fn8");
    check(StubUi_Layer() == 8,                          "Next: 屏幕状态条 8");

    StubIo_Reset();
    AppLayer_Next();
    check(AppLayer_Get() == APPLAYER_BASE,              "Next: Fn8 之后回基础层");
    check(StubUi_Layer() == 0,                          "Next: 屏幕状态条回 0");
    check(StubIo_Contains("[Base]"),                    "Next: 打印 [Base] 提示");

    /* Show */
    state_reset();
    AppLayer_Show(5);
    check(AppLayer_Get() == 5,                          "Show(5): 层号记录 5");
    check(StubUi_Layer() == 5,                          "Show(5): 屏幕状态条 5");
    check(StubIo_Contains("[Fn5:"),                     "Show(5): 打印 Fn5 提示");

    StubIo_Reset();
    AppLayer_Show(3);
    check(AppLayer_Get() == 3,                          "Show(3): 层号记录 3");
    check(StubIo_Contains("DEG/RAD"),                   "Show(3): Fn3 提示含 DEG/RAD");

    StubIo_Reset();
    AppLayer_Show(8);
    check(AppLayer_Get() == 8,                          "Show(8): 层号记录 8");
    check(StubIo_Contains("[Fn8:"),                     "Show(8): 打印 Fn8 提示");

    StubIo_Reset();
    AppLayer_Show(9);
    check(AppLayer_Get() == 0,                          "Show(9): 越界归一到 0");
    check(StubUi_Layer() == 0,                          "Show(9): 屏幕状态条 0");
    check(StubIo_Contains("[Base]"),                    "Show(9): 打印基础层提示");

    StubIo_Reset();
    AppLayer_Show(0);
    check(StubIo_Contains("[Base]"),                    "Show(0): 打印基础层提示");

    /* 每一层都有对应提示 */
    for (i = 1; i <= 8; i++)
    {
        char want[16];
        StubIo_Reset();
        AppLayer_Show((uint8_t)i);
        sprintf(want, "[Fn%d:", i);
        check(StubIo_Contains(want),                    "Show: 每层提示标签与层号一致");
    }

    /* Reset：静默回基础层 */
    state_reset();
    AppLayer_Show(6);
    check(AppLayer_Get() == 6,                          "Reset 前: 位于 Fn6");
    StubIo_Reset();
    AppLayer_Reset();
    check(AppLayer_Get() == APPLAYER_BASE,              "Reset: 回到基础层 0");
    check(StubUi_Layer() == 0,                          "Reset: 屏幕状态条同步 0");
    check(StubIo_Text()[0] == '\0',                     "Reset: 静默（不打印 [Base]）");

    printf("-----------------------------\n");
    printf("%d/%d 通过\n", g_pass, g_total);
    return (g_pass == g_total) ? 0 : 1;
}
