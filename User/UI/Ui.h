#ifndef __UI_H
#define __UI_H

#include "stm32f10x.h"

/*
 * Ui：计算器界面层（把状态画到 ILI9341 上）
 * ---------------------------------------------------------------
 * 只负责"画"，不参与计算逻辑。所有内容由 main.c 传入字符串。
 * 串口输出与 LCD 显示并存：main.c 里原有的 Serial_Printf 全部保留。
 *
 * 把 UI_LCD_ENABLE 设为 0 即可整体关闭屏幕（所有 Ui_* 变成空函数），
 * 此时计算器仍可纯串口工作 —— 用于屏幕故障时的兜底。
 */
#define UI_LCD_ENABLE 1

/* 初始化：点屏、清屏、画状态条与固定提示 */
void Ui_Init(void);

/* 状态条左侧：当前层标签（0=基础 1=函数 2=记忆 3=高级），内部有变更检测 */
void Ui_SetLayer(uint8_t layer);

/* 状态条右侧：记忆值文本（只传数字文本，函数内部加 "M="；空串表示无记忆） */
void Ui_SetMemText(const char *numText);

/* 表达式区：显示当前表达式（超长自动滚动显示结尾） */
void Ui_ShowExpr(const char *expr);

/* 结果区：右对齐显示结果（字号随长度自适应）；传空串表示清除 */
void Ui_ShowResult(const char *result);

/* 信息区：以红色显示「错误」+ 提示文本 */
void Ui_ShowError(const char *msg);

/* 清除信息区 */
void Ui_ClearInfo(void);

#endif
