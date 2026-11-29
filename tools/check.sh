#!/bin/sh
# 宿主机检查脚本（git bash / Linux + gcc）：语法检查 + 记录协议单元测试
set -e
cd "$(dirname "$0")/.."

echo "== 1/2 语法检查（-Wall -Wextra，HAL 桩） =="
gcc -fsyntax-only -Wall -Wextra \
    -I tools/syntax_check -I BSP -I usart -I app \
    Core/Src/main.c BSP/*.c usart/*.c app/*.c
echo "语法检查通过"

echo "== 2/2 记录协议单元测试（RAM 模拟 W25Q64） =="
gcc -Wall -Wextra -I tools/syntax_check -I BSP \
    BSP/bsp_flash_record.c tools/test/fake_w25q64.c \
    tools/test/fake_rtc.c tools/test/test_record.c \
    -o /tmp/alarm_test_record
/tmp/alarm_test_record
echo "全部检查通过"
