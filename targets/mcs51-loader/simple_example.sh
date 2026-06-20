#!/bin/bash
# 简单的 8051 汇编示例

set -e

echo "=== 创建简单 8051 程序 ==="
echo

# 创建二进制程序（手工编写的机器码）
cat > test_program.asm << 'EOF'
; Simple 8051 test program
; Outputs "OK!" to UART at 0x9000

ORG 8000h

START:
    MOV DPTR, #9000h    ; 90 90 00 - Setup UART address

    ; Output 'O'
    MOV A, #4Fh         ; 74 4F
    MOVX @DPTR, A       ; F0

    ; Output 'K'
    MOV A, #4Bh         ; 74 4B
    MOVX @DPTR, A       ; F0

    ; Output '!'
    MOV A, #21h         ; 74 21
    MOVX @DPTR, A       ; F0

    ; Output newline
    MOV A, #0Ah         ; 74 0A
    MOVX @DPTR, A       ; F0

LOOP:
    SJMP LOOP          ; 80 FE - Infinite loop

END
EOF

echo "创建的汇编程序:"
cat test_program.asm
echo

# 创建对应的二进制文件
echo "创建二进制文件..."
echo -ne '\x90\x90\x00\x74\x4F\xF0\x74\x4B\xF0\x74\x21\xF0\x74\x0A\xF0\x80\xFE' > test_program.bin

echo "✓ 二进制文件创建完成"
echo

# 创建复位向量
echo -ne '\x02\x80\x00' > reset_vector.bin
cat reset_vector.bin test_program.bin > complete_program.bin

echo "文件大小:"
ls -l *.bin *.asm

echo
echo "=== 运行程序 ==="
../../build/targets/mcs51-loader/mcs51_loader complete_program.bin 0x0000

echo
echo "=== 完成 ==="
