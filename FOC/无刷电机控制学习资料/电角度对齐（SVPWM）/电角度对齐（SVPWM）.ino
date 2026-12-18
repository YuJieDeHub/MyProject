#include <math.h>
#include <Wire.h>

#define PHASE_A 9
#define PHASE_B 10
#define PHASE_C 11
#define EN_PIN  8
#define PIN_A  A2  // A相电流采样
#define PIN_B  A3  // B相电流采样
#define _2PI 6.28318530718
#define _2PI_4095 0.00153435538
#define POLE_PAIRS 7

float dt;
float last_time = 0.0F;
float Ia, Ib, Ic; 
float Vd, Vq;
float Ialpha, Ibeta;
float U = 12.0;
float T = 510;
/****************AS5600磁编码器参数****************/
#define AS5600_I2C_ADDR  0x36         // AS5600 I²C 设备地址
#define RAW_ANGLE_HIGH   0x0C         // 角度高 8 位寄存器地址
float theta_m0 = -164; // -164/428;   //电角度与机械角度零点对齐误差
float angle = 0.0F;
float last_angle = 0.0F;
float theta_e = 0.0;
float angle_Speed;   //机械角速度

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

  Vq = 0.0;
  Vd = 6.0;
}

void loop() 
{

  theta_e = 0;  // 电角度零点

  //校验正反转速度
  // // 周期时间dt
  // Delta_T(&dt, &last_time);
  // // 机械角度计算
  // Angle(AS5600_RawAngle(), &angle);
  // //电角度计算
  // Theta_E(angle, &theta_e);   

  //反PARK变换
  Inv_Park_Transf(Vd, Vq, cos(theta_e), sin(theta_e), &Ialpha, &Ibeta);
  //SVPWM计算
  SVPWM_Calc(Ialpha, Ibeta, U, T, &Ia, &Ib, &Ic);

  analogWrite(PHASE_A, Ia);
  analogWrite(PHASE_B, Ib);
  analogWrite(PHASE_C, Ic);

  Serial.print("d: "); 
  Serial.println(AS5600_RawAngle());

}