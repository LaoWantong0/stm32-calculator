#ifndef __APP_CONFIG_H
#define __APP_CONFIG_H

/*
 * 应用层编译期开关（集中管理，避免各文件重复定义）
 */

/* 按键调试：置 1 时把物理按键原始掩码与短按/长按事件打印到串口。
 * 用于真机接线核对（启动 boot raw、电平变化 [RAW]、事件 [KEY]）。
 * 正常使用请保持 0。 */
#ifndef KEY_DEBUG
#define KEY_DEBUG 0
#endif

#endif
