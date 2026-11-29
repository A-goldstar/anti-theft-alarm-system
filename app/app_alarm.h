/* app_alarm.h -- 防盗报警状态机
 * STANDBY(布防/恢复) --触发--> WARN(5s 倒计时) --超时--> ALARM(蜂鸣+记录)
 *   WARN/ALARM 中密码正确 --> STANDBY；STANDBY 长按 KEY2 --> BROWSE(翻看记录)
 */
#ifndef __APP_ALARM_H
#define __APP_ALARM_H

void app_alarm_init(void);
void app_alarm_loop10ms(void);      /* 按键事件 + 触发检测 */
void app_alarm_loop200ms(void);     /* OLED 刷新 */
void app_alarm_loop1s(void);        /* 倒计时 / LED / 重新布防计时 */

#endif /* __APP_ALARM_H */
