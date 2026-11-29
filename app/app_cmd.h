/* app_cmd.h -- 串口命令处理（调试/标定/记录导出） */
#ifndef __APP_CMD_H
#define __APP_CMD_H

void app_cmd_init(void);
void app_cmd_loop(void);        /* 主循环调用：行就绪时解析 + 连续打印模式 */

#endif /* __APP_CMD_H */
