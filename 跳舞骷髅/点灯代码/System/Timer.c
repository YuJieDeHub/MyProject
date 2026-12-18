#include "Timer.h"
#include "AD.h"
#include "SimpleFOC.h"

/* TIM1计数时钟为72MHz，7200个计数形成10kHz PWM控制周期。 */
#define TIMER_PWM_PERIOD_COUNTS       7200U

/* 在每个PWM周期50%位置触发ADC采样，避开开关边沿干扰。 */
#define TIMER_ADC_SAMPLE_COUNTS       (TIMER_PWM_PERIOD_COUNTS / 2U)

/* 10kHz采样累计1000次产生一次10Hz串口上报请求。 */
#define TIMER_CURRENT_REPORT_DIVIDER  1000U

/* 电流上报分频计数器，仅在TIM1比较中断中更新。 */
static volatile uint16_t g_current_report_counter = 0U;

/* 电流上报标志，由中断置位、主循环读取并清除。 */
static volatile uint8_t g_current_report_flag = 0U;

/* 将占空比限制在安全的0.0~1.0范围内。 */
static float Timer_ClampDutyRatio(float duty_ratio)
{
    /* 防止控制算法异常值造成比较寄存器越界。 */
    if (duty_ratio < 0.0f)
    {
        return 0.0f;
    }

    if (duty_ratio > 1.0f)
    {
        return 1.0f;
    }

    return duty_ratio;
}

/* 将0.0~1.0占空比换算为TIM1比较值。 */
static uint16_t Timer_DutyRatioToCompare(float duty_ratio)
{
    /* 限幅后的占空比用于生成合法的CCR数值。 */
    float limited_duty = Timer_ClampDutyRatio(duty_ratio);

    /* ARR取周期计数减一，因此100%对应ARR，避免CCR越过计数范围。 */
    return (uint16_t)(limited_duty * (float)(TIMER_PWM_PERIOD_COUNTS - 1U));
}

/* 初始化PA8、PA9、PA10为TIM1三相复用推挽输出。 */
static void Timer_GPIOInit(void)
{
    /* GPIO初始化结构体用于配置三相PWM引脚。 */
    GPIO_InitTypeDef gpio_init;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_AFIO, ENABLE);

    gpio_init.GPIO_Pin = GPIO_Pin_8 | GPIO_Pin_9 | GPIO_Pin_10;
    gpio_init.GPIO_Speed = GPIO_Speed_50MHz;
    gpio_init.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_Init(GPIOA, &gpio_init);
}

/* 初始化TIM1时基、三相PWM通道以及周期中点采样通道。 */
static void Timer_TIM1Init(void)
{
    /* TIM1时基结构体用于产生固定10kHz控制周期。 */
    TIM_TimeBaseInitTypeDef time_base_init;

    /* 输出比较结构体用于统一配置四个比较通道。 */
    TIM_OCInitTypeDef output_compare_init;

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_TIM1, ENABLE);

    time_base_init.TIM_Prescaler = 0U;
    time_base_init.TIM_CounterMode = TIM_CounterMode_Up;
    time_base_init.TIM_Period = TIMER_PWM_PERIOD_COUNTS - 1U;
    time_base_init.TIM_ClockDivision = TIM_CKD_DIV1;
    time_base_init.TIM_RepetitionCounter = 0U;
    TIM_TimeBaseInit(TIM1, &time_base_init);

    output_compare_init.TIM_OCMode = TIM_OCMode_PWM1;
    output_compare_init.TIM_OutputState = TIM_OutputState_Enable;
    output_compare_init.TIM_OutputNState = TIM_OutputNState_Disable;
    output_compare_init.TIM_Pulse = 0U;
    output_compare_init.TIM_OCPolarity = TIM_OCPolarity_High;
    output_compare_init.TIM_OCNPolarity = TIM_OCNPolarity_High;
    output_compare_init.TIM_OCIdleState = TIM_OCIdleState_Reset;
    output_compare_init.TIM_OCNIdleState = TIM_OCNIdleState_Reset;

    TIM_OC1Init(TIM1, &output_compare_init);
    TIM_OC2Init(TIM1, &output_compare_init);
    TIM_OC3Init(TIM1, &output_compare_init);

    TIM_OC1PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC2PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);

    /* 通道4只生成周期中点比较中断，不连接到外部IO。 */
    output_compare_init.TIM_OutputState = TIM_OutputState_Disable;
    output_compare_init.TIM_Pulse = TIMER_ADC_SAMPLE_COUNTS;
    TIM_OC4Init(TIM1, &output_compare_init);
    TIM_OC4PreloadConfig(TIM1, TIM_OCPreload_Enable);

    TIM_ARRPreloadConfig(TIM1, ENABLE);
    TIM_ClearITPendingBit(TIM1, TIM_IT_Update | TIM_IT_CC4);
    TIM_ITConfig(TIM1, TIM_IT_Update | TIM_IT_CC4, ENABLE);

    /* 高级定时器必须开启主输出，PA8/PA9/PA10才会输出PWM。 */
    TIM_CtrlPWMOutputs(TIM1, ENABLE);
}

/* 初始化TIM1更新中断和通道4比较中断。 */
static void Timer_NVICInit(void)
{
    /* NVIC结构体用于配置FOC循环与ADC采样的中断优先级。 */
    NVIC_InitTypeDef nvic_init;

    /* FOC更新中断优先级最高，保证换相计算周期稳定。 */
    nvic_init.NVIC_IRQChannel = TIM1_UP_IRQn;
    nvic_init.NVIC_IRQChannelPreemptionPriority = 1U;
    nvic_init.NVIC_IRQChannelSubPriority = 0U;
    nvic_init.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic_init);

    /* ADC采样中断次于FOC更新中断，在PWM周期中点执行。 */
    nvic_init.NVIC_IRQChannel = TIM1_CC_IRQn;
    nvic_init.NVIC_IRQChannelPreemptionPriority = 2U;
    nvic_init.NVIC_IRQChannelSubPriority = 0U;
    nvic_init.NVIC_IRQChannelCmd = ENABLE;
    NVIC_Init(&nvic_init);
}

/* 初始化SimpleFOC所需的三相PWM定时器硬件。 */
void Timer_Init(void)
{
    Timer_GPIOInit();
    Timer_TIM1Init();
    Timer_NVICInit();

    /* 控制器初始化后仍处于禁用状态，三相占空比保持为零。 */
    SimpleFOC_Init();
    Timer_SetPhaseDutyRatio(0.0f, 0.0f, 0.0f);

    /* 保持旧工程初始化行为，启动控制时基和ADC采样，但不启动电机。 */
    Timer_Start();
}

/* 启动10kHz控制时基。 */
void Timer_Start(void)
{
    TIM_SetCounter(TIM1, 0U);
    TIM_Cmd(TIM1, ENABLE);
}

/* 兼容旧版main.c的编码器控制启动接口。 */
void Timer_StartEncoderControl(void)
{
    /* TIM1已由Timer_Init启动，此处只显式允许SimpleFOC驱动三相输出。 */
    SimpleFOC_Enable();
}

/* 停止控制时基并关闭三相输出。 */
void Timer_Stop(void)
{
    TIM_Cmd(TIM1, DISABLE);
    Timer_SetPhaseDutyRatio(0.0f, 0.0f, 0.0f);
}

/* 兼容旧代码的统一占空比接口。 */
void Timer_SetDuty(uint8_t duty_percent)
{
    Timer_SetPhaseDuty(duty_percent, duty_percent, duty_percent);
}

/* 按百分比独立设置三相PWM。 */
void Timer_SetPhaseDuty(uint8_t duty_u, uint8_t duty_v, uint8_t duty_w)
{
    /* U相比例由百分比换算，最终仍会在底层执行限幅。 */
    float ratio_u = (float)duty_u * 0.01f;

    /* V相比例由百分比换算，最终仍会在底层执行限幅。 */
    float ratio_v = (float)duty_v * 0.01f;

    /* W相比例由百分比换算，最终仍会在底层执行限幅。 */
    float ratio_w = (float)duty_w * 0.01f;

    Timer_SetPhaseDutyRatio(ratio_u, ratio_v, ratio_w);
}

/* 写入SimpleFOC计算得到的三相占空比。 */
void Timer_SetPhaseDutyRatio(float duty_u, float duty_v, float duty_w)
{
    /* 三个CCR使用预装载寄存器，会在下一个更新事件同时生效。 */
    TIM_SetCompare1(TIM1, Timer_DutyRatioToCompare(duty_u));
    TIM_SetCompare2(TIM1, Timer_DutyRatioToCompare(duty_v));
    TIM_SetCompare3(TIM1, Timer_DutyRatioToCompare(duty_w));
}

/* 主循环读取一次上报请求后立即清除标志。 */
uint8_t Timer_GetCurrentReportFlag(void)
{
    /* 临界区避免中断在读改写期间丢失新的上报请求。 */
    uint8_t report_flag;

    __disable_irq();
    report_flag = g_current_report_flag;
    g_current_report_flag = 0U;
    __enable_irq();

    return report_flag;
}

/* TIM1更新中断：以10kHz固定周期执行一次SimpleFOC低层控制。 */
void TIM1_UP_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM1, TIM_IT_Update) != RESET)
    {
        TIM_ClearITPendingBit(TIM1, TIM_IT_Update);

        /* 默认禁用时该函数只维持三相低电平，不会驱动电机。 */
        SimpleFOC_Loop();
    }
}

/* TIM1通道4比较中断：在PWM周期中点采集两路相电流。 */
void TIM1_CC_IRQHandler(void)
{
    if (TIM_GetITStatus(TIM1, TIM_IT_CC4) != RESET)
    {
        TIM_ClearITPendingBit(TIM1, TIM_IT_CC4);

        /* 周期中点通常远离PWM开关边沿，可降低电流采样噪声。 */
        AD_SampleCurrent();

        g_current_report_counter++;
        if (g_current_report_counter >= TIMER_CURRENT_REPORT_DIVIDER)
        {
            g_current_report_counter = 0U;
            g_current_report_flag = 1U;
        }
    }
}
