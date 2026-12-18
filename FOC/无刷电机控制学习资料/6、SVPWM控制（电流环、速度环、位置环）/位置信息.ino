/***************************************
功能：AS5600角度信息读取
说明：IIC通信读取AS5600信息，0 - 4095
***************************************/
uint16_t AS5600_RawAngle() {
  Wire.beginTransmission(AS5600_I2C_ADDR);
  Wire.write(RAW_ANGLE_HIGH);  // 发送寄存器地址
  Wire.endTransmission(false); // 发送结束，但不释放 I²C 总线（Repeated Start）

  Wire.requestFrom(AS5600_I2C_ADDR, 2); // 请求读取 2 个字节
  if (Wire.available() < 2) return 0; // 读取失败时返回 0

  uint8_t highByte = Wire.read(); // 读取高 8 位
  uint8_t lowByte  = Wire.read(); // 读取低 8 位（仅低 4 位有效）

  return ((highByte << 8) | lowByte) & 0x0FFF; // 只保留低 12 位
}

/***************************************
功能：机械角度计算（单圈）
形参：当前机械角度值、上一周期机械角度值、dt、机械角速度
说明：通过AS5600读取角度，并计算机械角速度
***************************************/
void Angle(float read_angle, float* angle,float* angle_total, int* turns)
{
  static float prev_angle = 0;  // 记录上次角度
  float delta_angle;
  // 计算当前角度（转换为 0~2π）
  *angle = (read_angle - theta_m0) * _2PI_4095 ;
  // 计算角度增量
  delta_angle = *angle - prev_angle; 
  // 处理跨零点的情况
  if (delta_angle > PI) {  
    // 逆时针旋转，跨越 2π → 0
    (*turns)--;
  } else if (delta_angle < -PI) {  
    // 顺时针旋转，跨越 0 → 2π
    (*turns)++;
  }

  // 计算累计角度
  prev_angle = *angle;
  *angle_total = (*turns) * _2PI + *angle;
}
/***************************************
功能：机械角度计算（多圈累计）
形参：当前机械角度值、上一周期机械角度值、dt、机械角速度
说明：通过AS5600读取角度，并计算机械角速度
***************************************/
void Angle_Turn(float read_angle, float* angle, int* turns)
{
  *angle = (read_angle - theta_m0) * _2PI_4095 ;      // 转换为0-2π
  // 处理角度突变问题（跨越 0 和 2π 边界时修正）
  while (*angle >=  _2PI) *angle -= _2PI;   // 处理 2π -> 0 突变
  while (*angle < 0) *angle += _2PI;        // 处理 0 -> 2π 突变  
}
/***************************************
功能：电角度计算
形参：当前机械角度值、机械角速度、dt、电角度
说明：通过AS5600读取机械角度，并计算电角速度
***************************************/
void Theta_E(float angle, float *theta_e)
{
  *theta_e = POLE_PAIRS * angle;              // 计算电角度
  while (*theta_e >= _2PI) *theta_e -= _2PI;  // 归一化电角度到 0 ~ 2π
  while (*theta_e < 0) *theta_e += _2PI;
}

/***************************************
功能：角速度计算
形参：当前机度值、上一周期角度值、角速度、dt
说明：通过AS5600读取角度，并计算角速度
***************************************/
void AngleSpeed(float angle, float* last_angle, float* angle_Speed, float dt)
{
  // 计算角度变化
  float dAngle = (angle - *last_angle);   // 计算机械角度差
  *last_angle = angle;
  // 处理角度突变问题（跨越 0 和 2π 边界时修正）
  if (dAngle >  PI) dAngle -= _2PI;       // 处理 2π -> 0 突变
  if (dAngle < -PI) dAngle += _2PI;       // 处理 0 -> 2π 突变  
  // 计算角速度（单位 rad/s）
  *angle_Speed = dAngle / dt;
}