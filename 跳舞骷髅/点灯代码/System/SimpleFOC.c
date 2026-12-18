#include "stm32f10x.h"                  // STM32F10x设备头文件
#include "SimpleFOC.h"                  // 裸机SimpleFOC适配层接口声明
#include "Timer.h"                      // TIM1三相PWM硬件抽象接口声明
#include "Encoder.h"                    // MT6701绝对角度与有效帧接口声明
#include "AD.h"                         // 双路INA199电流检测接口声明
#include "Serial.h"                     // USART2 DMA流式PCM音频缓冲接口声明

/* 本文件依据SimpleFOC官方loopFOC与setPhaseVoltage结构，用标准外设库C代码重写硬件层。 */
#define SIMPLEFOC_CONTROL_FREQUENCY 10000.0f // TIM1更新中断提供10kHz FOC控制频率
#define SIMPLEFOC_CONTROL_DT 0.0001f        // 每次低层FOC循环的固定时间间隔为100us
#define SIMPLEFOC_TWO_PI 6.28318530718f     // 一整圈对应的弧度常量
#define SIMPLEFOC_PI 3.14159265359f         // 半圈对应的弧度常量
#define SIMPLEFOC_HALF_PI 1.57079632679f    // 90度对应的弧度常量
#define SIMPLEFOC_SQRT3_BY_2 0.86602540378f // Clarke逆变换使用的根号3除以2
#define SIMPLEFOC_ENCODER_COUNTS 16384L     // MT6701单圈14位角度总计数
#define SIMPLEFOC_ENCODER_HALF_COUNTS 8192L // MT6701单圈计数的一半，用于角度差环绕判断
#define SIMPLEFOC_POLE_PAIRS 7.0f           // 当前电机按7对极进行机械角到电角转换
#define SIMPLEFOC_SENSOR_DIRECTION 1.0f     // 编码器正方向系数，转向相反时修改为-1.0f
#define SIMPLEFOC_ALIGNMENT_DUTY 0.15f      // 电角零点校准时使用15% D轴电压幅值
#define SIMPLEFOC_ALIGNMENT_TICKS 7000U     // 10kHz下保持校准磁场700ms
#define SIMPLEFOC_DEFAULT_TARGET_RPM 0.0f  // 上电默认目标为0RPM，禁止未经授权自动旋转
#define SIMPLEFOC_MAX_TARGET_RPM 1500.0f    // 当前硬件默认允许设置的最高速度目标
#define SIMPLEFOC_SPEED_RAMP_RPM_PER_SECOND 250.0f // 速度目标每秒最多提升250RPM避免突然失步
#define SIMPLEFOC_VOLTAGE_LIMIT 0.45f       // 归一化q轴电压幅值上限，保留PWM调制余量
#define SIMPLEFOC_VELOCITY_KP 0.0020f       // 速度PI控制器比例系数
#define SIMPLEFOC_VELOCITY_KI 0.0150f       // 速度PI控制器积分系数
#define SIMPLEFOC_VELOCITY_FILTER_ALPHA 0.08f // 编码器速度一阶低通滤波系数
#define SIMPLEFOC_MOTION_DOWNSAMPLE 10U     // 速度PI以1kHz执行，低层FOC仍保持10kHz
#define SIMPLEFOC_ENCODER_TIMEOUT_TICKS 1000U // 100ms没有有效编码器帧时锁定停机
#define SIMPLEFOC_OVERCURRENT_MA 2500UL     // 任一路采样超过2.5A时立即锁定停机
#define SIMPLEFOC_AUDIO_SAMPLE_RATE 8000U    // 电脑通过USART2连续发送8kHz单声道PCM
#define SIMPLEFOC_AUDIO_CONTROL_RATE 10000U  // TIM1控制中断频率为10kHz，使用相位累加器完成8kHz重采样
#define SIMPLEFOC_AUDIO_MODULATION 0.18f     // 音频D轴最大调制幅值为18%，兼顾响度、发热和过流余量

#if 0                                       // 旧钢琴谱方波音符表仅保留为历史参考，不再占用程序Flash

typedef struct
{
	uint16_t FrequencyHz;                    // 当前旋律音符的目标频率
	uint16_t DurationMs;                     // 当前旋律音符的持续时间
} SimpleFOC_MelodyNoteTypeDef;             // 定义启动旋律音符数据结构

#if 0                                                   // 停用此前由MP3自动分轨得到的近似旋律，改用钢琴谱第一页
static const SimpleFOC_MelodyNoteTypeDef SimpleFOC_TheKingMelody[] =
{
	/* 原曲0至9.23秒的钢琴引子，保留实际停顿和低声部轮廓。 */
	{392U, 1615U}, {0U, 2077U}, {311U, 115U}, {262U, 231U},
	{311U, 1038U}, {0U, 231U}, {262U, 115U}, {523U, 115U},
	{262U, 577U}, {311U, 577U}, {523U, 115U}, {262U, 462U},
	{311U, 346U}, {523U, 577U}, {311U, 808U}, {262U, 231U},

	/* 原曲9.23至14秒的高声部，按130BPM十六分音符从伴奏分轨中提取。 */
	{622U, 115U}, {784U, 115U}, {1047U, 115U}, {622U, 115U},
	{784U, 115U}, {523U, 115U}, {831U, 115U}, {784U, 231U},
	{622U, 115U}, {784U, 115U}, {523U, 577U}, {784U, 346U},
	{1047U, 115U}, {698U, 115U}, {831U, 115U}, {784U, 115U},
	{622U, 115U}, {523U, 115U}, {784U, 231U}, {831U, 115U},
	{784U, 115U}, {523U, 231U}, {784U, 346U}, {932U, 346U},
	{523U, 231U}, {698U, 115U}, {622U, 231U}, {932U, 115U},

	/* 原曲14至18秒的高声部快速琶音。 */
	{1047U, 231U}, {523U, 115U}, {698U, 115U}, {523U, 231U},
	{1047U, 115U}, {622U, 346U}, {523U, 462U}, {622U, 115U},
	{831U, 115U}, {622U, 115U}, {1047U, 115U}, {523U, 346U},
	{784U, 231U}, {622U, 115U}, {523U, 115U}, {784U, 231U},
	{1047U, 115U}, {622U, 231U}, {784U, 115U}, {622U, 115U},
	{523U, 577U},

	/* 原曲18至22秒的主旋律上行与F5过渡。 */
	{784U, 231U}, {1047U, 231U}, {932U, 115U}, {1047U, 115U},
	{523U, 231U}, {622U, 231U}, {784U, 115U}, {1047U, 115U},
	{622U, 115U}, {784U, 462U}, {1047U, 231U}, {622U, 115U},
	{932U, 115U}, {622U, 115U}, {523U, 115U}, {622U, 115U},
	{523U, 115U}, {622U, 115U}, {698U, 462U}, {523U, 115U},

	/* 原曲22至26秒的C6重复句和降B5应答句。 */
	{1047U, 115U}, {932U, 115U}, {1047U, 577U}, {932U, 115U},
	{1047U, 577U}, {932U, 115U}, {831U, 115U}, {784U, 115U},
	{1047U, 115U}, {784U, 115U}, {622U, 115U}, {784U, 231U},
	{622U, 115U}, {784U, 231U}, {622U, 115U}, {784U, 115U},
	{622U, 115U}, {784U, 115U}, {932U, 231U}, {523U, 346U},
	{784U, 115U}, {622U, 115U}, {932U, 115U},

	/* 原曲26至30秒的高音轮换段。 */
	{622U, 231U}, {784U, 115U}, {1047U, 231U}, {831U, 346U},
	{1047U, 231U}, {932U, 115U}, {831U, 115U}, {1047U, 115U},
	{932U, 346U}, {622U, 231U}, {1047U, 231U}, {622U, 231U},
	{831U, 115U}, {622U, 115U}, {1047U, 231U}, {784U, 115U},
	{1047U, 115U}, {523U, 231U}, {622U, 115U}, {932U, 115U},
	{1047U, 231U},

	/* 原曲30至34秒的高声部推进段。 */
	{622U, 115U}, {523U, 231U}, {1047U, 115U}, {523U, 115U},
	{622U, 115U}, {1047U, 115U}, {932U, 115U}, {784U, 115U},
	{1047U, 231U}, {622U, 231U}, {932U, 346U}, {523U, 231U},
	{932U, 115U}, {622U, 346U}, {932U, 115U}, {622U, 115U},
	{1047U, 115U}, {784U, 231U}, {698U, 115U}, {784U, 115U},
	{1047U, 346U}, {523U, 115U},

	/* 原曲34至38秒的C6持续句和降A5节奏句。 */
	{1047U, 923U}, {523U, 115U}, {831U, 231U}, {1047U, 115U},
	{831U, 115U}, {932U, 115U}, {784U, 115U}, {622U, 115U},
	{784U, 231U}, {831U, 231U}, {932U, 115U}, {831U, 346U},
	{523U, 231U}, {784U, 115U}, {831U, 115U}, {784U, 115U},
	{831U, 346U}, {784U, 115U}, {831U, 462U}, {784U, 115U},
	{831U, 231U},

	/* 原曲38至42秒的高潮长音和声部切换。 */
	{1047U, 1154U}, {932U, 115U}, {1047U, 231U}, {784U, 115U},
	{831U, 115U}, {784U, 115U}, {523U, 115U}, {932U, 115U},
	{1047U, 692U}, {831U, 115U}, {1047U, 462U}, {831U, 808U},

	/* 原曲42至47秒的结尾短句，结束后自动进入编码器对齐。 */
	{784U, 115U}, {622U, 115U}, {523U, 115U}, {784U, 231U},
	{523U, 231U}, {831U, 231U}, {784U, 231U}, {831U, 115U},
	{523U, 231U}, {622U, 115U}, {784U, 115U}, {622U, 115U},
	{784U, 115U}, {831U, 346U}, {784U, 115U}, {622U, 115U},
	{784U, 115U}, {831U, 231U}, {784U, 115U}, {831U, 231U},
	{1047U, 115U}, {784U, 115U}, {831U, 115U}, {1047U, 115U},
	{523U, 115U}, {784U, 115U}, {523U, 115U}, {831U, 115U}
};                                                         // 从桌面MP3分离伴奏后提取0至47秒高声部，避免把低音和弦误当主旋律
#endif                                                    // 旧旋律仅保留为来源对照，不参与编译

static const SimpleFOC_MelodyNoteTypeDef SimpleFOC_TheKingMelody[] =
{
	/* 第1小节：A4起始，最后E5保持两个十六分音符。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第2小节：休止后以A5结束。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第3小节：重复第1小节的主旋律。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第4小节：末尾旋律落在G5。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U},

	/* 第5小节：只取右手最高声部，忽略下方伴奏和弦。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第6小节：休止后完整上行至A5。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第7小节：首个和弦取最高音C5，末尾E5延长。 */
	{523U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第8小节：首个和弦取最高音E5。 */
	{659U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第9小节：回到A4起始的主题句。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第10小节：完整主题句以A5收束。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第11小节：首个A5保持两个十六分音符，最后落到C5。 */
	{880U, 230U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {523U, 115U},

	/* 第12小节：首个和弦继续取最高音E5。 */
	{659U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第13小节：第一页结尾主题第一次重复。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U},

	/* 第14小节：第一页结尾主题第二次重复。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},

	/* 第15小节：第一页最后以E5延音结束。 */
	{440U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 115U}, {880U, 115U},
	{0U, 115U}, {880U, 115U}, {587U, 115U}, {659U, 115U}, {784U, 115U}, {587U, 115U}, {659U, 230U}
};                                                         // 按钢琴谱第一页15小节转写，电机仅播放右手最高旋律声部

#define SIMPLEFOC_MELODY_NOTE_COUNT ((uint8_t)(sizeof(SimpleFOC_TheKingMelody) / sizeof(SimpleFOC_TheKingMelody[0]))) // 计算The King音符数量
#endif                                      // 真实波形播放替代全部旧音符表

static volatile SimpleFOC_StateTypeDef SimpleFOC_State = SIMPLEFOC_STATE_DISABLED; // 上电默认处于三相关闭的安全状态
static float SimpleFOC_TargetVelocityRpm = SIMPLEFOC_DEFAULT_TARGET_RPM; // 用户设定的最终机械转速目标
static float SimpleFOC_RampedVelocityRpm = 0.0f;         // 经过斜坡限制的当前速度目标
static float SimpleFOC_FilteredVelocityRad = 0.0f;       // MT6701计算并滤波后的机械角速度
static float SimpleFOC_VelocityIntegral = 0.0f;          // 速度PI控制器积分状态
static float SimpleFOC_UqCommand = 0.0f;                 // 速度PI输出的q轴归一化电压指令
static uint16_t SimpleFOC_EncoderZeroRaw = 0U;           // D轴对齐完成后记录的MT6701电角零点
static uint16_t SimpleFOC_LastEncoderRaw = 0U;           // 上一次速度计算使用的14位机械角度
static uint16_t SimpleFOC_AlignmentTick = 0U;            // D轴校准磁场已经保持的控制周期数
static uint16_t SimpleFOC_EncoderStaleTick = 0U;         // 编码器有效帧没有更新的连续控制周期数
static uint16_t SimpleFOC_MotionDownsampleTick = 0U;     // 10kHz低层循环到1kHz速度PI的分频计数器
static uint32_t SimpleFOC_LastFrameCounter = 0U;         // 上一次控制循环观察到的编码器有效帧计数
static uint16_t SimpleFOC_AudioRateAccumulator = 0U;     // 10kHz控制周期到8kHz音频采样率的相位累加器
static int16_t SimpleFOC_AudioSample = 0;                // 当前保持输出的串口8位有符号PCM采样值

static float SimpleFOC_Constrain(float Value, float Minimum, float Maximum); // 将浮点控制量限制在安全范围
static float SimpleFOC_Absolute(float Value);            // 获取浮点数绝对值
static float SimpleFOC_NormalizeAngle(float Angle);      // 将弧度角归一化至0到2PI
static float SimpleFOC_FastSin(float Angle);             // 使用快速近似计算正弦
static float SimpleFOC_FastCos(float Angle);             // 使用快速近似计算余弦
static float SimpleFOC_GetElectricalAngle(uint16_t MechanicalAngleRaw); // 将MT6701机械角度转换为电角度
static void SimpleFOC_SetPhaseVoltage(float Uq, float Ud, float ElectricalAngle); // 执行逆Park、逆Clarke和SVPWM
static void SimpleFOC_UpdateVelocity(uint16_t MechanicalAngleRaw); // 根据编码器角度差计算机械速度
static void SimpleFOC_RunVelocityController(void);       // 运行1kHz速度PI并产生q轴电压
static void SimpleFOC_ProcessAudio(void);                // 播放USART2从电脑持续接收的完整The King真实波形
static void SimpleFOC_EnterFault(void);                  // 关闭PWM并进入锁定故障状态

static float SimpleFOC_Constrain(float Value, float Minimum, float Maximum)
{
	if (Value < Minimum) { return Minimum; }               // 输入低于下限时返回下限
	if (Value > Maximum) { return Maximum; }               // 输入高于上限时返回上限
	return Value;                                          // 输入位于范围内时保持原值
}

static float SimpleFOC_Absolute(float Value)
{
	return (Value >= 0.0f) ? Value : -Value;               // 根据符号返回非负绝对值
}

static float SimpleFOC_NormalizeAngle(float Angle)
{
	while (Angle >= SIMPLEFOC_TWO_PI)                       // 角度超过一圈时逐圈减去2PI
	{
		Angle -= SIMPLEFOC_TWO_PI;                           // 将正向溢出的角度拉回单圈范围
	}
	while (Angle < 0.0f)                                   // 角度为负时逐圈加上2PI
	{
		Angle += SIMPLEFOC_TWO_PI;                           // 将负向溢出的角度拉回单圈范围
	}
	return Angle;                                          // 返回0到2PI范围内的角度
}

static float SimpleFOC_FastSin(float Angle)
{
	float WrappedAngle = SimpleFOC_NormalizeAngle(Angle);   // 先将输入角度归一化到一个周期
	float SignedAngle;                                     // 保存转换到负PI至正PI范围的角度
	float Approximation;                                   // 保存快速正弦近似计算结果

	SignedAngle = (WrappedAngle > SIMPLEFOC_PI) ? (WrappedAngle - SIMPLEFOC_TWO_PI) : WrappedAngle; // 转换到对称角度区间
	Approximation = 1.27323954f * SignedAngle - 0.405284735f * SignedAngle * SimpleFOC_Absolute(SignedAngle); // 第一阶段抛物线近似
	Approximation = 0.225f * (Approximation * SimpleFOC_Absolute(Approximation) - Approximation) + Approximation; // 第二阶段修正幅值误差
	return Approximation;                                  // 返回适合10kHz FOC的快速正弦近似值
}

static float SimpleFOC_FastCos(float Angle)
{
	return SimpleFOC_FastSin(Angle + SIMPLEFOC_HALF_PI);    // 余弦等于相位超前90度的正弦
}

static float SimpleFOC_GetElectricalAngle(uint16_t MechanicalAngleRaw)
{
	int32_t RelativeCounts = (int32_t)MechanicalAngleRaw - (int32_t)SimpleFOC_EncoderZeroRaw; // 计算相对校准零点的机械计数差
	float MechanicalAngle;                                 // 保存方向修正后的单圈机械角度

	if (RelativeCounts < 0)                                // 角度跨过编码器零点时补偿一整圈
	{
		RelativeCounts += SIMPLEFOC_ENCODER_COUNTS;          // 将负计数差转换为单圈正向计数
	}
	MechanicalAngle = ((float)RelativeCounts * SIMPLEFOC_TWO_PI / (float)SIMPLEFOC_ENCODER_COUNTS) * SIMPLEFOC_SENSOR_DIRECTION; // 计数换算为机械弧度并修正方向
	return SimpleFOC_NormalizeAngle(MechanicalAngle * SIMPLEFOC_POLE_PAIRS); // 机械角乘7对极得到电角度
}

static void SimpleFOC_SetPhaseVoltage(float Uq, float Ud, float ElectricalAngle)
{
	float SineValue = SimpleFOC_FastSin(ElectricalAngle);   // 计算当前电角度正弦值
	float CosineValue = SimpleFOC_FastCos(ElectricalAngle); // 计算当前电角度余弦值
	float Ualpha = CosineValue * Ud - SineValue * Uq;       // 逆Park变换得到alpha轴电压
	float Ubeta = SineValue * Ud + CosineValue * Uq;        // 逆Park变换得到beta轴电压
	float PhaseA = Ualpha;                                  // 逆Clarke变换得到U相未居中电压
	float PhaseB = -0.5f * Ualpha + SIMPLEFOC_SQRT3_BY_2 * Ubeta; // 逆Clarke变换得到V相未居中电压
	float PhaseC = -0.5f * Ualpha - SIMPLEFOC_SQRT3_BY_2 * Ubeta; // 逆Clarke变换得到W相未居中电压
	float MinimumPhase = PhaseA;                            // 保存三相电压最小值用于SVPWM中点钳位
	float MaximumPhase = PhaseA;                            // 保存三相电压最大值用于SVPWM中点钳位
	float CenterVoltage;                                    // 保存SVPWM公共模电压偏置
	float DutyA;                                            // 保存U相归一化占空比
	float DutyB;                                            // 保存V相归一化占空比
	float DutyC;                                            // 保存W相归一化占空比

	if (PhaseB < MinimumPhase) { MinimumPhase = PhaseB; }   // 比较并更新三相最小值
	if (PhaseC < MinimumPhase) { MinimumPhase = PhaseC; }   // 比较并更新三相最小值
	if (PhaseB > MaximumPhase) { MaximumPhase = PhaseB; }   // 比较并更新三相最大值
	if (PhaseC > MaximumPhase) { MaximumPhase = PhaseC; }   // 比较并更新三相最大值
	CenterVoltage = 0.5f - (MaximumPhase + MinimumPhase) * 0.5f; // 按SimpleFOC的SVPWM中点钳位方式计算公共模偏置
	DutyA = SimpleFOC_Constrain(PhaseA + CenterVoltage, 0.0f, 1.0f); // 将U相电压转换为合法占空比
	DutyB = SimpleFOC_Constrain(PhaseB + CenterVoltage, 0.0f, 1.0f); // 将V相电压转换为合法占空比
	DutyC = SimpleFOC_Constrain(PhaseC + CenterVoltage, 0.0f, 1.0f); // 将W相电压转换为合法占空比
	Timer_SetPhaseDutyRatio(DutyA, DutyB, DutyC);           // 将SVPWM三相占空比交给TIM1硬件层同步更新
}

static void SimpleFOC_UpdateVelocity(uint16_t MechanicalAngleRaw)
{
	int32_t DeltaCounts = (int32_t)MechanicalAngleRaw - (int32_t)SimpleFOC_LastEncoderRaw; // 计算相邻控制周期的编码器计数差
	float InstantVelocity;                                  // 保存本周期瞬时机械角速度

	if (DeltaCounts > SIMPLEFOC_ENCODER_HALF_COUNTS)        // 正向跨过编码器零点时修正为小的负向差值
	{
		DeltaCounts -= SIMPLEFOC_ENCODER_COUNTS;             // 减去一整圈消除角度跳变
	}
	else if (DeltaCounts < -SIMPLEFOC_ENCODER_HALF_COUNTS) // 反向跨过编码器零点时修正为小的正向差值
	{
		DeltaCounts += SIMPLEFOC_ENCODER_COUNTS;             // 加上一整圈消除角度跳变
	}
	SimpleFOC_LastEncoderRaw = MechanicalAngleRaw;          // 保存当前角度供下周期速度计算
	InstantVelocity = (float)DeltaCounts * SIMPLEFOC_TWO_PI * SIMPLEFOC_CONTROL_FREQUENCY / (float)SIMPLEFOC_ENCODER_COUNTS; // 计数差换算为弧度每秒
	InstantVelocity *= SIMPLEFOC_SENSOR_DIRECTION;          // 根据编码器安装方向修正速度符号
	SimpleFOC_FilteredVelocityRad += SIMPLEFOC_VELOCITY_FILTER_ALPHA * (InstantVelocity - SimpleFOC_FilteredVelocityRad); // 一阶低通抑制量化噪声
}

static void SimpleFOC_RunVelocityController(void)
{
	float TargetStepRpm = SIMPLEFOC_SPEED_RAMP_RPM_PER_SECOND * 0.001f; // 1kHz速度环每次允许改变的目标RPM
	float TargetVelocityRad;                                // 保存斜坡处理后的目标机械角速度
	float VelocityError;                                    // 保存目标速度与实际速度误差
	float RequestedUq;                                      // 保存PI计算出的q轴电压请求

	if (SimpleFOC_RampedVelocityRpm < SimpleFOC_TargetVelocityRpm) // 目标速度上升时按照设定加速度缓慢增加
	{
		SimpleFOC_RampedVelocityRpm += TargetStepRpm;         // 每个1ms速度环增加固定RPM步长
		if (SimpleFOC_RampedVelocityRpm > SimpleFOC_TargetVelocityRpm) { SimpleFOC_RampedVelocityRpm = SimpleFOC_TargetVelocityRpm; } // 防止斜坡越过目标
	}
	else if (SimpleFOC_RampedVelocityRpm > SimpleFOC_TargetVelocityRpm) // 目标速度下降时对称减速
	{
		SimpleFOC_RampedVelocityRpm -= TargetStepRpm;         // 每个1ms速度环降低固定RPM步长
		if (SimpleFOC_RampedVelocityRpm < SimpleFOC_TargetVelocityRpm) { SimpleFOC_RampedVelocityRpm = SimpleFOC_TargetVelocityRpm; } // 防止斜坡低于目标
	}

	TargetVelocityRad = SimpleFOC_RampedVelocityRpm * SIMPLEFOC_TWO_PI / 60.0f; // RPM换算为弧度每秒
	VelocityError = TargetVelocityRad - SimpleFOC_FilteredVelocityRad; // 计算速度闭环误差
	SimpleFOC_VelocityIntegral += SIMPLEFOC_VELOCITY_KI * VelocityError * 0.001f; // 以1ms周期积分速度误差
	SimpleFOC_VelocityIntegral = SimpleFOC_Constrain(SimpleFOC_VelocityIntegral, -SIMPLEFOC_VOLTAGE_LIMIT, SIMPLEFOC_VOLTAGE_LIMIT); // 限制积分防止饱和累积
	RequestedUq = SIMPLEFOC_VELOCITY_KP * VelocityError + SimpleFOC_VelocityIntegral; // PI输出q轴归一化电压
	SimpleFOC_UqCommand = SimpleFOC_Constrain(RequestedUq, -SIMPLEFOC_VOLTAGE_LIMIT, SIMPLEFOC_VOLTAGE_LIMIT); // 将q轴电压限制在SVPWM安全范围
}

#if 0                                                    // 停用旧片内IMA-ADPCM解码器，改由串口直接接收高保真8位PCM
static int16_t SimpleFOC_DecodeAudioNibble(uint8_t Code)
{
	static const int8_t IndexTable[8] = {-1, -1, -1, -1, 2, 4, 6, 8}; // 根据低三位更新IMA量化步长索引
	static const uint16_t StepTable[89] =                         // IMA-ADPCM标准89级量化步长表
	{
		7U, 8U, 9U, 10U, 11U, 12U, 13U, 14U, 16U, 17U, 19U, 21U, 23U, 25U, 28U, 31U,
		34U, 37U, 41U, 45U, 50U, 55U, 60U, 66U, 73U, 80U, 88U, 97U, 107U, 118U, 130U, 143U,
		157U, 173U, 190U, 209U, 230U, 253U, 279U, 307U, 337U, 371U, 408U, 449U, 494U, 544U,
		598U, 658U, 724U, 796U, 876U, 963U, 1060U, 1166U, 1282U, 1411U, 1552U, 1707U, 1878U,
		2066U, 2272U, 2499U, 2749U, 3024U, 3327U, 3660U, 4026U, 4428U, 4871U, 5358U, 5894U,
		6484U, 7132U, 7845U, 8630U, 9493U, 10442U, 11487U, 12635U, 13899U, 15289U, 16818U,
		18500U, 20350U, 22385U, 24623U, 27086U, 29794U, 32767U
	};
	int32_t Step;                                             // 当前量化索引对应的幅值步长
	int32_t Difference;                                       // 当前4位编码还原出的预测差值
	int32_t NextPredictor;                                    // 限幅前的下一音频预测值
	int32_t NextStepIndex;                                    // 限幅前的下一量化步长索引

	Step = (int32_t)StepTable[SimpleFOC_AudioStepIndex];       // 读取当前IMA量化步长
	Difference = Step >> 3;                                   // 每个编码至少包含八分之一步长
	if ((Code & 4U) != 0U) { Difference += Step; }            // 位2贡献一个完整步长
	if ((Code & 2U) != 0U) { Difference += Step >> 1; }       // 位1贡献二分之一步长
	if ((Code & 1U) != 0U) { Difference += Step >> 2; }       // 位0贡献四分之一步长

	NextPredictor = SimpleFOC_AudioPredictor;                  // 从上一采样的预测值继续积分
	if ((Code & 8U) != 0U) { NextPredictor -= Difference; }    // 符号位为1时还原负向音频变化
	else { NextPredictor += Difference; }                      // 符号位为0时还原正向音频变化
	if (NextPredictor > 32767) { NextPredictor = 32767; }      // 防止正向积分超出16位音频范围
	if (NextPredictor < -32768) { NextPredictor = -32768; }    // 防止负向积分超出16位音频范围
	SimpleFOC_AudioPredictor = NextPredictor;                  // 保存预测值供下一个采样继续解码

	NextStepIndex = (int32_t)SimpleFOC_AudioStepIndex + (int32_t)IndexTable[Code & 7U]; // 根据编码幅值调整下一步长
	if (NextStepIndex < 0) { NextStepIndex = 0; }              // IMA步长索引下限固定为0
	if (NextStepIndex > 88) { NextStepIndex = 88; }            // IMA步长索引上限固定为88
	SimpleFOC_AudioStepIndex = (uint8_t)NextStepIndex;         // 保存量化索引供下一采样使用
	return (int16_t)SimpleFOC_AudioPredictor;                  // 返回当前解码完成的16位真实波形采样
}

static void SimpleFOC_ProcessAudio(void)
{
	uint8_t EncodedByte;                                      // 保存当前Flash中的一个压缩音频字节
	uint8_t EncodedNibble;                                    // 保存本周期需要解码的4位IMA编码
	float NormalizedSample;                                   // 保存归一化至正负1范围的真实音频采样
	float AudioUd;                                            // 保存送入三相SVPWM的有符号D轴音频电压

	if ((SimpleFOC_AudioSampleIndex >= SIMPLEFOC_AUDIO_SAMPLE_COUNT) ||
		(SimpleFOC_AudioByteIndex >= SIMPLEFOC_AUDIO_BYTE_COUNT)) // 10秒真实音频全部播放完成
	{
		Timer_SetPhaseDuty(0U, 0U, 0U);                       // 播放结束后先彻底关闭三相输出
		SimpleFOC_State = SIMPLEFOC_STATE_WAIT_SENSOR;        // 转入等待MT6701有效角度并准备闭环对齐
		return;                                                // 本周期不再输出音频波形
	}

	SimpleFOC_AudioRateAccumulator = (uint16_t)(SimpleFOC_AudioRateAccumulator + SIMPLEFOC_AUDIO_SAMPLE_RATE); // 累加8kHz采样相位
	if (SimpleFOC_AudioRateAccumulator >= SIMPLEFOC_AUDIO_CONTROL_RATE) // 到达下一个真实音频采样时刻
	{
		SimpleFOC_AudioRateAccumulator = (uint16_t)(SimpleFOC_AudioRateAccumulator - SIMPLEFOC_AUDIO_CONTROL_RATE); // 保留分数采样误差
		EncodedByte = g_TheKingAudioData[SimpleFOC_AudioByteIndex]; // 从片内Flash读取一个压缩音频字节
		if (SimpleFOC_AudioUseHighNibble == 0U)                // 每个字节先解码低四位采样
		{
			EncodedNibble = EncodedByte & 0x0FU;                // 提取低四位IMA编码
			SimpleFOC_AudioUseHighNibble = 1U;                  // 下一个采样切换至同一字节高四位
		}
		else                                                   // 同一字节的第二个采样使用高四位
		{
			EncodedNibble = (EncodedByte >> 4) & 0x0FU;         // 提取高四位IMA编码
			SimpleFOC_AudioUseHighNibble = 0U;                  // 下一个采样重新从新字节低四位开始
			SimpleFOC_AudioByteIndex++;                         // 当前压缩字节的两个采样均已消费
		}
		SimpleFOC_AudioSample = SimpleFOC_DecodeAudioNibble(EncodedNibble); // 还原桌面MP3的真实瞬时波形
		SimpleFOC_AudioSampleIndex++;                         // 记录已经播放的音频采样数量
	}

	NormalizedSample = (float)SimpleFOC_AudioSample / 32768.0f; // 将16位PCM转换为正负1范围的调制量
	AudioUd = NormalizedSample * SIMPLEFOC_AUDIO_MODULATION;    // 限制真实音频峰值避免线圈过热或触发过流
	SimpleFOC_SetPhaseVoltage(0.0f, AudioUd, 0.0f);             // 用零直流偏置三相SVPWM复现音频波形并驱动电机发声
}
#endif                                                    // 旧10秒片内音频播放器不再参与编译

static void SimpleFOC_ProcessAudio(void)
{
	int8_t StreamSample;                                      // 保存本次从USART2播放缓冲取得的8位有符号PCM
	float NormalizedSample;                                   // 保存归一化至正负1范围的串口PCM采样
	float AudioUd;                                            // 保存送入三相SVPWM的有符号D轴音频电压

	if (Serial_AudioIsFinished() != 0U)                       // 电脑声明的整首歌曲已经全部播放完成
	{
		Timer_SetPhaseDuty(0U, 0U, 0U);                       // 切换控制状态前彻底关闭三相音频输出
		SimpleFOC_State = SIMPLEFOC_STATE_WAIT_SENSOR;        // 转入MT6701有效角度等待和后续闭环对齐
		return;                                                // 本周期不再处理音频采样
	}
	if (Serial_AudioIsPlaying() == 0U)                        // 尚未达到预缓冲阈值或串口暂时欠载
	{
		SimpleFOC_AudioSample = 0;                            // 欠载时将真实波形平滑中心恢复为零
		SimpleFOC_SetPhaseVoltage(0.0f, 0.0f, 0.0f);          // 三相保持等占空比，不产生线间电压和错误噪声
		return;                                                // 等待主循环继续接收完整数据包
	}

	SimpleFOC_AudioRateAccumulator = (uint16_t)(SimpleFOC_AudioRateAccumulator + SIMPLEFOC_AUDIO_SAMPLE_RATE); // 累加8kHz采样相位
	if (SimpleFOC_AudioRateAccumulator >= SIMPLEFOC_AUDIO_CONTROL_RATE) // 到达下一个串口PCM采样时刻
	{
		SimpleFOC_AudioRateAccumulator = (uint16_t)(SimpleFOC_AudioRateAccumulator - SIMPLEFOC_AUDIO_CONTROL_RATE); // 保留分数采样误差
		StreamSample = 0;                                      // 默认采样为零，防止欠载时沿用旧波形
		if (Serial_AudioReadSample(&StreamSample) != 0U)      // 从单生产者单消费者环形缓冲取得一个PCM
		{
			SimpleFOC_AudioSample = (int16_t)StreamSample;    // 保存新采样并在非采样控制周期保持
		}
		else
		{
			SimpleFOC_AudioSample = 0;                        // 缓冲刚好见底时立即输出零幅值
		}
	}

	NormalizedSample = (float)SimpleFOC_AudioSample / 128.0f; // 将8位有符号PCM转换为正负1范围
	AudioUd = NormalizedSample * SIMPLEFOC_AUDIO_MODULATION;  // 将峰值限制在18%避免线圈过热和过流
	SimpleFOC_SetPhaseVoltage(0.0f, AudioUd, 0.0f);           // 用零直流偏置三相SVPWM复现电脑发送的真实波形
}

static void SimpleFOC_EnterFault(void)
{
	Timer_SetPhaseDuty(0U, 0U, 0U);                        // 故障发生时立即关闭三相PWM
	SimpleFOC_UqCommand = 0.0f;                            // 清除q轴电压指令
	SimpleFOC_VelocityIntegral = 0.0f;                     // 清除速度PI积分状态
	SimpleFOC_State = SIMPLEFOC_STATE_FAULT;               // 锁定故障状态等待重新上电
}

void SimpleFOC_Init(void)
{
	SimpleFOC_State = SIMPLEFOC_STATE_DISABLED;            // 初始化后保持三相关闭并等待显式启用
	SimpleFOC_TargetVelocityRpm = SIMPLEFOC_DEFAULT_TARGET_RPM; // 设置默认0RPM目标避免自动运动
	SimpleFOC_RampedVelocityRpm = 0.0f;                    // 速度斜坡从静止开始
	SimpleFOC_FilteredVelocityRad = 0.0f;                  // 清零速度估算滤波状态
	SimpleFOC_VelocityIntegral = 0.0f;                     // 清零速度PI积分状态
	SimpleFOC_UqCommand = 0.0f;                            // 清零q轴电压输出
	SimpleFOC_AlignmentTick = 0U;                          // 清零电角零点校准计数器
	SimpleFOC_EncoderStaleTick = 0U;                       // 清零编码器通信超时计数器
	SimpleFOC_MotionDownsampleTick = 0U;                   // 清零速度环分频计数器
	SimpleFOC_LastFrameCounter = Encoder_GetFrameCounter(); // 保存启动时编码器帧计数
	SimpleFOC_AudioRateAccumulator = 0U;                   // 清零8kHz采样率相位累加器
	SimpleFOC_AudioSample = 0;                             // 启动前串口PCM音频输出保持零幅值
	Timer_SetPhaseDuty(0U, 0U, 0U);                        // 初始化期间保持三相关闭
}

void SimpleFOC_Enable(void)
{
	SimpleFOC_State = SIMPLEFOC_STATE_MELODY;              // 显式启用后等待电脑通过USART2发送完整The King真实波形
	SimpleFOC_AlignmentTick = 0U;                          // 清零电角零点校准计数器
	SimpleFOC_EncoderStaleTick = 0U;                       // 清零编码器通信超时计数器
	SimpleFOC_MotionDownsampleTick = 0U;                   // 清零速度环分频计数器
	SimpleFOC_LastFrameCounter = Encoder_GetFrameCounter(); // 保存启用时编码器有效帧计数
	SimpleFOC_AudioRateAccumulator = 0U;                   // 清零10kHz到8kHz采样率转换相位
	SimpleFOC_AudioSample = 0;                             // 首个串口PCM采样到来前保持零输出
	SimpleFOC_RampedVelocityRpm = 0.0f;                    // 每次启用均从静止速度斜坡开始
	SimpleFOC_FilteredVelocityRad = 0.0f;                  // 清零历史速度估算避免启用冲击
	SimpleFOC_VelocityIntegral = 0.0f;                     // 清零速度PI积分状态
	SimpleFOC_UqCommand = 0.0f;                            // q轴电压从0开始建立
	Timer_SetPhaseDuty(0U, 0U, 0U);                        // 编码器校准开始前保持三相关闭
}

void SimpleFOC_Disable(void)
{
	Timer_SetPhaseDuty(0U, 0U, 0U);                        // 禁用时立即关闭U、V、W三相PWM
	SimpleFOC_UqCommand = 0.0f;                            // 清除q轴电压输出
	SimpleFOC_VelocityIntegral = 0.0f;                     // 清除速度PI积分防止再次启用突跳
	SimpleFOC_State = SIMPLEFOC_STATE_DISABLED;            // 返回需要显式启用的安全状态
}

void SimpleFOC_Loop(void)
{
	uint32_t CurrentFrameCounter;                           // 保存当前MT6701有效帧计数
	uint16_t MechanicalAngleRaw;                            // 保存当前14位绝对机械角度
	float ElectricalAngle;                                  // 保存当前归一化电角度

	if (SimpleFOC_State == SIMPLEFOC_STATE_DISABLED)        // 默认禁用状态持续保持三相无输出
	{
		Timer_SetPhaseDuty(0U, 0U, 0U);                      // 防止任何历史比较值重新驱动电机
		return;                                               // 未显式启用时不执行校准、旋律或FOC
	}

	if (SimpleFOC_State == SIMPLEFOC_STATE_FAULT)           // 故障锁定后持续保持三相关闭
	{
		Timer_SetPhaseDuty(0U, 0U, 0U);                      // 防止其他代码意外恢复PWM
		return;                                               // 故障状态不再执行控制算法
	}

	if ((AD_GetCurrentUMilliamp() > SIMPLEFOC_OVERCURRENT_MA) || (AD_GetCurrentVMilliamp() > SIMPLEFOC_OVERCURRENT_MA)) // 任一路电流超过2.5A
	{
		SimpleFOC_EnterFault();                               // 立即进入过流锁定状态
		return;                                               // 本周期停止其余控制计算
	}

	if (SimpleFOC_State == SIMPLEFOC_STATE_MELODY)          // 启动流式音频阶段独立执行PCM读取与三相调制
	{
		SimpleFOC_ProcessAudio();                             // 播放电脑发送的完整歌曲并在结束后自动等待编码器
		return;                                               // 流式音频播放期间不执行转速闭环FOC
	}

	CurrentFrameCounter = Encoder_GetFrameCounter();        // 读取DMA持续更新的有效编码器帧数
	if (CurrentFrameCounter != SimpleFOC_LastFrameCounter)  // 检测到新的CRC正确角度帧
	{
		SimpleFOC_LastFrameCounter = CurrentFrameCounter;     // 保存最新帧计数
		SimpleFOC_EncoderStaleTick = 0U;                     // 通信正常时清零超时计数器
	}
	else if (SimpleFOC_EncoderStaleTick < SIMPLEFOC_ENCODER_TIMEOUT_TICKS) // 暂时没有新帧时累计停滞时间
	{
		SimpleFOC_EncoderStaleTick++;                        // 每100us累计一次编码器停滞周期
	}

	if (SimpleFOC_State == SIMPLEFOC_STATE_WAIT_SENSOR)     // 旋律结束后等待第一帧有效角度
	{
		Timer_SetPhaseDuty(0U, 0U, 0U);                      // 编码器有效前保持三相关闭
		if (Encoder_IsValid() != 0U)                         // 收到有效帧后开始D轴零点校准
		{
			SimpleFOC_State = SIMPLEFOC_STATE_ALIGN;           // 进入电角零点校准状态
			SimpleFOC_AlignmentTick = 0U;                     // 从零累计700ms校准时间
		}
		return;                                               // 等待阶段不执行速度控制
	}

	if (SimpleFOC_EncoderStaleTick >= SIMPLEFOC_ENCODER_TIMEOUT_TICKS) // 运行中编码器超过100ms没有有效数据
	{
		SimpleFOC_EnterFault();                               // 立即关闭三相并锁定编码器故障
		return;                                               // 本周期停止其余控制计算
	}

	if (SimpleFOC_State == SIMPLEFOC_STATE_ALIGN)           // 使用固定D轴磁场完成编码器电角零点校准
	{
		SimpleFOC_SetPhaseVoltage(0.0f, SIMPLEFOC_ALIGNMENT_DUTY, 0.0f); // 在0电角度施加15% D轴电压吸合转子
		SimpleFOC_AlignmentTick++;                            // 累计校准磁场保持时间
		if (SimpleFOC_AlignmentTick >= SIMPLEFOC_ALIGNMENT_TICKS) // 固定磁场达到700ms后记录零点
		{
			SimpleFOC_EncoderZeroRaw = Encoder_GetAngleRaw();   // 保存D轴0度对应的MT6701机械角度
			SimpleFOC_LastEncoderRaw = SimpleFOC_EncoderZeroRaw; // 初始化速度差分使用的上一角度
			SimpleFOC_FilteredVelocityRad = 0.0f;              // 清除校准期间产生的伪速度
			SimpleFOC_RampedVelocityRpm = 0.0f;                // FOC运行从0RPM斜坡启动
			SimpleFOC_VelocityIntegral = 0.0f;                 // 清除速度PI积分状态
			SimpleFOC_UqCommand = 0.0f;                        // q轴电压从0开始建立
			SimpleFOC_State = SIMPLEFOC_STATE_RUN;             // 进入编码器反馈FOC速度运行状态
		}
		return;                                               // 校准期间不执行速度PI
	}

	MechanicalAngleRaw = Encoder_GetAngleRaw();            // 锁存最近一次CRC正确的机械角度
	SimpleFOC_UpdateVelocity(MechanicalAngleRaw);           // 由角度差更新实际机械速度
	SimpleFOC_MotionDownsampleTick++;                       // 累计低层FOC到速度环的分频周期
	if (SimpleFOC_MotionDownsampleTick >= SIMPLEFOC_MOTION_DOWNSAMPLE) // 每10次低层循环执行一次1kHz速度PI
	{
		SimpleFOC_MotionDownsampleTick = 0U;                  // 清零速度环分频计数器
		SimpleFOC_RunVelocityController();                    // 根据速度误差计算q轴电压
	}
	ElectricalAngle = SimpleFOC_GetElectricalAngle(MechanicalAngleRaw); // 将机械角度乘7对极得到实时电角度
	SimpleFOC_SetPhaseVoltage(SimpleFOC_UqCommand, 0.0f, ElectricalAngle); // 按SimpleFOC电压模式输出q轴转矩和SVPWM
}

void SimpleFOC_SetTargetVelocityRpm(float TargetRpm)
{
	SimpleFOC_TargetVelocityRpm = SimpleFOC_Constrain(TargetRpm, -SIMPLEFOC_MAX_TARGET_RPM, SIMPLEFOC_MAX_TARGET_RPM); // 将速度目标限制在当前硬件范围
}

float SimpleFOC_GetVelocityRpm(void)
{
	return SimpleFOC_FilteredVelocityRad * 60.0f / SIMPLEFOC_TWO_PI; // 将弧度每秒转换为RPM返回
}

SimpleFOC_StateTypeDef SimpleFOC_GetState(void)
{
	return SimpleFOC_State;                                         // 返回当前FOC状态供串口监控
}
