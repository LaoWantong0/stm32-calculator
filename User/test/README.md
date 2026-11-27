# Calculator / FnKey / KeyLogic / UiLayout / Ui / App 单元测试（PC 端）

在电脑上直接跑 `Core/Calculator.c`、`Core/FnKey.c`、`Input/KeyLogic.c`、`UI/UiLayout.c`、`UI/Ui.c`
以及 `App/` 应用层的逻辑，用来验证 / 回归测试，**不依赖单片机**。

> 源码已按分层目录组织：`User/App`（应用层）、`User/Core`（纯逻辑）、`User/Input`（输入驱动）、
> `User/BSP`（板级延时）、`User/UI`（显示）、`User/System`（CMSIS/中断）。本目录的 `CMakeLists.txt` 已同步包含路径。

## 为什么能跑

`Calculator.c` / `FnKey.c` 只用到标准整型，不碰任何寄存器。测试时用一个**桩头文件** `stm32f10x.h`
（里面只有 `#include <stdint.h>`）替代真实的硬件头文件，就能在 PC 上用 gcc 编译。

`KeyLogic.c` 更彻底：按键的去抖/短按/长按**判定逻辑与 GPIO 完全分离**，`Key.c` 只负责读引脚、每拍延时 10ms，
再把"这一拍哪个键被按下"喂给 `KeyLogic`。因此测试直接按 tick 造按键波形，就能精确验证时序，无需硬件。

`UiLayout.c` 是"界面排版规则"的纯函数（结果字号自适应、每行字数、滚动偏移、右对齐起点），只算数字、不碰像素，
所以也能在 PC 上直接断言。

更进一步，`Ui.c`（界面绘制）虽然会调用 `Lcd` 驱动，但用 `lcd_pc.c` 这个**内存假屏**替换真实 ILI9341 驱动后，
就能用**真实的** `Ui.c` / `Font.c` / `UiLayout.c` 在 PC 上把界面**真的渲染出来**（还能导出 BMP 用图片查看器查看），
并对"变更检测、无残影、右对齐、字号自适应、无字形越界"等行为做断言。

`App/` 应用层会调用串口、屏幕和按键扫描，不能直接编译。`stub_app_io.c` 把这三类外部依赖换成内存实现：
`Serial_Printf` 写进可断言的文本缓冲、`Serial_GetChar` 从预置队列取字符、`Ui_*` 记录最后一次调用的参数、
`Key_Scan` 从事件队列返回结果。于是 `App/*.c` 在 PC 上**原样编译**，测试可以直接断言
"串口打印了什么、屏幕显示了什么、Fn 层有没有切换、按键事件有没有被消费"。

## 文件说明

| 文件 | 作用 |
|---|---|
| `test_calculator.c` | 计算器测试主程序：逐字符喂表达式 → 求值 → 格式化，与期望值比对 |
| `test_fnkey.c` | 功能键测试主程序：查表 / Fn 层映射 / `{name}` 记号解析 + 端到端求值 |
| `test_keylogic.c` | 按键时序测试主程序：按 tick 喂按键波形，验证去抖 / 短按 / 长按 / 换键 |
| `test_uilayout.c` | 排版规则测试主程序：结果字号自适应边界、每行字数、滚动偏移、右对齐起点、满行一致性 |
| `test_ui.c` | 界面渲染测试主程序：链接真实的 `Ui.c`/`Font.c`/`UiLayout.c` + `lcd_pc.c` 假屏，断言界面行为并导出 BMP |
| `test_app_cmd.c` | App 命令层测试：大小写比较 / 进制名 / 记忆 / 变量 / 进制与显示转换 / 统计 |
| `test_app_exec.c` | App 执行层测试：求值 / 清零 / 退格 / 命令识别 / 功能键执行 / 按名执行 |
| `test_app_layer.c` | Fn 层状态测试：初始化 / 循环切换 / 越界归一 / 提示文案 / 屏幕状态条同步 |
| `test_app_input.c` | 输入路由测试：串口字符 / `{name}` 记号 / 物理按键 / Fn 分发 / 串口优先 / 连续计算 / C 键长按 |
| `stub_app_io.c` / `stub_app_io.h` | `Serial` + `Ui` + `Key` 的 PC 桩：文本断言、输入队列、UI 调用记录、按键事件队列 |
| `lcd_pc.c` / `lcd_pc.h` | ILI9341 的 **PC 桩**（内存假屏）：实现同名 Lcd 接口，另提供读像素 / 计数 / 导出 BMP / ASCII 缩略图 |
| `stm32f10x.h` | 桩头文件，替代真实硬件头，仅供 PC 编译 |
| `CMakeLists.txt` | 九套测试的构建描述（可执行文件 / 包含路径 / 链接库 / CTest 注册） |
| `run_tests.ps1` | 便捷封装：调用 CMake 配置、构建并运行 CTest（PowerShell，纯 ASCII） |

> 注意：本目录不在 Keil 工程（`.uvprojx`）的文件列表里，**不会影响单片机固件编译**。

## 怎么跑

需要 gcc（MinGW-w64 / w64devkit 等）和 CMake ≥ 3.20，并加入 PATH。

**方式一：CMake + CTest（推荐，在工程根目录执行）**

```powershell
cmake -S User/test -B build/test -G Ninja
cmake --build build/test
ctest --test-dir build/test --output-on-failure
```

没有 Ninja 时改用 `-G "MinGW Makefiles"`。构建产物都在 `build/test/`（已加入 `.gitignore`），
不污染源码目录；9 套测试由 CTest 统一运行，全部通过时退出码为 0。

**方式二：一键脚本（内部就是上面的 CMake 流程）**

```powershell
powershell -ExecutionPolicy Bypass -File User\test\run_tests.ps1
```

**方式三：手动编译单套测试（了解链接关系，在工程根目录执行）**

```powershell
gcc -std=c99 -Wall -I User -I User/Core -I User/UI -I User/Input -I User/test User/Core/Calculator.c User/test/test_calculator.c -o User/test/test_calculator.exe -lm
.\User\test\test_calculator.exe
```

其余八套的源码组合与包含路径见 `User/test/CMakeLists.txt` 里的 `add_pc_test(...)`；
手动编译时注意把 `-I User/test` 放在最后，桩 `stm32f10x.h` 才会优先命中。

> 运行 `test_ui`（CTest 把工作目录设为工程根目录）会在 `User/test/` 下生成
> `out_ui_normal.bmp` / `out_ui_long.bmp`，可直接用看图软件打开核对界面。

## 输出示例

```
==== Calculator 单元测试 ====
[PASS] 1+2*3        = 7
[PASS] sqrt(9)      = 3
[PASS] 2^10         = 1024
...
56/56 通过

==== FnKey 单元测试 ====
[PASS] Find sqrt = 插入 "sqrt("
[PASS] Fn1 1 -> sqrt
[PASS] {sqrt} 解析为 DONE/sqrt
[PASS] {sin}{pi}/2{)} -> 1
...
116/116 通过

==== KeyLogic 单元测试 ====
[PASS] 短按: 按下阶段无事件
[PASS] 抖动被滤除: 全程无任何事件
[PASS] 长按: 62 拍触发 LONG '7'
[PASS] 长按期间只报一次 LONG
[PASS] long=3: 第 4 拍触发 LONG '9'
...
14/14 通过

==== UiLayout 单元测试 ====
[PASS] ResultScale: 9 字/308 -> x4
[PASS] ResultScale: 10 字/308 -> x2
[PASS] CharsPerLine: 320/x4 = 10
[PASS] ScrollOff: 25/20 跳过 5
[PASS] RightX: 320 宽 10 位 x4 = 0
...
29/29 通过

==== Ui 界面渲染测试（PC 假屏）====
[PASS] 初始: 状态条已绘制
[PASS] 变更检测: 重复设置同层不重绘
[PASS] 结果: 10 字仍完整显示(未丢弃末位)
[PASS] 记忆: 换成短值后无残留像素
[PASS] 总体: 全程无字形被跳过(坐标未出错)
...
26/26 通过

==== App_cmd 单元测试 ====
[PASS] M+: 无结果时提示 No result yet
[PASS] Str_Eq_CI: 混合大小写
[PASS] HEX: 255 -> FF
[PASS] frac: 0.75 -> 3/4
[PASS] Stat addx: 加入 X 不清空 Y
...
52/52 通过

==== App_exec 单元测试 ====
[PASS] App_Eval: 1+2 = 3
[PASS] App_Eval: 整条 stoA 走变量存储
[PASS] Mem_Cmd_Check: stoA 识别成功
[PASS] FnKey_Exec: BASE 解析多字符进制值
...
71/71 通过

==== App_layer 单元测试 ====
[PASS] Next: Fn8 之后回基础层
[PASS] Show(9): 越界归一到 0
[PASS] Reset: 静默（不打印 [Base]）
...
34/34 通过

==== App_input 单元测试 ====
[PASS] 按键: 短按 C 清零（不切层）
[PASS] 长按 C: 0 -> Fn1
[PASS] Fn1: 短按 C 取消并回基础层
[PASS] 优先级: 本轮跳过按键扫描
[PASS] 连续计算: Ans 自动接续
...
51/51 通过
```

全部通过时进程返回码为 `0`，有失败用例返回 `1`（便于接入 CI）。

## 怎么加用例

打开 `test_calculator.c`，在 `tests[]` 数组里加一行即可：

```c
{ "表达式", "期望结果" },
```

`test_fnkey.c` 则直接调用 `FnKey_Find` / `FnKey_LayerMap` / `FnToken_Feed`，或用 `eval_to()` 做端到端断言。

`test_keylogic.c` 用 `tick(&kl, raw, &lg)` / `ticks(&kl, raw, n, &lg)` 喂入 n 拍按键波形（`raw` = 被按下的键，`0` = 松开），
再断言 `Log` 里的 `shorts` / `longs` 次数与 `lastKey`；改阈值就换 `KeyLogicCfg` 参数，验证状态机确实不依赖写死的数字。

`test_uilayout.c` 直接对 `UiLayout_ResultScale` / `UiLayout_CharsPerLine` / `UiLayout_ScrollOff` / `UiLayout_RightX`
做边界断言（如 `len` 在字号分界处的取值、宽度装不下时返回 0）；改排版规则后这些断言会立刻报错。

`test_ui.c` 通过 `lcd_pc.c` 的假屏来断言界面行为：`Pc_DrawCalls()` 验证"内容没变就不重绘"，
`Pc_CountNotColor()` 验证"清屏无残留 / 旧内容被擦除"，`Pc_GetPixel()` + 自写的 `Bounds()` 验证右对齐与字号，
`Pc_SkippedGlyphs()` 验证没有任何字形因坐标算错而越屏被丢弃。还可用 `Pc_SaveBmp()` 导出图片、`Pc_PrintMosaic()` 打印 ASCII 缩略图。

`test_app_*.c` 统一用 `check(条件, "用例名")` 记一条断言，程序末尾打印 `通过数/总数`，退出码表示结果。
`test_app_cmd.c` / `test_app_exec.c` 用 `seed_ans("表达式")` 直接调 Core 层造"上次结果"，用 `state_reset()`
清记忆 / 统计 / 变量与串口缓冲；`test_app_input.c` 用 `feed("1+2=")` 模拟串口逐字符输入，
用 `press(KEY_EV_SHORT, '5')` 模拟一次物理按键扫描结果。

## 背景

这套测试已抓到真实 bug：

1. `Calc_FloatToString()` 去小数末尾零的方向写反，导致 `10/4` 输出 `2.500000` 而不是 `2.5`；
2. `Calc_Input()` 的合法字符白名单漏了 `^`，导致 `2^10` 里的 `^` 被丢弃、实际算成 `210`；
3. 桩头 `stm32f10x.h` 没有 `NULL` 定义，`FnKey.c` / `KeyLogic.c` 因此改写字面量 `0` —— 顺带逼出"纯逻辑模块零标准库依赖"这条约束。
4. `Str_Eq_CI()` 只把第一个参数转小写，而 `Mem_Cmd_Check()` 拼出的 `"stoA"` 字面量含大写字母，导致**串口手输 `stoA` 永远存不进变量**（Fn4 的 `stoA` 走 `FNKT_STORE` 分支，恰好掩盖了问题）。现已两侧统一转小写。
5. `Calc_FloatToString()` 用 `value * 1e6` 整体放大后转 `long long`，当结果落在约 `9.2e12`～`1e15` 之间时（如 `2^44`）会溢出，输出**空字符串**。现改为整数/小数分开取整；同时把分数/度分秒的内部整数类型改为 `long long`，避免 32 位平台上大数值溢出。

阶段十二新增的 `test_fnkey.c` 还给 `{name}` 记号解析与 Fn 层映射做了"虚拟测试"（硬件不在手边时先验证逻辑）；
`test_keylogic.c` 把**按键时序也搬进 PC**，14 条用例覆盖去抖滤毛刺、短按、长按阈值（61/62 拍）、长按只报一次、换键，
并且阈值靠 `KeyLogicCfg` 传入 —— 用 `{1,3}` 这组参数即可证明状态机没有写死 600ms。

阶段十三新增的 `test_uilayout.c` 把 TFT 界面的**排版规则**（不依赖像素）在 PC 上验证，
`test_ui.c` 更进一步：用内存假屏把**真实界面渲染出来**再断言。这一步立刻抓到一个真实 bug ——
`UiLayout_ResultScale` 原按"整屏 320px"给出 `<=10→x4 / <=20→x2` 的分级，但 `Ui.c` 实际只留出 308px
（左右各 6px 边距），于是 **10 个字选 x4 需要 320px、放不下第 10 个字，末位会被 `Lcd_DrawGlyph` 静默丢弃**。
现已把 `ResultScale` 改为**按可用宽度**计算（自洽于 `CharsPerLine`），并加了"每个长度都选到放得下且最大的字号"的遍历断言。

修改 `User/Core/Calculator.c` / `User/Core/FnKey.c` / `User/Input/KeyLogic.c` / `User/UI/UiLayout.c` / `User/UI/Ui.c`
或 `User/App/*.c` 后建议都跑一遍回归。

Step 5 给 `App/` 补了四套 PC 测试（`stub_app_io.c` 替换串口 / 屏幕 / 按键），顺带抓出上面的 `Str_Eq_CI` bug，
并回归了 C 键短按清零 / 长按切层、Fn 层短按 C 取消、串口优先于按键、Ans 连续计算等行为。
Step 9 做功能全量核对时又抓到 `Calc_FloatToString()` 的大数溢出（`2^44` 显示为空），已修复并补回归用例。
目前共 **449 条**用例（56 + 116 + 14 + 29 + 26 + 52 + 71 + 34 + 51）。
