#include <math.h>
#include <Wire.h>
/****************引脚定义*****************/
#define PHASE_A 9
#define PHASE_B 10
#define PHASE_C 11
#define EN_PIN  8
#define PIN_A  A2       // A相电流采样
#define PIN_B  A3       // B相电流采样
#define _2PI 6.28318530718
#define _2PI_4095 0.00153435538
/**********定义结构体保存电机参数***********/
struct PMSM_Params {
  float R;              // 定子单相电阻Ran (Ω)
  float L;              // 电感 (H) 估Ld=Lq
  float psi_f;          // 磁链 (Wb)
  float Ke;             // 反电动势常数(Ke)
};
/****************电机参数******************/
#define POLE_PAIRS 7
PMSM_Params Motor = { 
  .R = 3.5,             // 定子单相电阻Ran (Ω)
  .L = 0.006,           // 电感 (H)
  .psi_f = 0.01156,     // 磁链 (Wb)
  .Ke = 0.081           // 反电动势常数(Ke)
};
/****************FOC控制参数****************/
float theta = 0.0;
float theta_e = 0.0;
float Ia, Ib, Ic; 
float Valpha, Vbeta, Ialpha_fdb, Ibeta_fdb;
float last_theta_e, omega_e;          //电角速度相关参数
float U = 12.0;                       //Udc电压值
float T = 510;                        //PWM计数器周期值
/****************电流采样、电流环 PID 控制参数(上限2.3)**************/
#define Rs 0.01                       // 采样电阻 (10 毫欧)
#define G 50                          // INA240A2 增益
#define VREF 2.5                      // INA240A2 参考电压 (2.5V)
#define ADC_MAX 1023                  // Arduino ADC 最大值 (10 位 ADC)
float dt_c, last_time_c;              // 电流环周期时间
float Id_ref = 0.0F, Iq_ref = 0.0F;   // 目标 d 轴和 q 轴电流
float Id_fdb, Iq_fdb;                 // 采样计算反馈 d 轴和 q 轴电流
float Vd_out, Vq_out;                 // 电流环计算新 d 轴和 q 轴电流
float Vd = 0, Vq = 0;                 // 电流环 PID 输出的 d 轴和 q 轴电压
float Current_I_Sum_d = 0;            // 电流环 PID q 轴积分项 
float Current_I_Sum_q = 0;            // 电流环 PID q 轴积分项
float Current_Kp = 1;                 // 电流环 PID_P 增益  
float Current_Ki = 1;                 // 电流环 PID_I 增益
float Current_PI_B = 0.1;             // 电流环 PID_B 增益
float Current_Max_Output = 3;         // 电流环 PID 输出电压限幅 最大值 Udc/√3
float Current_Min_Output = -3;        // 电流环 PID 输出电压限幅 最小值 
float analog_value_A = 0.0;           // A相电流采样值
float analog_value_B = 0.0;           // B相电流采样值
float current_A = 0.0;                // A相电流值
float current_B = 0.0;                // B相电流值
float current_C = 0.0;                // C相电流值
/****************扩展卡尔曼滤波参数****************/
float process_noise = 0.0025f;        // 过程噪声
float measurement_noise = 0.0025f;    // 测量噪声
float Pa = 1.0f, Pb = 1.0f;           // 电流环初始化协方差（误差估计）
float P_theta = 1.0f;                 // 速度环初始化协方差（误差估计）
/****************AS5600磁编码器参数****************/
#define AS5600_I2C_ADDR  0x36         // AS5600 I²C 设备地址
#define RAW_ANGLE_HIGH   0x0C         // 角度高 8 位寄存器地址
float theta_m0 = -164;                //电角度与机械角度零点对齐误差！！重要！！不完全对齐会导致正反转频率不一致
float angle = 0.0F;
/****************速度环 PID 控制参数****************/
// PID 参数
float Speed_PID_P = 0.0F;             // 比例增益
float Speed_PID_I = 0.0F;             // 积分增益
float Speed_PID_D = 0.0F;             // 微分增益
float Speed_PID_B = 0.1F;             // 反积分增益
float Speed_PID_UP_LIMIT =1.0F;       // 最大输出限制
float Speed_PID_LOW_LIMIT = -1.0F;    // 最小输出限制
float Speed_PID_I_LIMIT = 1.0F;       // 积分限幅（防止积分风up）
// 变量定义
float dt_s, last_time_s;              // 速度环周期时间
float Speed_Ref = 0.0F;               // 目标速度参考值（单位 rad/s）
float Speed_Fdk = 0.0F;               // 速度反馈值
float Speed_I_Sum = 0.F;              // 积分项
float prev_error = 0.0F;              // 上一次误差（用于D项计算）
float last_angle = 0.0F;              // 上一周期机械角度值
float angle_Speed, angle_Speed_EKF;   //机械角速度
int i = 0;

void setup() 
{
  Serial.begin(115200);
  Sys_Init();
  Wire.begin();
  pinMode(PHASE_A, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  pinMode(PHASE_C, OUTPUT);
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);   // 使能 L6234

 Speed_Ref = 0.5;               //最大速度 0.87

  //电流环:速度环=10:1  kp=0.25; ki=0.3; kd=0.1
  //转动力矩：Current_Max/Min_Output 大小控制（空载=2，最大8）
  //最大速度：1.25

 Speed_PID_P = 5.0;              // 比例增益 4 / 5
 Speed_PID_I = 0.3;              // 积分增益 0.1 / 0.5
 Speed_PID_D = 0.0;              // 微分增益 0.1 / 0
}

void loop() 
{
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');  // 读取串口输入直到换行符
    input.trim();  // 移除前后空格
    float t = input.toFloat();  // 转换为浮点数
    if (t != 0.0 || input == "0") {  // 确保输入有效
      Speed_Ref = t;    
    }
  }
    
  // 电流环周期时间dt
  Delta_T(&dt_c, &last_time_c);
  // 机械角度计算
  Angle(AS5600_RawAngle(), &angle);
  // 电角度计算
  Theta_E(angle, &theta_e); 
  
  i +=1;
  if(i>=7){          //电流环与速度环执行频率：7:1
    i = 0;
    // 速度环周期时间dt
    Delta_T(&dt_s, &last_time_s);
    // 机械角速度计算
    AngleSpeed(angle, &last_angle, &angle_Speed, dt_s);
    // 卡尔曼滤波——机械角速度
    EKF_Update(angle_Speed, &angle_Speed_EKF, &P_theta, process_noise, measurement_noise);
    // 速度环 PID 控制，计算输出Iq参考值
    Speed_v2_PID_Calc(Speed_Ref, angle_Speed_EKF, &Iq_ref, &Speed_I_Sum, dt_s);
  }
  
  // 采样相电流
  analog_value_A = analogRead(PIN_A);
  analog_value_B = analogRead(PIN_B);
  // Ia、Ib 电流采样计算
  Current_calc_EKF(analog_value_A, analog_value_B, &current_A, &current_B, &Pa, &Pb, process_noise, measurement_noise);

  // CLARK 变换（转换到 α, β 坐标）
  Clark_Transf(current_A, current_B, &Ialpha_fdb, &Ibeta_fdb);
  // PARK 变换（转换到 d, q 坐标）
  Park_Transf(Ialpha_fdb, Ibeta_fdb, theta_e, &Id_fdb, &Iq_fdb);
  
  // 电流环 PID 控制
  Current_PID_Calc(Id_ref, Id_fdb, &Vd_out, Current_Kp, Current_Ki, &Current_I_Sum_d, dt_c);
  Current_PID_Calc(Iq_ref, Iq_fdb, &Vq_out, Current_Kp, Current_Ki, &Current_I_Sum_q, dt_c);

  // //电角速度计算
  AngleSpeed(theta_e, &last_theta_e, &omega_e, dt_c);
  //计算dq轴电压值
  ComputeSteadyStateVoltage(Motor.R, Motor.L, Motor.psi_f, Motor.Ke, Vd_out, Vq_out, theta_e, omega_e, &Vd, &Vq);

  // 反 PARK 变换 (电压 Vd, Vq → Vα, Vβ)
  Inv_Park_Transf(-Vd, -Vq, theta_e, &Valpha, &Vbeta);
  // SVPWM 计算
  SVPWM_Calc(Valpha, Vbeta, U, T, &Ia, &Ib, &Ic);

  //三相PWM控制信号输出
  analogWrite(PHASE_A, Ia);
  analogWrite(PHASE_B, Ib);
  analogWrite(PHASE_C, Ic);

  Serial.print("d: ");
  Serial.print(angle_Speed_EKF);
  Serial.print(", ");
  Serial.print(Speed_Ref);
  Serial.print(", ");
  Serial.println(Iq_ref);
}
