/***************************************
功能：电流采样 + 扩展卡尔曼滤波
采样参数：INA240A2(增益50V/V); 采样电阻10mΩ; 参考电压Vref=2.5V;
EKF滤波参数：预测协方差P;  卡尔曼增益K; 过程噪声ProcessNoise; 测量噪声MeasurementNoise;
***************************************/
void Current_calc_EKF(float Va, float Vb, float* current_a, float* current_b, float* Pa, float* Pb, float process_noise, float measurement_noise)
{
  // 预计算缩放因子，提高计算效率
  float scaleFactor = 5.0F / ((float)ADC_MAX * Rs * G);
  float Vref_Factor = VREF / (Rs * G);  
  // 计算电流值，避免多次浮点除法
  float Current_a_Ori = (Va * scaleFactor) - Vref_Factor;
  float Current_b_Ori = ((Vb * scaleFactor) - Vref_Factor) / 1.455F;
  // 预测协方差更新
  *Pa += process_noise;
  *Pb += process_noise;
  // 计算卡尔曼增益，避免除数过小引起的计算误差
  float denom_a = *Pa + measurement_noise;
  float denom_b = *Pb + measurement_noise;
  denom_a = (denom_a < 1e-6F) ? 1e-6F : denom_a;
  denom_b = (denom_b < 1e-6F) ? 1e-6F : denom_b;
  // 卡尔曼增益计算
  float Ka = *Pa / denom_a;  // A相卡尔曼增益
  float Kb = *Pb / denom_b;  // B相卡尔曼增益
  // 更新阶段：用测量值修正估计
  float ya = Current_a_Ori - *current_a;  // A相测量残差
  float yb = Current_b_Ori - *current_b;  // B相测量残差
  // 更新估算电流
  *current_a += Ka * ya;  // 更新A相电流估计值
  *current_b += Kb * yb;  // 更新B相电流估计值
  // 更新协方差：P = (1 - K) * P
  float one_minus_Ka = 1.0F - Ka;
  float one_minus_Kb = 1.0F - Kb;
  *Pa *= one_minus_Ka;
  *Pb *= one_minus_Kb;
}

/***************************************
功能：计算dq轴电压方程
参数：无刷电机参数、dq电流反馈、电角速度、dq轴电压
***************************************/
void ComputeSteadyStateVoltage(float R, float L, float f, float Ke, float vd, float vq, float theta, float omega, float* ud, float* uq) {
  // 计算 d 轴电压
  *ud = vd - omega * L * Iq_fdb + omega * Ke * cos(theta);                //d轴电压：ud = Rs·Id - We·Lq·Iq + Ke·We·cosθ
  // 计算 q 轴电压
  *uq = vq + omega * L * Id_fdb + omega * f + omega * Ke * sin(theta);    //q轴电压：uq = Rs·Iq + We·Ld·Id + We·φf + Ke·We·sinθ
}

/***************************************
功能：电流环PID
形参：电流参考、电流反馈、新电流输出、积分累积值、FOC周期
说明：根据电流误差调节电流输出
***************************************/
void Current_PID_Calc(float ref_temp, float fdb_temp, float* out_temp, float PI_Kp, float PI_Ki, float* I_Sum, float FOC_PERIOD)
{
  float error, temp;
  // 计算误差
  error = ref_temp - fdb_temp;
  // PID计算
  temp = PI_Kp * error + *I_Sum;
  // 限制输出范围
  if (temp > Current_Max_Output){
    *out_temp = Current_Max_Output;
  }else if (temp < Current_Min_Output){
    *out_temp = Current_Min_Output;
  }else{
    *out_temp = temp;
  }
  // 更新积分项
  *I_Sum += ((*out_temp - temp) * Current_PI_B + PI_Ki * error) * FOC_PERIOD;
  if (*I_Sum > Current_PID_I_LIMIT) *I_Sum = Current_PID_I_LIMIT;
  if (*I_Sum < -Current_PID_I_LIMIT) *I_Sum = -Current_PID_I_LIMIT;  
}
