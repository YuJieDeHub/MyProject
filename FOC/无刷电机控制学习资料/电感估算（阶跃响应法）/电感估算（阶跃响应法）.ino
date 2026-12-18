#define PWM_PIN_A 9      // 连接到驱动器的 PHASE_A  ABC:956
#define PWM_PIN_B 5     // 连接到驱动器的 PHASE_B  AB:A0\A2
#define PWM_PIN_B 6     // 连接到驱动器的 PHASE_C
#define SENSE_PIN A0     // 连接到 ACS712 电流传感器
#define EN_PIN  8

const float Rs = 0.01;   // 分流电阻（Ω）
const float Vcc = 12.0;  // 供电电压
const float dt = 50e-6;  // 50µs PWM 脉冲宽度

void setup() {
    Serial.begin(115200);
    pinMode(PWM_PIN_A, OUTPUT);
    pinMode(PWM_PIN_B, OUTPUT);
    pinMode(PWM_PIN_C, OUTPUT);    
    pinMode(SENSE_PIN, INPUT);
    pinMode(EN_PIN, OUTPUT);
    digitalWrite(EN_PIN, HIGH);  // 使能 L6234
}

void loop() {
    float I_start, I_end, deltaI, L_est;

    // 关闭 PWM 确保初始电流为 0
    digitalWrite(PWM_PIN_A, LOW);
    digitalWrite(PWM_PIN_B, LOW);
    digitalWrite(PWM_PIN_C, LOW);
    delay(100);

    // 读取初始电流
    I_start = analogRead(SENSE_PIN) * (5.0 / 1023.0) / Rs;

    // 短暂施加 PWM 脉冲
    analogWrite(PWM_PIN_A, 255); // 施加满占空比
    delayMicroseconds(dt * 1e6);
    digitalWrite(PWM_PIN_A, LOW);

    // 读取最终电流
    I_end = analogRead(SENSE_PIN) * (5.0 / 1023.0) / Rs;

    // 计算电感 L = V × dt / ΔI
    deltaI = I_end - I_start;
    if (deltaI > 0) {
        L_est = (Vcc * dt) / deltaI;
        Serial.print("估算电感 L = ");
        Serial.print(L_est * 1e6); // 转换为 µH
        Serial.println(" µH");
    } else {
        Serial.println("测量失败，请检查连接或增大 PWM 时间");
    }

    delay(1000);
}