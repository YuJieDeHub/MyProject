//定时器频率初始化
void Sys_Init()
{
  // **Timer0 (控制 D5, D6)**
  TCCR0A = (TCCR0A & 0b11111100) | 0b01;  // 设置为 Phase Correct PWM (WGM00=1, WGM01=0)
  TCCR0B = (TCCR0B & 0b11110111);         // 确保 WGM02=0
  TCCR0B = (TCCR0B & 0b11111000) | 0x01;  // 设置分频因子为 1 (CS00=1, CS01=0, CS02=0)
  // **Timer1 (控制 D9, D10)**
  TCCR1A = (TCCR1A & 0b11111100) | 0b01;  // 设置为 Phase Correct PWM (WGM10=1, WGM11=0)
  TCCR1B = (TCCR1B & 0b11110111);         // 确保 WGM12=0, WGM13=0
  TCCR1B = (TCCR1B & 0b11111000) | 0x01;  // 设置分频因子为 1 (CS10=1, CS11=0, CS12=0)
  // **Timer2 (控制 D3, D11)**
  TCCR2A = (TCCR2A & 0b11111100) | 0b01;  // 设置为 Phase Correct PWM (WGM20=1, WGM21=0)
  TCCR2B = (TCCR2B & 0b11110111);         // 确保 WGM22=0
  TCCR2B = (TCCR2B & 0b11111000) | 0x01;  // 设置分频因子为 1 (CS20=1, CS21=0, CS22=0)
}

// 解析串口输入并更新 PID 参数
void updatePIDFromSerial(float *Kp, float *Ki, float *Kd, float *Ref) 
{
    if (Serial.available() > 0) {
        String input = Serial.readStringUntil('\n');  // 读取串口输入直到换行符
        input.trim();  // 移除前后空格

        // 解析输入
        char type = input.charAt(0);  // 获取首字符
        String valueStr = input.substring(1);  // 获取数值部分
        float newValue = valueStr.toFloat();  // 转换为浮点数

        // 只有当输入有效时才更新参数
        if (newValue != 0.0 || valueStr == "0") {
            switch (type) {
                case 'P':  // 设置 Kp
                    *Kp = newValue;
                    Serial.print("Kp 更新");
                    break;
                case 'I':  // 设置 Ki
                    *Ki = newValue;
                    Serial.print("Ki 更新");
                    break;
                case 'D':  // 设置 Kd
                    *Kd = newValue;
                    Serial.print("Kd 更新");
                    break;
                case 'R':  // 设置 Speed_Ref（速度参考值）
                    *Ref = newValue;
                    Serial.print("REF 更新");
                    break;
                default:
                    Serial.println("无效输入");
                    break;
            }
        }
    }
}