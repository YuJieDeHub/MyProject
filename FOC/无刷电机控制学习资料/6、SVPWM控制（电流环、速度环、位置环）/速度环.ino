/***************************************
功能：扩展卡尔曼滤波
参数：过程噪声process_noise， 测量噪声measurement_noise
***************************************/
void EKF_Update(float ori_temp, float *pre_temp, float* P, float process_noise, float measurement_noise) {
  // 协方差预测：P = P + Q (过程噪声)
  *P += process_noise;
  // 卡尔曼增益计算
  float K = *P / (*P + measurement_noise);  // 卡尔曼增益
  // 更新阶段：用测量值修正估计
  float y = ori_temp - *pre_temp;  // 测量残差
  *pre_temp += K * y;  // 更新电流估计值
  // 更新协方差：P = (1 - K) * P
  *P *= (1 - K);
}

/***************************************
功能：速度环 PID
形参：电流参考、电流反馈、新电流输出、积分累积值、FOC周期
说明：根据电流误差调节电流输出
***************************************/
void Speed_v2_PID_Calc(
    float ref_temp,     //电流参考值：Iq_ref
    float fdb_temp,     //电流采样反馈计算值：Iq_fdb
    float* out_temp,    //新电流输出值：Iq_out
    float* I_Sum,       //积分累积值
    float FOC_PERIOD)   //FOC周期
{
  float error, temp, derivative;
  // 计算误差
  error = ref_temp - fdb_temp;
  
  // 计算微分项
  derivative = Speed_PID_D * (error - prev_error) / FOC_PERIOD;
  prev_error = error; // 更新误差
  
  // PID计算
  temp = Speed_PID_P * error + *I_Sum + derivative;
  // 限制输出范围
  if (temp > Speed_PID_UP_LIMIT){
    *out_temp = Speed_PID_UP_LIMIT;
  }else if (temp < Speed_PID_LOW_LIMIT){
    *out_temp = Speed_PID_LOW_LIMIT;
  }else{
    *out_temp = temp;
  }
  // 更新积分项（防止积分饱和）
  *I_Sum += ((*out_temp - temp) * Current_PI_B + Speed_PID_I * error) * FOC_PERIOD;
  // *I_Sum += Speed_PID_I * error * FOC_PERIOD;
  if (*I_Sum > Speed_PID_I_LIMIT) *I_Sum = Speed_PID_I_LIMIT;
  if (*I_Sum < -Speed_PID_I_LIMIT) *I_Sum = -Speed_PID_I_LIMIT;  
}