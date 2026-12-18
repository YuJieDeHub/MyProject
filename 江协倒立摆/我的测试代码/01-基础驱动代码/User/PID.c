#include "stm32f10x.h"                  // Device header
#include "PID.h"
#include <math.h>

/**
  * 函    数：PID计算及结构体变量值更新
  * 参    数：PID_t * 指定结构体的地址
  * 返 回 值：无
  */
void PID_Update(PID_t *p)
{
	/*获取本次误差和上次误差*/
	p->Error1 = p->Error0;					//获取上次误差
	p->Error0 = p->Target - p->Actual;		//获取本次误差，目标值减实际值，即为误差值
	
	/*外环误差积分（累加）*/
	/*如果Ki不为0，才进行误差积分，这样做的目的是便于调试*/
	/*因为在调试时，我们可能先把Ki设置为0，这时积分项无作用，误差消除不了，误差积分会积累到很大的值*/
	/*后续一旦Ki不为0，那么因为误差积分已经积累到很大的值了，这就导致积分项疯狂输出，不利于调试*/
	if (p->Ki != 0)					//如果Ki不为0
	{
		// 积分分离判断：如果 ErrorIntSep > 0 且当前误差绝对值 >= 阈值，则不清除积分但也不累加
		if (p->ErrorIntSep > 0 && fabsf(p->Error0) >= p->ErrorIntSep) {
			// 误差太大，积分分离生效：不累加（ErrorInt保持不变）
			// 但注意，如果之前已经累积了较大的积分值，此时仍然可能造成饱和，
			// 因此更好的做法是直接将 ErrorInt 清零，防止旧积分残留。
			p->ErrorInt = 0;   // 强烈建议：大误差时直接清零积分，彻底分离
		} else {
			// 误差较小（或未启用分离），正常累加
			p->ErrorInt += p->Error0;
		}
	}
	else							//否则
	{
		p->ErrorInt = 0;			//误差积分直接归0
	}
	
	if (p->ErrorIntMax > 0) {          // 大于0才启用限幅
		if (p->ErrorInt > p->ErrorIntMax)
			p->ErrorInt = p->ErrorIntMax;
		if (p->ErrorInt < -p->ErrorIntMax)
			p->ErrorInt = -p->ErrorIntMax;
	}
	
	/*PID计算*/
	/*使用位置式PID公式，计算得到输出值*/
	p->Out = p->Kp * p->Error0
		   + p->Ki * p->ErrorInt
		   + p->Kd * (p->Error0 - p->Error1);
	
	/*输出限幅*/
	if (p->Out > p->OutMax) {p->Out = p->OutMax;}	//限制输出值最大为结构体指定的OutMax
	if (p->Out < p->OutMin) {p->Out = p->OutMin;}	//限制输出值最小为结构体指定的OutMin
}
