//
// Created by 星燕雪球 on 2026/11/28.
//

#ifndef MAGAZINE_TEST_MOTOR_TASK_H
#define MAGAZINE_TEST_MOTOR_TASK_H

#include <stdint.h>
#include "PID.h"
#include "rm_config.h"

/* 电机控制器:存放一组双环 PID */
typedef struct
{
    pid_obj_t *pid_angle; // 外环:角度环
    pid_obj_t *pid_speed; // 内环:速度环
} motor_controller_t;

/* 电机控制器实例表:通过数组下标预留实例位点 */
extern motor_controller_t motor_controller[MOTOR_NUM];

/* 电调测试报文数据,可在外部修改 */
extern uint8_t test_data[8];

/* 电机转速设定值,单位:度/秒,可外部修改 */
extern float motor_speed_ref;

/**
 * @brief 电机控制任务,250Hz 周期执行,需在主循环中持续调用
 */
void motor_task(void);

/**
 * @brief 发送一帧电调测试报文(TX FIFO 有空位时)
 */
void motor_SendTastFrame(void);

/**
 * @brief 注册电机实例(一次性调用)
 */
void Motor_Init(void);

extern volatile int16_t  dbg_speed_rpm;

/**
 * @brief 电机调试数据更新
 */
void motor_debug_refresh(void);
#endif //MAGAZINE_TEST_MOTOR_TASK_H
