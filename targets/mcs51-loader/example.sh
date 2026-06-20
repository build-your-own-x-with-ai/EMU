#!/bin/bash
# 8051 示例编译脚本
# 演示如何创建、编译和运行 8051 程序

set -e  # 遇到错误就退出

echo "=== 8051 完整示例 ==="
echo

# 检查是否有 SDCC
if ! command -v sdcc &> /dev/null; then
    echo "警告: 未安装 SDCC 编译器"
    echo "在 macOS 上安装: brew install sdcc"
    echo "在 Ubuntu 上安装: sudo apt-get install sdcc"
    echo
    echo "继续使用预编译的示例..."
    USE_PREBUILT=1
fi

# 创建示例 C 程序
cat > hello_8051.c << 'EOF'
/*
 * 简单的 8051 Hello World 程序
 * 使用 SDCC 编译
 */

// UART 输出地址
#define UART_OUT (*(volatile unsigned char *)0x9000)

void putchar(char c) {
    UART_OUT = c;
}

void print_string(const char *str) {
    while (*str) {
        putchar(*str++);
    }
}

void main(void) {
    print_string("Hello from 8051!\n");
    print_string("CPU: MCS-51\n");
    print_string("Opcodes: 202\n");
    print_string("Status: Working!\n");

    // 简单的计数循环
    putchar('\n');
    putchar('C');
    putchar('o');
    putchar('u');
    putchar('n');
    putchar('t');
    putchar(':');
    putchar(' ');

    for (unsigned char i = '1'; i <= '5'; i++) {
        putchar(i);
        putchar(' ');
    }

    putchar('\n');
    putchar('\n');
    print_string("Demo complete!\n");

    // 无限循环
    while(1);
}
EOF

echo "✓ 创建了示例程序: hello_8051.c"

# 如果有 SDCC，就编译
if [ -z "$USE_PREBUILT" ]; then
    echo "正在编译..."
    sdcc -mmcs51 --code-loc 0x8000 --xram-loc 0x9100 hello_8051.c
    echo "✓ 编译完成: hello_8051.ihx"
    echo

    # 运行程序
    if [ -f "hello_8051.ihx" ]; then
        echo "=== 运行程序 ==="
        ../../build/targets/mcs51-loader/mcs51_loader hello_8051.ihx
    fi
else
    # 创建预编译的 HEX 文件（手工汇编）
    cat > hello_8051.hex << 'EOF'
:100000000280009000007448F07465F0746CF0746C
:10001000F0746FF02074F0746FF07220386635742C
:1000200030F07434F07430F074313A740220F074F9
:100030004DF07443F07453F0742DF07435F07431F4
:100400003AF07420F0743234F0746FF07470F0741D
:1000500063F0746FF0746465F07473F0743AF074BA
:1000600020F07432F07430F07432F0740AF0740AD8
:10007000F07443F0746FF0756EF07470F0746CF05D
:1000800065F07474F074656F0746F0740AF080FE3F
:00000001FF
EOF

    echo "使用预编译的示例 HEX 文件"
    echo
    echo "=== 运行程序 ==="
    ../../build/targets/mcs51-loader/mcs51_loader hello_8051.hex
fi

echo
echo "=== 完成 ==="
echo
echo "生成的文件:"
ls -lh hello_8051.* 2>/dev/null || true
echo
echo "提示:"
echo "  - 查看源码: cat hello_8051.c"
echo "  - 重新运行: ../../build/targets/mcs51-loader/mcs51_loader hello_8051.hex"
if [ -z "$USE_PREBUILT" ]; then
    echo "  - 查看汇编: cat hello_8051.asm"
fi
