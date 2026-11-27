# STM32 计算器（自绘载板 + 固件）

一个从**原理图 → PCB → 打样 → 焊接 → 固件 → 返修**完整走通的小型嵌入式项目：
基于 STM32F103C8T6 最小系统模块，自绘 86×92mm 双面载板，实现 3×7 矩阵键盘输入、
SPI TFT 显示、锂电池 Boost 升压供电的计算器。

> 这个仓库的重点不是"算 1+1"，而是**一块板从零到能用的全过程**：布局约束、载流校核、
> 丝印方向、封装镜像、电源路径、可制造性自检，以及踩过的坑。

---

## 1. 成品

| 正面（按键面） | 背面（模块 / 电源 / 接口） |
|---|---|
| ![front](PCB_compact/preview_front.png) | ![back](PCB_compact/preview_back.png) |

- 板尺寸：**86 × 92 mm**，2 层，1.6 mm，绿油白字
- 主控：STM32F103C8T6 最小系统模块（2×10 排针座，贴片）
- 显示：2.8" ILI9341 SPI TFT（1×14 排母）
- 输入：3 行 × 7 列矩阵键盘，21 键
- 供电：JST PH2.0 锂电池 → Boost 升压 5V；USB 与电池双路输入，肖特基二极管防倒灌
- 扩展：J_EXP 1×12 贴片焊盘（3V3 / GND / 空闲 IO / 触摸预留）

---

## 2. 硬件设计

### 2.1 系统框图

```
        ┌───────────────┐        SPI1 (9 MHz)      ┌──────────────┐
 3×7键盘│ STM32F103C8T6 │─────────────────────────▶│ ILI9341 TFT  │
 ──────▶│   最小系统模块 │  SCK/MOSI/CS/DC/RST/BLK  │  2.8" 240×320│
        │               │                          └──────────────┘
        │               │  USART1 (115200)  ──▶ 调试 / 上位机
        │               │
        └───────┬───────┘
                │ 3V3
        ┌───────▼───────┐   5V    ┌──────────┐  3V   ┌──────────┐
        │  载板电源网络  │◀────────│  Boost   │◀──────│ 锂电池    │
        │ 5V / 3V3 / GND │         │ 3V → 5V  │       │ PH2.0    │
        └───────▲───────┘         └──────────┘       └──────────┘
                │ USB 5V（经肖特基）
```

### 2.2 引脚分配

| 功能 | 引脚 | 说明 |
|---|---|---|
| 串口 TX / RX | PA9 / PA10 | USART1，115200，调试与烧录 |
| 键盘行 R0~R2 | PA0 / PA1 / PA2 | 输出扫描 |
| 键盘列 C0~C6 | PB0 / PB1 / PB5 / PB6 / PB7 / PB8 / PB2 | 输入上拉 |
| TFT SCK / MOSI | PA5 / PA7 | SPI1 |
| TFT MISO | PA6 | 只写屏时可不用 |
| TFT CS / DC | PA3 / PA4 | — |
| TFT RST | PB9 | 从 PA6 移过来，避开 SPI |
| TFT BLK | PA8 | PWM 调光 |
| 触摸（预留） | PB11~PB15 | 已引到 J_EXP 与屏座，驱动未实现 |

### 2.3 电源路径与载流

- **电池输入段**（BAT1 → D_BD1 → Boost VIN）电流最大，约 0.6~0.8 A
- **Boost 输出段**（D_BD2 → 5V 网络）≤ 0.3 A
- 全部电源走线 **0.6 mm / 1 oz**，按 IPC-2221 约 2 A 能力，留 6 倍以上余量
- 双路输入靠两只肖特基（SOD-323）隔离，USB 插着也能装电池

### 2.4 设计约束（踩过的坑，都写进自检脚本了）

| 问题 | 现象 | 根因 | 解决 |
|---|---|---|---|
| 封装 Y 坐标约定 | 电源线接到 GND 上 | 背面封装局部坐标与板坐标 Y 方向不一致 | 统一坐标约定，脚本重新生成 |
| 背面丝印镜像 | 从背面看是反字 | 未加 `justify mirror` | 背面文字统一镜像 |
| 丝印方向 | 立创EDA 与预览差 180° | 预览脚本对背面角度取反，而立创EDA 按原值渲染 | 预览与文件统一按原值 |
| 丝印越界 | 文字跑到板外 | 封装偏移未校验 | 新增 `check_silk.js` 自动检查 |
| 屏座 pin1 过压 | 屏白屏 | 旧板 pin1 接 5V，屏要求 3.3V | 新设计 pin1 改 3V3 |

### 2.5 屏幕失效的定位过程（真实案例）

现象：上电白屏，背光亮，无图像。

排查顺序（**先测量、再假设**）：

1. 量屏座 pin1 VCC、pin2 GND → 电压正常
2. 示波器看 SCK / MOSI 波形 → 有数据、幅度正常
3. 量 CS / DC / RST 电平与时序 → 正常
4. 降低 SPI 到 9 MHz、换多种初始化序列 → 仍白屏
5. 换一块同型号屏 → 正常显示
6. **结论**：板端 6 根信号全部正常，屏模块自身失效；旧板 pin1 曾长期 5V 过压，加速了失效

新版本已把屏座供电固定为 3V3。这个排查过程体现的方法（**分段排除 + 换件验证**）比结论本身更重要。

---

## 3. 固件

### 3.1 结构

```
User/
  main.c                 主循环：扫描键盘 → 解析表达式 → 刷新显示
  BSP/board_config.h     全部引脚与硬件参数（换板只改这里）
  BSP/Delay.c            延时
  Input/Key.c            3×7 矩阵扫描 + 消抖
  Input/KeyLogic.c       按键语义（数字 / 运算符 / 功能键）
  Input/Serial.c         USART1 中断 + 环形缓冲
  Core/Calculator.c      表达式求值
  Core/FnKey.c           函数键与 {name} 记号解析
  UI/Lcd.c               ILI9341 驱动（SPI1 轮询写）
  UI/Ui.c, UiLayout.c    界面绘制与布局
  App/app_input.c        按键 → 输入缓冲
  App/app_exec.c         执行 / 求值
  App/app_layer.c        多级显示层
  System/                StdPeriph 配置与中断
  test/                  PC 端单元测试（stub 掉硬件，无板也能跑）
```

### 3.2 PC 端单元测试

业务逻辑（表达式求值、按键语义、输入缓冲、显示布局）与硬件解耦，
`User/test/` 用 stub 替换 LCD / 按键 / 串口，可以直接在电脑上编译运行：

```bat
powershell -File User\test\run_tests.ps1
```

没有板子也能验证逻辑，这是本项目里**唯一能在 CI 上跑的回归测试**。

### 3.3 编译与烧录

```bat
:: Keil uVision（StdPeriph 库）
UV4.exe -r project.uvprojx -j0 -o build.log
fromelf --bin Objects\project.axf --output calculator.bin

:: UART ISP 烧录（需先按住 KEY2 再上电进 bootloader）
powershell -File Tools\isp_flash.ps1 -Port COM12
```

成功标志：`*** FLASH SUCCESS ***`

---

## 4. PCB 生成与自检

`PCB_compact/gen_pcb.ps1` 直接生成 `calc.kicad_pcb`（**不要手改生成的板档**）。

```bat
powershell -ExecutionPolicy Bypass -File PCB_compact\gen_pcb.ps1
node PCB_compact\check_netmap.js     :: 网表 ↔ PCB 连接一致性
node PCB_compact\check_overlap.js    :: 焊盘/丝印重叠
node PCB_compact\render_svg.js       :: 渲染预览
node PCB_compact\check_silk.js       :: 丝印是否越界
node PCB_compact\make_final.js       :: 合成总图
```

改板流程固定为：**改脚本 → 重新生成 → 跑全套自检 → 立创EDA 复核 → 下单**。

---

## 5. 目录

```
├─ User/            固件（BSP / Input / Core / UI / App / System）
│  └─ test/         PC 端单元测试（stub 硬件，无板可跑）
├─ PCB_compact/     载板：生成脚本、自检脚本、KiCad 板档、预览图
├─ Tools/           ISP 烧录、串口日志、字模生成
├─ Library/         StdPeriph 库
├─ Start/           启动文件、内核文件
└─ project.uvprojx  Keil 工程
```

---

## 6. 已知问题

- 2.8" 屏模块（28005）实物失效，板端信号已排除，需更换屏模块
- 触摸功能硬件已布线，驱动未实现（本项目只做计算器）
- `calc.kicad_pcb` 仅自动布通电源网络，信号线需在 EDA 内手工布线

---

## 7. 可以改进的地方

- 屏座加 TVS / 限流电阻，防止再次过压
- 电源路径加理想二极管（替代肖特基，降低压降）
- 增加 SWD 排针，省掉每次按键进 bootloader
- 键盘扫描改定时器中断 + 状态机，主循环更干净
- 增加低功耗休眠（不用时关背光 + Stop 模式）
