/**
 * @file    time_base.c
 * @brief   全局毫秒级系统时基
 * @note    由 SysTick 中断维护（在 stm32f4xx_it.c 的 SysTick_Handler 里自增）
 */

#include "time_base.h"
#include "main.h"

/* 全局系统时基，由 SysTick 每 1ms 自增一次 */
volatile uint32_t time_base_tick = 0;

void time_base_init(void)
{
    /* 1ms 时基由 SysTick 中断维护，无需启动额外定时器 */
}
