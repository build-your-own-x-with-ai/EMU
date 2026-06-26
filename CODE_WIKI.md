# EMU 多架构 CPU 模拟器 - 代码维基

> 本文档详细描述了 EMU 项目的架构、模块职责、关键函数和数据结构。

---

## 目录

1. [项目概述](#项目概述)
2. [目录结构](#目录结构)
3. [核心框架 (emu/)](#核心框架-emu)
4. [CPU 实现](#cpu-实现)
5. [NES 模拟器](#nes-模拟器)
6. [设备模块](#设备模块)
7. [构建系统](#构建系统)
8. [运行方式](#运行方式)

---

## 项目概述

EMU 是一个**模块化、可扩展的 CPU 模拟器框架**，采用分层架构设计：

```
┌─────────────────────────────────────────────────────────────┐
│                      Targets (应用程序入口)                    │
│  nes-sdl │ nes-demo │ mcs51-demo │ freertos-riscv │ ...     │
├─────────────────────────────────────────────────────────────┤
│                    NES 模拟器层                               │
│     bus.c │ ppu.c │ cartridge.c │ joypad.c │ render.c       │
├─────────────────────────────────────────────────────────────┤
│                    CPU 抽象层                                 │
│              mos6502.c │ riscv32i.c │ mcs51.c                │
├─────────────────────────────────────────────────────────────┤
│                    核心框架层                                 │
│        machine.c │ cpu.c │ device.c │ memory.c              │
├─────────────────────────────────────────────────────────────┤
│                      硬件层                                  │
│                 内存 │ 设备寄存器 │ 中断                       │
└─────────────────────────────────────────────────────────────┘
```

---

## 目录结构

```
EMU/
├── include/                    # 头文件 (公共 API)
│   ├── emu/                    # 核心框架头文件
│   │   ├── cpu.h              # CPU 抽象接口
│   │   ├── device.h           # 设备抽象接口
│   │   ├── machine.h          # 机器抽象接口
│   │   ├── memory.h           # 内存总线接口
│   │   └── interrupt.h        # 中断控制器接口
│   ├── cpu/                    # CPU 架构头文件
│   │   └── mos6502.h          # MOS 6502 定义
│   ├── nes/                    # NES 模拟器头文件
│   │   ├── bus.h              # NES 总线
│   │   ├── ppu.h              # PPU (图像处理单元)
│   │   ├── cartridge.h        # 卡带加载器
│   │   ├── joypad.h           # 手柄
│   │   ├── frame.h            # 帧缓冲
│   │   └── render.h           # 渲染器
│   └── devices/                # 外设头文件
│       ├── uart.h
│       └── timer.h
├── src/                       # 源代码
│   ├── core/                  # 核心框架实现
│   │   ├── cpu.c
│   │   ├── device.c
│   │   ├── machine.c
│   │   ├── memory.c
│   │   ├── interrupt.c
│   │   └── gdb_server.c
│   ├── cpu/                    # CPU 实现
│   │   ├── mos6502/
│   │   │   └── mos6502.c      # 完整 MOS 6502 指令集
│   │   ├── riscv/
│   │   │   └── riscv32i.c     # RISC-V RV32I 实现
│   │   └── mcs51/
│   │       └── mcs51.c        # MCS-51/8051 实现
│   ├── devices/                # 外设实现
│   │   ├── uart.c
│   │   └── timer.c
│   └── nes/                    # NES 模拟器实现
│       ├── bus.c              # NES 总线
│       ├── ppu.c              # PPU 实现
│       ├── cartridge.c         # iNES 格式解析
│       ├── joypad.c           # 手柄
│       ├── frame.c             # 帧缓冲
│       ├── render.c            # 渲染器
│       ├── palette.c           # 调色板
│       └── memory_bus.c        # NES 内存映射
├── targets/                    # 应用程序入口
│   ├── nes-sdl/               # NES SDL 图形版
│   ├── nes-demo/               # NES 命令行版
│   ├── mos6502-demo/           # MOS 6502 演示
│   ├── mcs51-demo/             # MCS-51 演示
│   ├── mcs51-loader/          # MCS-51 程序加载器
│   ├── freertos-riscv/        # RISC-V 演示
│   └── gdb-demo/              # GDB 调试演示
├── tests/                      # 单元测试
└── CMakeLists.txt             # 构建配置
```

---

## 核心框架 (emu/)

核心框架提供了 CPU、内存、设备、机器的抽象接口，是整个模拟器的基石。

### 1. 设备抽象 (device.h)

```c
// 设备结构体
typedef struct emu_device {
    const char *name;                    // 设备名称

    // MMIO 读写回调
    uint32_t (*read)(struct emu_device *dev, uint64_t offset, int size);
    void (*write)(struct emu_device *dev, uint64_t offset, uint32_t value, int size);

    // Tick 回调 (周期性更新)
    void (*tick)(struct emu_device *dev, uint32_t cycles);

    // 设备私有状态
    void *priv;
} emu_device_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `emu_device_create(name)` | 创建设备 |
| `emu_device_destroy(dev)` | 销毁设备 |

**设备生命周期**:
```
emu_device_create()
    ↓
设备被添加到 machine
    ↓
emu_device_destroy()
```

### 2. CPU 抽象 (cpu.h)

```c
// CPU 操作接口
typedef struct {
    const char *name;                    // CPU 名称

    // 生命周期
    emu_cpu_t* (*create)(void);
    void (*destroy)(emu_cpu_t *cpu);
    void (*reset)(emu_cpu_t *cpu);

    // 执行
    uint32_t (*step)(emu_cpu_t *cpu);   // 执行一条指令，返回周期数

    // 状态访问
    uint64_t (*get_pc)(emu_cpu_t *cpu);
    void (*set_pc)(emu_cpu_t *cpu, uint64_t pc);
    uint64_t (*get_reg)(emu_cpu_t *cpu, int reg_id);
    void (*set_reg)(emu_cpu_t *cpu, int reg_id, uint64_t value);

    // 中断处理
    void (*deliver_interrupt)(emu_cpu_t *cpu, int irq);

    // 调试
    void (*dump_state)(emu_cpu_t *cpu);
} emu_cpu_ops_t;

// CPU 实例
struct emu_cpu {
    const emu_cpu_ops_t *ops;           // 操作函数表
    emu_memory_bus_t *bus;              // 内存总线
    void *arch_data;                   // 架构私有数据
};
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `emu_cpu_register(ops)` | 注册 CPU 类型 |
| `emu_cpu_find(name)` | 查找 CPU 类型 |
| `emu_cpu_create(name)` | 创建 CPU 实例 |
| `emu_cpu_destroy(cpu)` | 销毁 CPU |

### 3. 内存总线 (memory.h)

```c
// 内存区域
typedef struct {
    uint64_t base;                     // 基地址
    uint64_t size;                     // 大小
    uint8_t *data;                     // 数据指针
    bool writable;                     // 是否可写
    emu_device_t *device;              // 关联设备 (MMIO)
} emu_memory_region_t;

// 内存总线
typedef struct emu_memory_bus {
    emu_memory_region_t *regions;      // 区域数组
    size_t num_regions;                // 区域数量
    size_t capacity;                   // 容量
    emu_memory_region_t *last_region;  // 缓存优化
} emu_memory_bus_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `emu_memory_bus_create()` | 创建内存总线 |
| `emu_memory_bus_destroy(bus)` | 销毁内存总线 |
| `emu_memory_bus_add_region(bus, base, size, data, writable, device)` | 添加内存区域 |
| `emu_mem_read8/16/32(bus, addr)` | 读取内存 |
| `emu_mem_write8/16/32(bus, addr, val)` | 写入内存 |

**内存访问流程**:
```
emu_mem_read8(bus, 0xFFFC)
    ↓
遍历 regions，找到包含该地址的区域
    ↓
如果是 RAM: 直接读取 data[addr - base]
如果是 MMIO: 调用 device->read()
    ↓
返回数据
```

### 4. 机器抽象 (machine.h)

```c
// 模拟机器
typedef struct {
    emu_cpu_t *cpu;                   // CPU 实例
    emu_memory_bus_t *bus;            // 内存总线
    emu_interrupt_controller_t *pic;  // 中断控制器

    // 设备注册表
    emu_device_t **devices;
    size_t num_devices;
    size_t device_capacity;

    // 执行状态
    uint64_t total_cycles;            // 总周期数
    bool running;                     // 运行标志
} emu_machine_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `emu_machine_create(cpu_type)` | 创建机器 (指定 CPU 类型) |
| `emu_machine_destroy(machine)` | 销毁机器 |
| `emu_machine_reset(machine)` | 重置机器 |
| `emu_machine_add_device(machine, device)` | 添加设备 |
| `emu_machine_run(machine, cycles)` | 运行指定周期 |
| `emu_machine_halt(machine)` | 停止运行 |

---

## CPU 实现

### MOS 6502 (src/cpu/mos6502/mos6502.c)

MOS 6502 是 NES 使用的 8 位处理器。

#### 寄存器

```c
typedef struct {
    uint8_t a;                        // 累加器
    uint8_t x;                        // 索引寄存器 X
    uint8_t y;                        // 索引寄存器 Y
    uint8_t sp;                       // 栈指针 (0x0100-0x01FF)
    uint16_t pc;                      // 程序计数器
    uint8_t p;                        // 状态寄存器
    uint64_t cycles;                   // 周期计数器
} mos6502_cpu_t;
```

#### 状态标志

| 标志 | 位 | 说明 |
|------|-----|------|
| C | 0 | 进位标志 |
| Z | 1 | 零标志 |
| I | 2 | 中断禁用 |
| D | 3 | 十进制模式 (NES 不支持) |
| B | 4 | Break 命令 |
| U | 5 | 未使用 (总是 1) |
| V | 6 | 溢出标志 |
| N | 7 | 负数标志 |

#### 中断向量

| 向量 | 地址 | 说明 |
|------|------|------|
| NMI | 0xFFFA | 不可屏蔽中断 |
| RESET | 0xFFFC | 复位向量 |
| IRQ | 0xFFFE | 中断请求 |

#### 寻址模式

```c
typedef enum {
    ADDR_IMPLIED,           // 隐含寻址
    ADDR_ACCUMULATOR,       // 累加器寻址
    ADDR_IMMEDIATE,         // 立即寻址 #$nn
    ADDR_ZERO_PAGE,         // 零页寻址 $nn
    ADDR_ZERO_PAGE_X,       // 零页 X 变址 $nn,X
    ADDR_ZERO_PAGE_Y,       // 零页 Y 变址 $nn,Y
    ADDR_RELATIVE,          // 相对寻址 (分支指令)
    ADDR_ABSOLUTE,          // 绝对寻址 $nnnn
    ADDR_ABSOLUTE_X,        // 绝对 X 变址 $nnnn,X
    ADDR_ABSOLUTE_Y,        // 绝对 Y 变址 $nnnn,Y
    ADDR_INDIRECT,          // 间接寻址 (JMP 专用)
    ADDR_INDEXED_INDIRECT,  // 间接变址 ($nn,X)
    ADDR_INDIRECT_INDEXED,  // 变址间接 ($nn),Y
} addressing_mode_t;
```

#### 指令周期数

指令周期 = 基本周期 + 页面跨越 penalty + 分支 penalty

| 指令类型 | 基本周期 |
|----------|----------|
| 简单指令 (ADC, SBC, CMP 等) | 2-3 |
| 内存访问 (LDA, STA 等) | 3-5 |
| 分支指令 | 2-3 (+1 如果跨页) |
| 跳转/调用 | 3-5 |

---

## NES 模拟器

### 架构概览

```
┌─────────────────────────────────────────────────────────────┐
│                      NES Machine                            │
├─────────────────────────────────────────────────────────────┤
│  CPU RAM (2KB)  │  PPU Registers  │  APU/I/O  │  PRG ROM  │
│  0x0000-0x1FFF  │  0x2000-0x3FFF │  0x4000-  │  0x8000+  │
│  (mirrored)     │  (mirrored)     │  0x401F   │           │
├─────────────────────────────────────────────────────────────┤
│                              │                              │
│    ┌─────────────────────────┴─────────────────────────┐    │
│    │                    NES Bus (bus.c)                │    │
│    │  - CPU 内存访问路由                               │    │
│    │  - PPU tick (每 CPU 周期 × 3)                    │    │
│    │  - NMI 中断检测                                   │    │
│    └──────────────────────────────────────────────────┘    │
│                              │                              │
│              ┌───────────────┴───────────────┐              │
│              │                               │              │
│    ┌────────▼────────┐          ┌──────────▼─────────┐    │
│    │  MOS 6502 CPU   │          │   PPU (ppu.c)     │    │
│    │                 │          │                    │    │
│    │  - 执行指令      │◄────────►│  - 图形渲染        │    │
│    │  - 中断处理      │          │  - 精灵/OAM        │    │
│    │                 │          │  - 扫描线时序       │    │
│    └────────┬────────┘          └──────────┬─────────┘    │
│             │                               │              │
│             │                    ┌──────────▼─────────┐    │
│             │                    │  Renderer          │    │
│             │                    │  (render.c)        │    │
│             │                    │                    │    │
│             │                    │  - Nametable 渲染   │    │
│             │                    │  - Sprite 渲染      │    │
│             │                    │  - Palette 查表     │    │
│             │                    └────────────────────┘    │
│             │                               │              │
│    ┌────────▼───────────────────────────────▼─────────┐    │
│    │              Cartridge (cartridge.c)            │    │
│    │  - iNES 格式解析                                 │    │
│    │  - PRG ROM / CHR ROM 加载                        │    │
│    │  - Mapper 支持 (当前: NROM/Mapper 0)             │    │
│    └──────────────────────────────────────────────────┘    │
└─────────────────────────────────────────────────────────────┘
```

### 1. NES 总线 (include/nes/bus.h)

```c
typedef struct {
    emu_machine_t *machine;            // 基础机器
    nes_cartridge_t *cartridge;       // 游戏卡带
    emu_device_t *ppu;               // PPU 设备
    emu_device_t *joypad1;            // 手柄 1
    uint8_t cpu_ram[2048];            // 2KB CPU RAM
} nes_machine_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `nes_machine_create()` | 创建 NES 机器 |
| `nes_machine_destroy(nes)` | 销毁 NES 机器 |
| `nes_machine_load_cartridge(nes, path)` | 加载 ROM 文件 |
| `nes_machine_reset(nes)` | 重置 NES |
| `nes_machine_run(nes, cycles)` | 运行指定周期 |
| `nes_machine_check_nmi(nes)` | 检查并处理 NMI |

**CPU 内存布局**:

| 地址范围 | 大小 | 说明 |
|----------|------|------|
| 0x0000-0x1FFF | 8KB | CPU RAM (镜像 4 次) |
| 0x2000-0x3FFF | 8KB | PPU 寄存器 (镜像) |
| 0x4000-0x401F | 32B | APU/I/O 寄存器 |
| 0x4020-0x5FFF | 8KB | 扩展区 |
| 0x6000-0x7FFF | 8KB | SRAM |
| 0x8000-0xFFFF | 32KB | PRG ROM |

### 2. PPU (include/nes/ppu.h)

PPU (Picture Processing Unit) 负责 NES 图形渲染。

#### PPU 寄存器

| 地址 | 寄存器 | 说明 |
|------|--------|------|
| 0x2000 | PPUCTRL | 控制寄存器 (NMI、精灵/背景模式等) |
| 0x2001 | PPUMASK | 遮罩寄存器 (显示控制) |
| 0x2002 | PPUSTATUS | 状态寄存器 (VBlank、Sprite 0 Hit) |
| 0x2003 | OAMADDR | OAM 地址 |
| 0x2004 | OAMDATA | OAM 数据 |
| 0x2005 | PPUSCROLL | 滚动寄存器 |
| 0x2006 | PPUADDR | VRAM 地址 |
| 0x2007 | PPUDATA | VRAM 数据 |

#### PPU 状态

```c
typedef struct {
    // CHR ROM 和镜像
    uint8_t *chr_rom;
    size_t chr_rom_size;
    nes_mirroring_t mirroring;

    // 寄存器
    nes_ppu_ctrl_t ctrl;
    nes_ppu_mask_t mask;
    nes_ppu_status_t status;
    nes_ppu_addr_t addr;
    nes_ppu_scroll_t scroll;

    // 内存
    uint8_t vram[2048];               // VRAM (nametables)
    uint8_t oam_data[256];            // OAM (精灵属性)
    uint8_t palette_table[32];        // 调色板 RAM

    // 状态
    uint8_t oam_addr;
    uint8_t internal_data_buf;
    uint16_t scanline;                // 当前扫描线 (0-261)
    size_t cycles;                     // 扫描线内周期
    bool nmi_interrupt;               // NMI 待处理
    bool frame_ready;                 // 帧就绪标志

    // 帧快照 (scanline 240 捕获)
    uint8_t frame_scroll_x;
    uint8_t frame_scroll_y;
    uint8_t frame_ctrl;
    uint8_t frame_oam[256];
} nes_ppu_state_t;
```

#### 扫描线时序

```
Scanline 0-239: 可见扫描线 (渲染)
    ↓
    PPU tick: 每周期递增
    Sprite 0 Hit: scanline == sprite0_y 时设置
    ↓
Scanline 240: 帧快照捕获
    ↓
Scanline 241: VBLANK 开始
    - 设置 VBLANK 标志
    - 如果 CTRL_NMI 置位，触发 NMI
    - 设置 frame_ready
    ↓
Scanline 242-260: VBLANK
    ↓
Scanline 261: 最后一条扫描线
    ↓
Scanline 0: 新帧开始
```

#### PPU Tick 频率

- CPU 频率: ~1.79 MHz (NTSC)
- PPU 频率: ~5.37 MHz (CPU × 3)
- 每条扫描线: 341 PPU 周期
- 每帧: 262 扫描线 × 341 周期 ≈ 89342 PPU 周期 ≈ 29780 CPU 周期

### 3. 卡带加载器 (include/nes/cartridge.h)

```c
// iNES ROM 结构
typedef struct {
    uint8_t *prg_rom;                // PRG ROM 数据
    size_t prg_rom_size;              // PRG ROM 大小
    uint8_t *chr_rom;                // CHR ROM 数据
    size_t chr_rom_size;              // CHR ROM 大小
    uint8_t mapper;                   // Mapper 编号
    nes_mirroring_t mirroring;        // 屏幕镜像模式
} nes_rom_t;

// 镜像模式
typedef enum {
    MIRRORING_VERTICAL,               // 垂直镜像
    MIRRORING_HORIZONTAL,             // 水平镜像
    MIRRORING_FOUR_SCREEN,            // 四屏
} nes_mirroring_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `nes_cartridge_create()` | 创建卡带 |
| `nes_cartridge_destroy(cart)` | 销毁卡带 |
| `nes_cartridge_load_file(cart, path)` | 从文件加载 iNES ROM |
| `nes_cartridge_load_data(cart, data, size)` | 从内存加载 |
| `nes_cartridge_read_prg(cart, addr)` | 读取 PRG ROM |
| `nes_cartridge_read_chr(cart, addr)` | 读取 CHR ROM |

**iNES 格式头 (16 字节)**:

| 偏移 | 大小 | 说明 |
|------|------|------|
| 0 | 3 | "NES" 魔术字节 |
| 3 | 1 | iNES 版本 (通常 0x00) |
| 4 | 1 | PRG ROM 大小 (16KB 单位) |
| 5 | 1 | CHR ROM 大小 (8KB 单位) |
| 6 | 1 | Mapper low 4 bits + 镜像 |
| 7 | 1 | Mapper high 4 bits |
| 8-15 | 8 | 保留 |

### 4. 手柄 (include/nes/joypad.h)

```c
typedef enum {
    JOYPAD_BUTTON_A      = 0x01,
    JOYPAD_BUTTON_B      = 0x02,
    JOYPAD_BUTTON_SELECT = 0x04,
    JOYPAD_BUTTON_START  = 0x08,
    JOYPAD_BUTTON_UP     = 0x10,
    JOYPAD_BUTTON_DOWN   = 0x20,
    JOYPAD_BUTTON_LEFT   = 0x40,
    JOYPAD_BUTTON_RIGHT  = 0x80,
} nes_joypad_button_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `nes_joypad_create()` | 创建手柄设备 |
| `nes_joypad_set_button(dev, button, pressed)` | 设置按钮状态 |

### 5. 帧缓冲 (include/nes/frame.h)

```c
#define NES_SCREEN_WIDTH  256
#define NES_SCREEN_HEIGHT 240

typedef struct {
    uint8_t data[NES_SCREEN_WIDTH * NES_SCREEN_HEIGHT * 3];  // RGB 格式
} nes_frame_t;
```

**核心函数**:
| 函数 | 说明 |
|------|------|
| `nes_frame_create()` | 创建帧缓冲 |
| `nes_frame_destroy(frame)` | 销毁帧缓冲 |
| `nes_frame_clear(frame)` | 清空为黑色 |
| `nes_frame_set_pixel(frame, x, y, r, g, b)` | 设置像素 |
| `nes_frame_get_data(frame)` | 获取像素数据指针 |

### 6. 渲染器 (include/nes/render.h)

渲染器将 PPU 状态渲染到帧缓冲。

```c
void nes_render_frame(const nes_ppu_state_t *ppu, nes_frame_t *frame);
```

**渲染流程**:

```
nes_render_frame()
    ↓
1. 清空帧缓冲
    ↓
2. 渲染 Nametable (背景)
    ├─ 获取 scroll_x, scroll_y (来自帧快照)
    ├─ 计算 viewport
    ├─ 渲染主 nametable
    └─ 如果 scroll_x > 0，渲染第二个 nametable
    ↓
3. 渲染 Sprites (精灵)
    ├─ 使用 frame_oam 快照
    ├─ 反向遍历 OAM (优先级)
    └─ 绘制到帧缓冲
    ↓
4. 完成
```

**帧快照机制**:

为了避免渲染时 PPU 状态变化导致的闪烁，在 scanline 240 (可见帧最后一条扫描线) 时捕获：

- `frame_scroll_x` / `frame_scroll_y`: 滚动值
- `frame_ctrl`: 控制寄存器 (影响 nametable/pattern table 选择)
- `frame_oam`: 精灵数据

### 7. 调色板 (include/nes/palette.h)

NES 使用 64 色固定调色板：

```c
// 获取 NES 调色板颜色
void nes_palette_get_color(uint8_t index, uint8_t *r, uint8_t *g, uint8_t *b);
```

---

## 设备模块

### UART (devices/uart.h)

```c
typedef struct {
    // 寄存器偏移
    #define UART_DATA_REG    0x00
    #define UART_STATUS_REG  0x04
    #define UART_CTRL_REG    0x08
    #define UART_DIVISOR_REG 0x0C
} uart_regs_t;

// 状态位
#define UART_STATUS_TX_READY   (1 << 0)
#define UART_STATUS_TX_EMPTY    (1 << 1)
#define UART_STATUS_RX_READY    (1 << 2)
#define UART_STATUS_RX_FULL     (1 << 3)
```

### Timer (devices/timer.h)

```c
typedef struct {
    // 寄存器偏移
    #define TIMER_CTRL_REG    0x00
    #define TIMER_STATUS_REG  0x04
    #define TIMER_VALUE_REG   0x08
    #define TIMER_COMPARE_REG 0x0C
    #define TIMER_PRESCALER_REG 0x10
} timer_regs_t;
```

---

## 构建系统

### CMake 配置

**根目录 CMakeLists.txt**:
```cmake
cmake_minimum_required(VERSION 3.12)
project(emu C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -Werror")

enable_testing()
include_directories(include)

add_subdirectory(src)
add_subdirectory(tests)
add_subdirectory(targets/nes-sdl)
# ... 其他 targets
```

**src/CMakeLists.txt**:
```cmake
add_library(emu_core STATIC
    core/memory.c
    core/cpu.c
    core/device.c
    core/interrupt.c
    core/machine.c
    core/gdb_server.c
    cpu/riscv/riscv32i.c
    cpu/mcs51/mcs51.c
    cpu/mos6502/mos6502.c
    devices/uart.c
    devices/timer.c
    nes/cartridge.c
    nes/joypad.c
    nes/ppu.c
    nes/bus.c
    nes/palette.c
    nes/frame.c
    nes/render.c
    nes/memory_bus.c
)
```

**targets/nes-sdl/CMakeLists.txt**:
```cmake
find_package(SDL2)

if(SDL2_FOUND)
    add_executable(nes_sdl main.c)
    target_link_libraries(nes_sdl emu_core ${SDL2_LIBRARIES})
endif()
```

### 编译步骤

```bash
# 创建构建目录
mkdir build && cd build

# 配置 CMake
cmake ..

# 编译
make -j$(nproc)

# 运行测试
make test
```

---

## 运行方式

### NES SDL 版本 (图形)

```bash
./build/targets/nes-sdl/nes_sdl /path/to/game.nes
```

**控制**:
| 按键 | 功能 |
|------|------|
| 方向键 / WASD | D-Pad |
| Z / J | B 按钮 |
| X / K | A 按钮 |
| Enter | Start |
| Space | Select |
| ESC | 退出 |

### NES Demo 版本 (无图形)

```bash
./build/targets/nes-demo/nes_demo /path/to/game.nes
```

### MCS-51 Demo

```bash
./build/targets/mcs51-demo/mcs51_demo
```

### MOS 6502 Demo

```bash
./build/targets/mos6502-demo/mos6502_demo
```

### RISC-V Demo

```bash
./build/targets/freertos-riscv/riscv_demo
```

---

## 扩展指南

### 添加新的 CPU 架构

1. 在 `include/cpu/` 创建头文件 (如 `newcpu.h`)
2. 在 `src/cpu/` 创建实现目录和源文件
3. 实现 `emu_cpu_ops_t` 接口
4. 在 `src/CMakeLists.txt` 添加源文件
5. 调用 `emu_cpu_register()` 注册

### 添加新设备

1. 在 `include/devices/` 创建头文件
2. 在 `src/devices/` 实现设备逻辑
3. 实现 `emu_device_t` 接口
4. 通过 `emu_memory_bus_add_region()` 映射到地址空间

---

## 关键时序关系

### CPU-PPU 同步

```
CPU 执行一条指令 (假设 3 周期)
    ↓
nes_machine_run() 中:
    nes_ppu_tick_batch(ppu, cpu_cycles * 3)
    ↓
PPU 内部累加周期 (3 × 3 = 9 PPU 周期)
    ↓
如果 scanline 增加:
    - 检查 sprite 0 hit
    - 检查 VBLANK
    - 如果 VBLANK 开始，设置 frame_ready
    ↓
检查 NMI:
    nes_machine_check_nmi(nes)
    - 如果 PPU 触发 NMI，CPU 执行 NMI 中断
```

### 帧渲染时机

```
一帧开始 (scanline = 0)
    ↓
CPU 运行 ~29780 周期
    ↓
PPU 处理 262 条扫描线
    ↓
scanline = 240: 捕获帧快照
    ↓
scanline = 241: VBLANK 开始
    - frame_ready = true
    - 如果启用 NMI，CPU 响应中断
    ↓
渲染循环:
    - 检测到 frame_ready
    - 使用帧快照渲染
    - 清除 frame_ready
    ↓
一帧完成
```

---

**最后更新**: 2026-06-27
**版本**: 1.0.0
