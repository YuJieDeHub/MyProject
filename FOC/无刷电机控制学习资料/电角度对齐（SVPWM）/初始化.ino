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


