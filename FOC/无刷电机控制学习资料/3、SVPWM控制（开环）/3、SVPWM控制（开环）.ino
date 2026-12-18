#include <math.h>
#include <Wire.h>
//****************引脚定义****************
#define PHASE_A 9
#define PHASE_B 10
#define PHASE_C 11
#define EN_PIN  8
#define _2PI 6.28318530718
#define _2PI_4095 0.00153435538
//****************电机参数****************
#define POLE_PAIRS 7
//****************FOC控制参数****************
float theta = 0.0;
float theta_e = 0.0;
float Ia, Ib, Ic; 
float Ialpha, Ibeta;
float Vd = 0, Vq = 0;
float U = 12.0;                       //Udc电压值
float T = 510;                        //PWM计数器周期值（中心对齐模式，T=255*2）
/****************dt周期计算参数****************/
float dt = 0.0F;                      // 周期时间
float last_time = 0.0F;               // 上一周期截止时间戳
/****************AS5600磁编码器参数****************/
#define AS5600_I2C_ADDR  0x36         // AS5600 I²C 设备地址
#define RAW_ANGLE_HIGH   0x0C         // 角度高 8 位寄存器地址
float theta_m0 = -164;//132;                  //电角度与机械角度零点对齐误差-165/432; 
float angle = 0.0F;
float last_angle = 0.0F;              // 上一周期机械角度值
float angle_Speed, angle_Speed_EKF;   //机械角速度

void setup() 
{
  Serial.begin(115200);
  Sys_Init();
  Wire.begin();
  pinMode(PHASE_A, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  pinMode(PHASE_C, OUTPUT);
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);  // 使能 L6234

  Vq = 3;
  Vd = 0;
}

void loop() 
{

  // 周期时间dt
  Delta_T(&dt, &last_time);
  // 机械角度计算
  Angle(AS5600_RawAngle(), &angle);
  //电角度计算
  Theta_E(angle, &theta_e); 

  //反PARK变换
  Inv_Park_Transf(-Vd, -Vq, theta_e, &Ialpha, &Ibeta);
  //SVPWM计算
  SVPWM_Calc(Ialpha, Ibeta, U, T, &Ia, &Ib, &Ic);

  analogWrite(PHASE_A, Ia);
  analogWrite(PHASE_B, Ib);
  analogWrite(PHASE_C, Ic);

  Serial.print("d: ");
  Serial.print(Ia);
  Serial.print(", ");
  Serial.print(Ib);
  Serial.print(", ");
  Serial.println(Ic);
}