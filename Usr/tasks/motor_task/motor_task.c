//
// Created by 星燕雪球 on 2026/11/28.
//

#include "motor_task.h"
#include "main.h"
#include "dji_motor.h"
#include "can.h"
#include "PID.h"
#include "rm_config.h"
#include "time_base.h"


uint32_t task_count_motor = 0;

/* LinkScope调试观察转速 */
volatile int16_t  dbg_speed_rpm = 0;

/* 电机转速设定值,单位:度/秒(转子),可外部修改
 * 目标:输出轴 60 rpm,总减速比 268/17
 * 转子转速 = 60 × 268/17 ≈ 945.9 rpm = 5675.3 °/s
 * (1 rpm = 6 °/s) */
float motor_speed_ref = -(60.0f * 268.0f / 17.0f * 6.0f);


/* 电机控制器实例表:通过数组下标预留实例位点,每个控制器存放一组双环 PID */
motor_controller_t motor_controller[MOTOR_NUM] = {0};

/* 电机控制回调:返回对应电机实例本周期写入的电流给定 */
static int16_t motor_control_callback(dji_motor_object_t *motor);

/* 电机配置表:通过数组下标预留实例位点,具体内容由 rm_config.h 中的宏填写 */
static dji_motor_object_t motor_config_table[MOTOR_NUM] =
{
    [0] =
    {
        .can = MOTOR0_CAN,
        .motor_type = MOTOR0_TYPE,
        .rx_id = MOTOR0_RX_ID,
        .controller = &motor_controller[0],
        .control = MOTOR0_CONTROL,
    },
};

/* 电机实例指针表 */
static dji_motor_object_t *motor_obj_table[MOTOR_NUM] = {NULL};

/**
 * @brief 注册一组双环 PID(一次性调用)
 * @param controller 存放双环 PID 的电机控制器
 */
static void motor_pid_init(motor_controller_t *controller)
{
    pid_config_t angle_config =
    {
        .Kp = PID_ANGLE_KP,
        .Ki = PID_ANGLE_KI,
        .Kd = PID_ANGLE_KD,
        .MaxOut = PID_ANGLE_MAX_OUT,
        .DeadBand = PID_ANGLE_DEAD_BAND,
        .Improve = PID_IMPROVE_NONE,
        .IntegralLimit = PID_ANGLE_INTEGRAL_LIMIT,
        .CoefA = 0.0f,
        .CoefB = 0.0f,
        .Output_LPF_RC = 0.0f,
        .Derivative_LPF_RC = 0.0f,
    };

    pid_config_t speed_config =
    {
        .Kp = PID_SPEED_KP,
        .Ki = PID_SPEED_KI,
        .Kd = PID_SPEED_KD,
        .MaxOut = PID_SPEED_MAX_OUT,
        .DeadBand = PID_SPEED_DEAD_BAND,
        .Improve = PID_Integral_Limit, // 启用积分限幅
        .IntegralLimit = PID_SPEED_INTEGRAL_LIMIT,
        .CoefA = 0.0f,
        .CoefB = 0.0f,
        .Output_LPF_RC = 0.0f,
        .Derivative_LPF_RC = 0.0f,
    };

    controller->pid_angle = pid_register(&angle_config);
    controller->pid_speed = pid_register(&speed_config);

    if (controller->pid_angle == NULL || controller->pid_speed == NULL)
    {
        Error_Handler();
    }
}

/* 电调测试报文数据,可在外部修改后由 motor_SendTastFrame 发送 */
uint8_t test_data[8] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
/**
 * @brief 发送一帧电调测试报文(TX FIFO 有空位时)
 * @note  报文: ID = 0x200(適配m3508電機), DATA = test_data
 */
void motor_SendTastFrame(void)
{
    if (HAL_CAN_GetTxMailboxesFreeLevel(&hcan1) > 0U)
    {
        CAN_SendStdMsg(&hcan1, 0x200U, test_data);
    }
}

/**
 * @brief 注册双环 PID 与电机实例(一次性调用)
 * @note  数量与各实例配置由 rm_config.h 中的宏决定
 */
void Motor_Init(void)
{
    uint8_t i;

    /* 逐个注册电机控制器(每个控制器一组双环 PID) */
    for (i = 0; i < MOTOR_NUM; i++)
    {
        motor_pid_init(&motor_controller[i]);
    }

    /* 注册电机实例 */
    for (i = 0; i < MOTOR_NUM; i++)
    {
        motor_obj_table[i] = dji_motor_register(&motor_config_table[i]);
        if (motor_obj_table[i] == NULL)
        {
            Error_Handler();
        }
    }
}

/**
 * @brief 电机控制回调:返回对应电机实例本周期写入的电流给定
 * @param motor dji_motor_control() 传入的电机实例
 * @note  由 dji_motor_control() 调用,负责把输出值打包进 CAN 报文
 */
static int16_t motor_control_callback(dji_motor_object_t *motor)
{
    return motor->set_current;
}

/**
 * @brief 电机控制任务:250Hz(4ms)周期执行
 * @note  位置环 ref 由转速设定按任务周期积分得到(位置增量式),实现速控;
 *        速度环输出电流给定,交由 dji_motor_control() 发送
 */
void motor_task(void)
{
    static uint32_t last_tick = 0;
    static uint8_t initialized = 0;
    static float position_ref[MOTOR_NUM] = {0};
    dji_motor_measure_t measure;
    motor_controller_t *controller;
    uint32_t now;
    uint32_t primask;
    float dt;
    float speed_ref;
    float current;
    uint8_t i;

    now = time_base_tick;

    /* 首次调用只记录基准时刻 */
    if (!initialized)
    {
        last_tick = now;
        initialized = 1;
        return;
    }

    /* 未到 4ms,直接返回 */
    if ((uint32_t)(now - last_tick) < MOTOR_TASK_PERIOD_MS)
    {
        return;
    }

    dt = (float)(now - last_tick) / 1000.0f;
    last_tick = now;

    for (i = 0; i < MOTOR_NUM; i++)
    {
        /* 快照本周期反馈:关中断复制,避免 CAN 接收中断在计算期间更新 measure */
        primask = __get_PRIMASK();
        __disable_irq();
        measure = motor_obj_table[i]->measure;
        __set_PRIMASK(primask);

        /* 位置给定:转速设定按任务周期积分(位置增量式) */
        position_ref[i] += motor_speed_ref * dt;

        controller = (motor_controller_t *)motor_obj_table[i]->controller;

        /* 外环:角度环,输出速度给定 */
        speed_ref = pid_calculate(controller->pid_angle, measure.total_angle, position_ref[i]);
        /* 内环:速度环,输出电流给定 */
        current = pid_calculate(controller->pid_speed, measure.speed_aps, speed_ref);

        // 傳遞參數
        motor_obj_table[i]->set_current = (int16_t)current;
    }

    /* 打包并发送电流控制报文 */
    dji_motor_control();
    // motor_SendTastFrame();
    task_count_motor++;
}

/* 把电机 0 的转速镜像到 dbg_speed_rpm，供 LinkScope 观察 */
void motor_debug_refresh(void)
{
    uint32_t primask;

    if (MOTOR_NUM == 0 || motor_obj_table[0] == NULL) return;

    primask = __get_PRIMASK();
    __disable_irq();

    dbg_speed_rpm = motor_obj_table[0]->measure.speed_rpm;

    __set_PRIMASK(primask);
}