#include <math.h>
#define PHASE_A 9  
#define PHASE_B 10
#define PHASE_C 11
#define EN_PIN 8

float theta = 0.0;
float Va, Vb, Vc;
int dTime = 5;

void setup() {
  Sys_Init();
  Serial.begin(115200);
  pinMode(PHASE_A, OUTPUT);
  pinMode(PHASE_B, OUTPUT);
  pinMode(PHASE_C, OUTPUT);
  pinMode(EN_PIN, OUTPUT);
  digitalWrite(EN_PIN, HIGH);  // 使能 L6234
}

void loop() {
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');  // 读取串口输入直到换行符
    input.trim();  // 移除前后空格
    int t = input.toFloat();  // 转换为浮点数
    if (t != 0.0 || input == "0") {  // 确保输入有效
      dTime = t;    
    }
  }

  theta += 0.1;  // 假设角度
  if ( theta > 2*PI ) theta -= 2*PI;  // 保持 0 ~ 2π

  // 计算正弦波
  Va = sin(theta);
  Vb = sin(theta - 2*PI/3);
  Vc = sin(theta + 2*PI/3);

  // 转换为 PWM 值
  float dutyA = (Va + 1.0) * 127.5;
  float dutyB = (Vb + 1.0) * 127.5;
  float dutyC = (Vc + 1.0) * 127.5;

  analogWrite(PHASE_A, dutyA);
  analogWrite(PHASE_B, dutyB);
  analogWrite(PHASE_C, dutyC);

  Serial.print("d: ");
  Serial.print(dutyA);
  Serial.print(", ");
  Serial.print(dutyB);
  Serial.print(", ");
  Serial.println(dutyC);

  delay(dTime);
}