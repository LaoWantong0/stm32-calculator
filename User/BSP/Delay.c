#include "Delay.h"   // 本模块头文件

/*
 * Delay_us：微秒级延时
 * 原理：使用 Cortex-M3 内核自带的 SysTick（系统滴答）定时器，
 *       每 1 微秒产生一次计数完成（COUNTFLAG 置位），通过轮询该标志实现延时。
 *       不开启中断，纯轮询，简单可靠。
 */
void Delay_us(uint32_t us)
{
    uint32_t load = SystemCoreClock / 1000000 - 1;   // 1 微秒需要的计数值（72MHz 时为 71）

    SysTick->CTRL = 0;        // 先关闭 SysTick，准备重新配置
    SysTick->LOAD = load;     // 设置重装载值（计数到 0 后自动重载）
    SysTick->VAL  = 0;        // 清空当前计数值
    SysTick->CTRL = 0x00000005;  // 使能定时器(bit0=1)、使用内核时钟(bit2=1)、关闭中断(bit1=0)

    while (us--)              // 循环 us 次，每次等待一个微秒
    {
        while ((SysTick->CTRL & 0x00010000) == 0);   // 轮询 COUNTFLAG(bit16)：为 1 表示已数满 1 微秒
    }

    SysTick->CTRL = 0;        // 延时结束，关闭 SysTick
}

/*
 * Delay_ms：毫秒级延时
 * 原理同 Delay_us，只是重装载值为 1 毫秒对应的计数值。
 */
void Delay_ms(uint32_t ms)
{
    uint32_t load = SystemCoreClock / 1000 - 1;   // 1 毫秒需要的计数值（72MHz 时为 71999）

    SysTick->CTRL = 0;        // 先关闭 SysTick
    SysTick->LOAD = load;     // 设置 1ms 重装载值
    SysTick->VAL  = 0;        // 清空当前计数值
    SysTick->CTRL = 0x00000005;  // 使能、内核时钟、无中断

    while (ms--)              // 循环 ms 次，每次等待一个毫秒
    {
        while ((SysTick->CTRL & 0x00010000) == 0);   // 等待 COUNTFLAG 置位
    }

    SysTick->CTRL = 0;        // 延时结束，关闭 SysTick
}
