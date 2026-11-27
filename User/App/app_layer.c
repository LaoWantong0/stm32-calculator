#include "app_layer.h"
#include "Serial.h"
#include "Ui.h"

/* 当前物理层：0=基础 1..8=Fn1..Fn8 */
static uint8_t s_layer = APPLAYER_BASE;

/* 各层串口提示文案：下标即层号（0 = 基础层），改文案只动这一张表 */
static const char *const s_layerHint[APPLAYER_COUNT] =
{
    "\r\n[Base]\r\n> ",
    "\r\n[Fn1: sqrt sin cos tan log ln exp abs ^ % ( ) pi e]\r\n> ",
    "\r\n[Fn2: mr m+ m- mc ans asin acos atan]\r\n> ",
    "\r\n[Fn3: 0=DEG/RAD  1=factorial !]\r\n> ",
    "\r\n[Fn4: 1=A 2=B 3=D 4=F 5=X 6=Y  7=stoA 8=stoB 9=stoD 0=stoF +=stoX -=stoY]\r\n> ",
    "\r\n[Fn5: 1=HEX 2=DEC 3=OCT 4=BIN 5=frac 6=abc 7=dms 8=eng 9=sci]\r\n> ",
    "\r\n[Fn6: 7=nPr 8=nCr 9=gcd 0=lcm (infix)]\r\n> ",
    "\r\n[Fn7: 0=randint 1=rand 2=sum 3=mean 4=sd 5=ssum 6=min 7=max 8=cnt 9=data +=sclr]\r\n> ",
    "\r\n[Fn8: 1=slope 2=icpt 3=corr 4=lin 5=quad 6=quadm 7=disc 8=xdata 9=cre +=cim -=cub *=cubm /=cubl 0=comma]\r\n> "
};

/* 记录层号（越界归零）并同步屏幕状态条 */
static void ApplyLayer(uint8_t layer)
{
    s_layer = (uint8_t)(layer % APPLAYER_COUNT);
    Ui_SetLayer(s_layer);
}

void AppLayer_Init(void)
{
    ApplyLayer(APPLAYER_BASE);   // 复位层号 + 屏幕状态条显示基础层
}

uint8_t AppLayer_Get(void)
{
    return s_layer;
}

void AppLayer_Next(void)
{
    s_layer = (uint8_t)((s_layer + 1) % APPLAYER_COUNT);   // 0..8 循环
    AppLayer_Show(s_layer);                                // 打印提示 + 更新屏幕
}

void AppLayer_Show(uint8_t layer)
{
    ApplyLayer(layer);                              // 记录层号（越界归零）+ 状态条
    Serial_Printf("%s", s_layerHint[s_layer]);      // 该层按键说明（串口）
}

void AppLayer_Reset(void)
{
    ApplyLayer(APPLAYER_BASE);   // 静默回到基础层（不打印提示）
}
