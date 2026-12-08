<div align="center">

# Industrial RS485 Modular IO Controller Suite

**基于 STM32F103CBT6 的工业多通道 RS485 IO 控制与模块化扩展硬件套件**

*1 块工业主控板 · 2 块强电/高压隔离扩展板 · 1 块已实测隔离 USB-RS485 调试工具板*

[![MCU](https://img.shields.io/badge/MCU-STM32F103CBT6-03234B?style=flat-square&logo=stmicroelectronics&logoColor=white)](./hardware/eda/rs485-io-board/README.md)
[![Bus](https://img.shields.io/badge/Bus-RS485%20%2F%20Modbus%20RTU-007ACC?style=flat-square)](./hardware/eda/usb-rs485-converter/README.md)
[![Hall](https://img.shields.io/badge/Current%20Sense-100V%20%2F%2030A%20(4800Vrms)-2E8B57?style=flat-square)](./hardware/eda/hall-4ch-board/README.md)
[![Relay](https://img.shields.io/badge/Relay-12%C3%97%20G2R--1%20(10A%2F250VAC)-D97706?style=flat-square)](./hardware/eda/relay-12ch-board/README.md)
[![DRC](https://img.shields.io/badge/PCB%20DRC-0%20Error%20%2F%200%20Warning-16A34A?style=flat-square)](#验证与交付状态)
[![License](https://img.shields.io/badge/License-MIT-2563EB?style=flat-square)](./LICENSE)

[系统架构](#系统架构) · [套件总览](#套件总览) · [3D / 2D 硬件预览](#3d--2d-硬件预览) · [核心工程指标](#核心工程指标) · [验证状态](#验证与交付状态) · [工程文件与目录](#仓库目录与快速入口)

</div>

---

## 项目简介

本项目是一套面向工业现场多通道采集与功率开关控制的**模块化硬件系统**。系统采用**强弱电物理分层架构**：将 **100V / 30A 直流霍尔电流采样** 与 **12 路 250VAC / 10A 继电器输出** 拆分为独立子板，通过统一的 `3.81 mm` 工业插拔端子与主控板直连，实现：

- **免主控返工扩展**：主控板定版后可按场景自由选配采样与继电器子板；
- **全套 BOM 物料复用**：主控板与两块扩展板统一 `LAIL-PTB3.81` 2P/3P 接插件与 `0805` 阻容/二极管料号体系；
- **完整可复现开源资料**：仓库包含全部 4 块板的 **嘉立创EDA 专业版原生工程（原理图 + PCB）**、标准 BOM、完整 STM32 引脚极性表与实测复核报告。

---

## 系统架构

```mermaid
flowchart LR
    PC["上位机 / 产测主机"] <-->|"USB ↔ 隔离 RS485<br/>实测 9600~460800 bps"| U485["隔离 RS485 转 USB<br/>已打样焊接并实测通过"]
    U485 <-->|"RS485 差分总线<br/>MAX3485 + SM712"| MAIN["STM32F103CBT6 主控板<br/>82×82 mm · 6DI / 12DO / 4AD"]
    HALL["4 路霍尔电流采样板<br/>134×71 mm · 100V / 30A"] -->|"4× 0~5V 隔离模拟输出<br/>AD1~AD4 (10k/10k 分压)"| MAIN
    MAIN -->|"12× 24V 隔离高边驱动<br/>OUT1~OUT12 (3.81-2P)"| RELAY["12 路继电器扩展板<br/>210×76 mm · G2R-1 10A/250VAC"]
```

---

## 套件总览

| 序号 | 模块名称 | 尺寸 / 层数 | 核心器件与接口 | 状态 | 详细资料 |
| :---: | :--- | :---: | :--- | :---: | :--- |
| **01** | **工业主控板**<br>`STM32F103CBT6-RS485控制板` | `82 × 82 mm`<br>双层 1oz | `STM32F103CBT6` · `WRB2405S` 隔离电源 · `TPS2113A`<br>`6DI` 光耦 + `12DO` 24V 高边 + `4AD` + `MAX3485` + `CH340K` | `✅ DRC / 验收已通过` | [说明](./hardware/eda/rs485-io-board/README.md) · [验收表](./docs/specifications/RS485控制板-STM32F103CBT6定版验收-20261130.md) · [BOM](./hardware/eda/rs485-io-board/BOM-20261130.csv) |
| **02** | **高压电流采样板**<br>`4路霍尔电流采样板` | `134 × 71 mm`<br>双层 | 4× `CH704050CT`（±50A / `4800 Vrms`）· 4× `65A` 端子<br>双层 `6.0 mm` 全绿油宽铜 · `17.8 mm` 无铜隔离带 | `✅ DRC / 网表已通过` | [说明 / BOM / 换算公式](./hardware/eda/hall-4ch-board/README.md) |
| **03** | **功率继电器扩展板**<br>`12路继电器扩展板` | `210 × 76 mm`<br>双层 1oz | 12× `G2R-1` 24VDC（`10A @ 250VAC / 30VDC`）<br>`14.25 mm` 无铜隔离带 · `SS34` 续流 + 状态灯 + `COM/NO/NC` | `✅ DRC / 网表已通过` | [说明 / BOM / 原理图](./hardware/eda/relay-12ch-board/README.md) |
| **04** | **配套调试工具板**<br>`隔离 RS485 转 USB` | 双层 | `CH340` + 隔离 RS485 收发模块 + `120 Ω` 终端跳线<br>TVS 防护 · 收发状态 LED · 5-213 外壳装配适配 | `✅ 已实测通过` | [联调记录](./hardware/eda/usb-rs485-converter/README.md) · [复核意见](./docs/USB转RS485通信检测报告-硬件复核意见_2026-12-02.md) |

---

## 3D / 2D 硬件预览

### 01 · 工业主控板 — `STM32F103CBT6-RS485控制板`

> `82 × 82 mm` · `2-Layer 1oz` · `24V 隔离供电` · `6DI / 12DO / 4AD / RS485 / USB / SWD` · `DRC 0/0`

| 实物正面（已上电调试与程序烧录） | 实物背面（双层工艺与底层通道丝印） |
| :---: | :---: |
| <img src="./docs/images/main-real-top.jpg" width="430" alt="Main Real Top" /> | <img src="./docs/images/main-real-bottom.jpg" width="430" alt="Main Real Bottom" /> |
| **3D 正面渲染** | **3D 背面渲染** |
| <img src="./docs/images/main-3d-top.jpg" width="430" alt="Main 3D Top" /> | <img src="./docs/images/main-3d-bottom.jpg" width="430" alt="Main 3D Bottom" /> |

<details>
<summary>展开查看主控板 2D PCB 正反面版图</summary>

| 2D 正面（Top Layer） | 2D 背面（Bottom Layer，实物正视） |
| :---: | :---: |
| <img src="./docs/images/pcb-top.png" width="430" alt="Main 2D Top" /> | <img src="./docs/images/pcb-bottom.png" width="430" alt="Main 2D Bottom" /> |

</details>

---

### 02 · 高压电流采样扩展板 — `4路霍尔电流采样板`

> `134 × 71 mm` · `100V / 30A 直流一次侧` · `CH704050CT (±50A / 4800 Vrms)` · `17.8 mm 无铜隔离带` · `DRC 0/0`

| 实物试装实拍 | 3D 正面渲染 |
| :---: | :---: |
| <img src="./docs/images/hall-4ch-real.jpg" width="430" alt="Hall 4ch Real" /> | <img src="./docs/images/hall-4ch-3d-top.jpg" width="430" alt="Hall 3D Top" /> |

<details>
<summary>展开查看 2D PCB 版图与 3D 背面渲染（双面 6mm 宽铜条与通道/极性丝印）</summary>

| 2D PCB 版图 | 3D 背面渲染 |
| :---: | :---: |
| <img src="./docs/images/hall-4ch-pcb.png" width="430" alt="Hall 2D PCB" /> | <img src="./docs/images/hall-4ch-3d-bottom.jpg" width="430" alt="Hall 3D Bottom" /> |

</details>

---

### 03 · 功率输出扩展板 — `12路继电器扩展板`

> `210 × 76 mm` · `1×12 工业长条形` · `G2R-1 24VDC (10A / 250VAC)` · `14.25 mm 无铜隔离带` · `全 45° 走线` · `DRC 0/0`

| 3D 正面渲染 | 2D PCB 版图 |
| :---: | :---: |
| <img src="./docs/images/relay-12ch-3d-top.png" width="430" alt="Relay 3D Top" /> | <img src="./docs/images/relay-12ch-pcb.png" width="430" alt="Relay 2D PCB" /> |

<details>
<summary>展开查看 12 路继电器原理图</summary>
<div align="center">
  <img src="./docs/images/relay-12ch-sch.png" width="760" alt="Relay 12ch Schematic" />
</div>
</details>

---

### 04 · 配套通信工具板 — `隔离 RS485 转 USB`

> `已打样焊接实测` · `9600 / 115200 / 460800 bps 双向 100% 通过` · `Modbus RTU 8B 帧 100/100 零丢包`

<div align="center">
  <img src="./docs/images/usb-rs485-3d.jpg" width="560" alt="USB-RS485 3D Render" />
</div>

---

## 核心工程指标

| 维度 | 关键设计与实测指标 |
| :--- | :--- |
| **电源与防护** | 主控板 `24 V` 单口输入（`12 A` 保险 + `P-MOS` 防反接 + `SMBJ33A` TVS）→ `WRB2405S-3WR2` 隔离转 `5 V`；`TPS2113A` 双选 `5V / USB_5V` → `AMS1117-3.3` |
| **强弱电隔离** | 主控板 `24GND / GND` 隔离沟 `≥ 2.4 mm`；霍尔采样板 `17.8 mm` 无铜隔离带 + `4800 Vrms` 芯片隔离；继电器板 `14.25 mm` 无铜隔离带 + `5000 VAC` 线圈触点隔离 |
| **大电流与安全** | 霍尔板 `100 V / 30 A` 一次侧采用 `65 A` 端子 + 顶底双面 `6.0 mm` 实心宽铜，**全绿油不开阻焊窗**防调试误触；继电器触点双层 `1.8 / 1.6 mm` 宽线并联 |
| **信号完整性** | RS485（`MAX3485ESA` + `SM712` + `120 Ω` 跳线）差分等长差 `0.01 mil`；USB（`CH340K`）差分等长差 `0.03 mil`；8 MHz 晶振顶底层严格挖空避让 |
| **DFM 与标准化** | 全板 45° 钝角倒角走线、全泪滴、过孔盖油、正反面通道/极性丝印、四角 `R = 3 mm` 圆角 + `M3` 非金属化安装孔；全套统一 `3.81 mm` 端子与 `0805` 基础料号 |

---

## 验证与交付状态

| 验证项 | 对象 | 状态 | 依据 |
| :--- | :--- | :---: | :--- |
| **物理/电气/网表严格 DRC** | 主控板、4 路霍尔板、12 路继电器板 | `✅ 0 Error / 0 Warning` | `eda.pcb_Drc.check(true, true, false) === true` |
| **封装实物校核与 BOM 归档** | 全套 4 块板卡 | `✅ 已核对完成` | 实物核对 `G2R-1` 底座焊盘、统一 `3.81 mm` 端子与 `0805` 料号体系 |
| **实物焊接与多波特率对测** | `隔离 RS485 转 USB`（双板） | `✅ 100% 通过` | `9600 / 115200 / 460800 bps` 双向收发 + 30 轮指示灯实测 |
| **单片机 Modbus RTU 联调** | `隔离 RS485 转 USB` ↔ `STC12` 从板 | `✅ 100 / 100 零丢包` | 排查修正三线端子线序差异后完成 8 字节 Modbus 帧往返验证 |
| **第三方检测报告硬件复核** | `隔离 RS485 转 USB` | `✅ 已完成复核` | [硬件复核意见](./docs/USB转RS485通信检测报告-硬件复核意见_2026-12-02.md) |
| **主控板 USB/SWD 程序烧录** | `STM32F103CBT6-RS485控制板` | `✅ 已实测通过` | 软件侧已完成板载程序下载与启动运行验证，流程见 [固件烧录指南](./firmware/README.md#5-固件烧录与调试流程usb-uart-isp--swd) |

---

## 仓库目录与快速入口

```text
.
├── docs/
│   ├── images/                                           # 4 块板 3D 渲染与 2D 版图/原理图
│   ├── specifications/
│   │   └── RS485控制板-STM32F103CBT6定版验收-20261130.md  # 主控板定版验收与完整 STM32 引脚极性表
│   └── USB转RS485通信检测报告-硬件复核意见_2026-12-02.md
├── hardware/
│   └── eda/
│       ├── rs485-io-board/                               # 主控板 .eprj2 工程、BOM 与硬件说明
│       ├── hall-4ch-board/                               # 4路霍尔板 .eprj3 工程、BOM 与 ADC 换算公式
│       ├── relay-12ch-board/                             # 12路继电器板 .eprj3 工程与 BOM
│       └── usb-rs485-converter/                          # USB-485 .eprj2 工程与联调记录
├── firmware/                                             # STM32 固件目录与提交规范（见 firmware/README.md）
├── tests/                                                # 测试计划与报告
├── CONTRIBUTING.md
├── LICENSE                                               # MIT License
└── README.md
```

---

## 开源协议与安全提示

- 本仓库全部 4 块板的 嘉立创EDA 专业版原生工程（`.eprj2` / `.eprj3`）与文档均基于 **[MIT License](./LICENSE)** 开源。
- 涉及 `24 V / 100 V DC` 及 `250 VAC` 强电回路，复刻或调试前请务必自行完成绝缘耐压检查与电气安全评估。
