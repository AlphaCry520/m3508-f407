/**
 ******************************************************************************
 * @file    time_base.h
 * @brief   全局毫秒级系统时基,由 TIM4 更新中断维护
 ******************************************************************************
 */

#ifndef TIME_BASE_H
#define TIME_BASE_H

#include <stdint.h>

/* 全局系统时基,单位:ms,由 TIM4 更新中断每 1ms 自增一次,供整个项目使用。
 * 32 位无符号计数约 49.7 天回绕一次,用无符号减法计算时间差可自动处理回绕。 */
extern volatile uint32_t time_base_tick;

/**
 * @brief 启动 1ms 系统时基(TIM4 需先经 MX_TIM4_Init 完成配置)
 */
void time_base_init(void);

/**
 * @brief 获取当前系统时基
 * @return uint32_t 系统上电以来的毫秒数
 */
static inline uint32_t time_base_get(void)
{
    return time_base_tick;
}

#endif /* TIME_BASE_H */
