# 固件目录与提交规范（STM32F103CBT6）

本目录用于管理 `STM32F103CBT6-RS485控制板`（主控 MCU：`STM32F103CBT6`，外部晶振 `8 MHz`）的嵌入式固件与通信协议定义。为保证仓库整洁、可评审、不混入编译垃圾，请严格按本规范提交。

---

## 1. 优先单独提交的核心内容（重点）

请先开独立分支（如 `fw/board-config-and-protocol`）单独提交以下 **3 项核心板级与协议配置**，便于软硬件联调对齐与文档归档：

1. **GPIO 引脚与极性配置**（建议放 `firmware/BSP/board_pins.h` + CubeMX `.ioc`）
   - 严格对照硬件定版验收表：[RS485控制板-STM32F103CBT6定版验收-20261130.md](../docs/specifications/RS485控制板-STM32F103CBT6定版验收-20261130.md)
   - 明确列出 `IN1 ~ IN6`（光耦输入有效电平/去抖参数）、`OUT1 ~ OUT12`（高边驱动有效电平与上电默认安全关闭态）、`AD1 ~ AD4`（`PA0 ~ PA3`，注明霍尔扩展板 `10k / 10k` 分压换算参数）、`RS485_EN`、`LED` 与按键引脚。
2. **串口与 RS485 外设配置**（建议放 `firmware/BSP/board_uart.c/.h` 或 `firmware/Config/uart_cfg.h`）
   - 明确外部 `8 MHz` 晶振时钟配置、RS485 实际外设号、默认波特率/数据位/校验位/停止位。
   - 明确 RS485 半双工 `DE/RE` 方向控制时序（发送前切发送态，等待 `TC` 传输完成标志后再切回接收态）及 USB（`CH340K`）调试串口配置。
3. **通信协议定义与点表**（建议放 `firmware/Protocol/README.md` + `firmware/Protocol/protocol_def.h`）
   - 说明协议类型（如 Modbus RTU / 自定义帧格式）、默认从站地址、CRC 校验规则、帧超时与错误码。
   - 给出完整寄存器/点位映射表（`6DI`、`12DO`、`4AD` / 4 路霍尔电流值、单位与缩放倍率、读写权限及掉电/上电默认行为）。

---

## 2. 推荐目录划分

```text
firmware/
├── BSP/          # 板级引脚定义、时钟、GPIO/UART/ADC 初始化（重点）
├── Config/       # 串口参数、采样周期、默认站号等集中配置（重点）
├── Protocol/     # 通信协议文档 README.md、点表与协议解析源码（重点）
├── Core/         # 启动代码、主循环与中断入口
├── App/          # IO 业务逻辑、状态机、保护与故障处理
└── README.md
```

---

## 3. 严禁提交的内容（黑名单）

`.gitignore` 已配置拦截规则，提交前请用 `git status` 自查，**不要把以下内容推上仓库**：

- **编译产物与中间文件**：`build/`、`Objects/`、`Listings/`、`Debug/`、`Release/`、`*.hex`、`*.bin`、`*.elf`、`*.axf`、`*.map`、`*.o`、`*.d`、`*.crf`、`*.dep`、`*.lst`、`*.build_log.htm`
- **IDE 个人本地配置与缓存**：`*.uvguix.*`、`*.uvoptx`、`.mxproject`、`.vscode/`、`.idea/`、`.settings/`
- **零散临时测试工程/脚本**：个人测试用的一次性工程、未整理的拷贝文件夹（如 `test1/`、`新建文件夹/`）
- **敏感信息**：设备密钥、Wi-Fi/服务器密码、含个人本机绝对路径的配置

---

## 4. 提交流程与要求

1. **正常源码与工程定义正常提交**：业务源码（`.c/.h`）、工程构建文件（如 `.uvprojx` / `CMakeLists.txt` / `.ioc`）正常提交即可；**唯独编译产物、中间文件和 IDE 个人缓存不要推**。
2. **不要直接推 `main` 分支**：请基于最新 `main` 拉功能分支（如 `fw/board-config-and-protocol`），完成后提 Pull Request。
3. **如实标注验证状态**：PR 说明里写清编译器/IDE 版本（如 Keil MDK / CubeIDE / arm-none-eabi-gcc）、构建方式以及是否已完成实板验证（未实测项须明确标注「未实板验证」）。

---

## 5. 固件烧录与调试流程（USB UART ISP / SWD）

> **实测状态**：主控板支持**仅插 USB 独立供电**（`J2` → `U3 TPS2113A` → `SYS_5V` → `U4 AMS1117-3.3` → `MCU_3V3`），软件侧已实测通过板载程序烧录与启动运行。

### 5.1 USB 口串口烧录（UART ISP，无需外接下载器）

板载 `J2`（USB Type-B）经 `U5`（`CH340K`）直连 `STM32F103CBT6` 的 `USART1`（`PA9/PA10`）；`BOOT1/PB2` 已硬件下拉为 `0`，且未做 DTR/RTS 自动冷启动，按以下 5 步即可完成烧录：

1. **拉高 `BOOT0`**：用跳线帽短接 **`J5`（3P 排针）的 `BOOT0` 与 `3.3V` 侧**（使 `BOOT0 = 1`）。
2. **插上 USB 线**：接入 `J2`，确认 `LED1 / LED2` 电源灯亮，电脑设备管理器识别出 `USB-SERIAL CH340 (COMx)`。
3. **手动复位进 Bootloader**：按一下板载复位键 **`SW1`**。
4. **下载固件（二选一）**：
   - **STM32CubeProgrammer（推荐）**：右上角选 **`UART`** → 选择对应 `COMx`、波特率 **`115200`**、校验位 **`Even`（偶校验）** → 点击 **`Connect`** → 选择 `.hex` 或 `.bin`（起始地址 `0x08000000`）→ 点击 **`Start Programming`**。
   - **FlyMcu / mcuisp**：选择 `COMx`、波特率 `115200`，底部勾选/选择 **「不使用 DTR/RTS」** → 导入 `.hex` → 点击「开始编程」。
5. **切回正常运行**：烧录完成后**拔掉 `J5` 跳线帽**（或插回 `GND` 侧，由板载 `10 kΩ` 下拉保持 `BOOT0 = 0`），再按一下 **`SW1` 复位**，固件即开始运行。

### 5.2 SWD 接口调试下载（开发期推荐）

如需高频修改代码或在线单步调试，可直接连接板载 **`J6` 4P SWD 排针**（引脚顺序：`3.3V / SWDIO / SWCLK / GND`），配合 ST-Link / DAP-Link 直接下载运行，无需反复插拔 `J5` 跳线帽。
