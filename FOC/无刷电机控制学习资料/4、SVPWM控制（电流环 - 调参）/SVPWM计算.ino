//周期时间计算
void Delta_T(float* dt, float* last_time)
{
  unsigned long now = micros();
  *dt = (now - *last_time) / 1e6;        // 计算时间间隔 (s)
  *last_time = now;
}

//PARK变换
void Park_Transf(float Ialpha, float Ibeta, float theta, float* Id, float* Iq)
{
  *Id = Ialpha * cos(theta) + Ibeta * sin(theta);       //Id = Iα·cosθ + Iβ·sinθ
  *Iq = - Ialpha * sin(theta) + Ibeta * cos(theta);     //Iq = - Iα·sinθ + Iβ·cosθ
}

//反PARK变换
void Inv_Park_Transf(float Id, float Iq, float theta, float* Ialpha, float* Ibeta)
{
  *Ialpha = Id * cos(theta) - Iq * sin(theta);        //Iα = Id·cosθ - Iq·sinθ
  *Ibeta = Id * sin(theta) + Iq * cos(theta);         //Iβ = Id·sinθ + Iq·cosθ
}

//CLARK变换(等幅值，系数2/3)
void Clark_Transf(float Ia, float Ib, float* Ialpha, float* Ibeta)
{
  *Ialpha = Ia;                           //Iα = Ia
  *Ibeta = (Ia + 2*Ib) * 0.577350269F;    //Iβ = (Ia + 2·Ib)/√3
}

//反CLARK变换(等幅值，系数3/2)
void Inv_Clark_Transf(float Ialpha, float Ibeta, float* Ia, float* Ib, float* Ic)
{
  *Ia = Ialpha;                               //Ia = Iα
  *Ib = (-Ialpha + 1.73205F * Ibeta) * 0.5F;  //Ib = (-Ia + √3·Iβ)/2
  *Ic = (-Ialpha - 1.73205F * Ibeta) * 0.5F;  //Ic = (-Ia - √3·Iβ)/2
}

//SVPWM计算
void SVPWM_Calc(float Valpha, float Vbeta, float Udc, float Tpwm, float* Tcmp1, float* Tcmp2, float* Tcmp3)
{
  int sector;
  float Tcmp1_temp, Tcmp2_temp, Tcmp3_temp, Tx, Ty, f_temp, scale, Ta, Tb, Tc;
  sector = 0;
  Tcmp1_temp = 0.0F;
  Tcmp2_temp = 0.0F;
  Tcmp3_temp = 0.0F;

  if (Vbeta > 0.0F) {
    sector = 1;
  }
  
  if ((1.73205078F * Valpha - Vbeta) / 2.0F > 0.0F) {
    sector += 2;
  }
  
  if ((-1.73205078F * Valpha - Vbeta) / 2.0F > 0.0F) {
    sector += 4;
  }
  
  switch (sector) {
    case 1:
      Tx = (-1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc);
      Ty = (1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc);
      break;
    case 2:
      Tx = (1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc);
      Ty = -(1.73205078F * Vbeta * Tpwm / Udc);
      break;
    case 3:
      Tx = -((-1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc));
      Ty = 1.73205078F * Vbeta * Tpwm / Udc;
      break;
    case 4:
      Tx = -(1.73205078F * Vbeta * Tpwm / Udc);
      Ty = (-1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc);
      break;
    case 5:
      Tx = 1.73205078F * Vbeta * Tpwm / Udc;
      Ty = -((1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc));
      break;
    default:
      Tx = -((1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc));
      Ty = -((-1.5F * Valpha + 0.866025388F * Vbeta) * (Tpwm / Udc));
      break;
  }
  
  f_temp = Tx + Ty;
  if (f_temp > Tpwm) {
    scale = Tpwm / f_temp;    
    Tx *= scale;
    Ty *= scale;
  }
  
  Ta = (Tpwm - (Tx + Ty)) / 4.0F;
  Tb = Tx / 2.0F + Ta;
  Tc = Ty / 2.0F + Tb;
  
  switch (sector) {
    case 1:
      Tcmp1_temp = Tb;
      Tcmp2_temp = Ta;
      Tcmp3_temp = Tc;
      break;
    case 2:
      Tcmp1_temp = Ta;
      Tcmp2_temp = Tc;
      Tcmp3_temp = Tb;
      break;
    case 3:
      Tcmp1_temp = Ta;
      Tcmp2_temp = Tb;
      Tcmp3_temp = Tc;
      break;
    case 4:
      Tcmp1_temp = Tc;
      Tcmp2_temp = Tb;
      Tcmp3_temp = Ta;
      break;
    case 5:
      Tcmp1_temp = Tc;
      Tcmp2_temp = Ta;
      Tcmp3_temp = Tb;
      break;
    case 6:
      Tcmp1_temp = Tb;
      Tcmp2_temp = Tc;
      Tcmp3_temp = Ta;
      break;
  }
  
  *Tcmp1 = Tcmp1_temp;
  *Tcmp2 = Tcmp2_temp;
  *Tcmp3 = Tcmp3_temp;
}
