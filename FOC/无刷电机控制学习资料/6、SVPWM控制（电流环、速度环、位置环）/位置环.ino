/***************************************
功能：位置环 PID 计算
形参：目标机械角度位置、当前机械角度位置、输出目标角速度、积分项、周期
说明：根据位置误差调节机械角速度参考值
***************************************/
float Position_PID_Calc(float target_position, float current_position, float* target_speed, float* I_Sum, float FOC_PERIOD) 
{
  // 计算位置误差
  float error = target_position - current_position;

  // 计算微分项
  float Derivative = Position_PID_D * (error - position_prev_error) / FOC_PERIOD;


  // 计算 PID 输出
  float temp = Position_PID_P * error + *I_Sum + Derivative;

  // 限幅
  *target_speed = (temp > Position_PID_UP_LIMIT) ? Position_PID_UP_LIMIT : (temp < Position_PID_LOW_LIMIT) ? Position_PID_LOW_LIMIT : temp;

  // 计算积分项（防止积分饱和）
  *I_Sum += (Position_PID_I * error - Position_PID_B * (*target_speed - temp)) * FOC_PERIOD;
  if (*I_Sum > Position_PID_I_LIMIT) *I_Sum = Position_PID_I_LIMIT;
  if (*I_Sum < -Position_PID_I_LIMIT) *I_Sum = -Position_PID_I_LIMIT;

  position_prev_error = error; // 更新误差
}