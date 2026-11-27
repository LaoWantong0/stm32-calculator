#include "Serial.h"     // 本模块头文件（内部已包含 stm32f10x.h 和 stdio.h）
#include "board_config.h"   // 板级引脚 / 波特率（换板只改这里）
#include <stdarg.h>     // 提供 va_list、va_start、va_arg、va_end，供可变参数函数使用

#define SERIAL_RX_SIZE 128   // 接收环形缓冲区大小（字节），编译期常量

/* 接收环形缓冲区：中断负责写入（s_rxHead），主程序负责读取（s_rxTail） */
static volatile uint8_t  s_rxBuf[SERIAL_RX_SIZE];   // 缓冲区本体，volatile 防止编译器优化
static volatile uint16_t s_rxHead = 0;              // 写指针：中断服务函数写入后递增
static volatile uint16_t s_rxTail = 0;              // 读指针：主程序读取后递增

/* 串口初始化函数 */
void Serial_Init(void)
{
    GPIO_InitTypeDef  gpio;    // GPIO 初始化结构体
    USART_InitTypeDef usart;   // 串口初始化结构体
    NVIC_InitTypeDef  nvic;    // 中断向量控制器（NVIC）初始化结构体

    /* 打开 GPIOA 和 USART1 的时钟。STM32 外设使用前必须先使能时钟 */
    RCC_APB2PeriphClockCmd(BOARD_SERIAL_RCC, ENABLE);

    /* 配置 TX 为复用推挽输出（USART1_TX） */
    gpio.GPIO_Pin   = BOARD_SERIAL_TX_PIN;
    gpio.GPIO_Mode  = GPIO_Mode_AF_PP;    // 复用推挽输出（由 USART 外设控制该引脚）
    gpio.GPIO_Speed = GPIO_Speed_50MHz;   // 输出速度 50MHz
    GPIO_Init(BOARD_SERIAL_TX_PORT, &gpio);

    /* 配置 RX 为上拉输入（USART1_RX） */
    gpio.GPIO_Pin  = BOARD_SERIAL_RX_PIN;
    gpio.GPIO_Mode = GPIO_Mode_IPU;       // 上拉输入
    GPIO_Init(BOARD_SERIAL_RX_PORT, &gpio);

    /* 先用默认值填充结构体，再修改需要自定义的字段 */
    USART_StructInit(&usart);
    usart.USART_BaudRate = BOARD_SERIAL_BAUD;            // 波特率
    usart.USART_Mode     = USART_Mode_Tx | USART_Mode_Rx;// 同时允许发送和接收
    USART_Init(BOARD_SERIAL_USART, &usart);              // 把配置写入串口

    /* 使能“接收数据寄存器非空”中断：每收到一个字节触发一次 */
    USART_ITConfig(BOARD_SERIAL_USART, USART_IT_RXNE, ENABLE);

    /* 配置 NVIC，使能串口中断通道 */
    nvic.NVIC_IRQChannel                   = BOARD_SERIAL_IRQn;  // 串口中断号
    nvic.NVIC_IRQChannelPreemptionPriority = 1;            // 抢占优先级
    nvic.NVIC_IRQChannelSubPriority        = 1;            // 子优先级
    nvic.NVIC_IRQChannelCmd                = ENABLE;       // 使能该中断通道
    NVIC_Init(&nvic);                                      // 应用 NVIC 配置

    /* 最后使能串口外设，开始工作 */
    USART_Cmd(BOARD_SERIAL_USART, ENABLE);
}

/* 发送单个字节 */
void Serial_SendByte(uint8_t Byte)
{
    USART_SendData(BOARD_SERIAL_USART, Byte);                                    // 把数据写入发送寄存器
    while (USART_GetFlagStatus(BOARD_SERIAL_USART, USART_FLAG_TXE) == RESET);    // 等待 TXE=1，表示发送寄存器已空
}

/* 发送字符串 */
void Serial_SendString(const char *String)
{
    while (*String)                              // 循环直到遇到字符串结束符 '\0'
    {
        Serial_SendByte((uint8_t)*String++);     // 发送当前字符，指针后移
    }
}

/* 发送无符号整数（十进制） */
void Serial_SendNumber(uint32_t Number)
{
    char    buf[12];   // 临时存放各位数字（最多 10 位 + 结束符，12 足够）
    int     i = 0;     // 数字位数计数

    if (Number == 0)   // 特判 0，否则下面的 while 不执行会什么都不发
    {
        Serial_SendByte('0');
        return;
    }
    while (Number > 0)                       // 逐位取出（得到的是逆序）
    {
        buf[i++] = (char)('0' + (Number % 10));  // 取最低位并转成字符存入
        Number /= 10;                            // 去掉最低位
    }
    while (i > 0)                            // 逆序发出去，得到正确顺序
    {
        Serial_SendByte((uint8_t)buf[--i]);
    }
}

/* 格式化发送（可变参数） */
void Serial_Printf(const char *format, ...)
{
    char    buf[128];       // 格式化结果临时缓冲区
    va_list ap;             // 可变参数列表

    va_start(ap, format);                       // 从 format 之后开始取可变参数
    vsnprintf(buf, sizeof(buf), format, ap);    // 按格式写入 buf（限制长度防止越界）
    va_end(ap);                                 // 结束可变参数访问

    Serial_SendString(buf);                     // 把结果字符串发送出去
}

/* 从接收缓冲区取一个字节，无数据返回 -1 */
int Serial_GetChar(void)
{
    uint8_t c;

    if (s_rxHead == s_rxTail)   // 读写指针相等，说明缓冲区为空
    {
        return -1;
    }

    c = s_rxBuf[s_rxTail];                              // 取出读指针处数据
    s_rxTail = (uint16_t)((s_rxTail + 1) % SERIAL_RX_SIZE);   // 读指针环形后移
    return (int)c;                                      // 返回该字节（0~255）
}

/* 串口中断服务函数：每收到一个字节进入一次 */
void BOARD_SERIAL_IRQ_HANDLER(void)
{
    if (USART_GetITStatus(BOARD_SERIAL_USART, USART_IT_RXNE) != RESET)   // 判断是否为“接收非空”中断
    {
        uint8_t  c    = (uint8_t)USART_ReceiveData(BOARD_SERIAL_USART);  // 读取数据（读 DR 会自动清标志）
        uint16_t next = (uint16_t)((s_rxHead + 1) % SERIAL_RX_SIZE);  // 计算下一个写位置

        if (next != s_rxTail)       // 若缓冲区未满（不覆盖尚未读取的数据）
        {
            s_rxBuf[s_rxHead] = c;  // 存入数据
            s_rxHead = next;        // 更新写指针
        }
        /* 若缓冲区已满则丢弃该字节，防止覆盖未读取数据 */

        USART_ClearITPendingBit(BOARD_SERIAL_USART, USART_IT_RXNE);     // 清除中断挂起标志
    }
}
