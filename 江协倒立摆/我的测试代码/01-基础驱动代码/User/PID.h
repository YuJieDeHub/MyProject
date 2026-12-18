#ifndef __PID_H
#define __PID_H

typedef struct {
	float Target;
	float Actual;
	float Out;
	
	float Kp;
	float Ki;
	float Kd;
	
	float Error0;
	float Error1;
	float ErrorInt;
	
	float OutMax;
	float OutMin;
	
	float ErrorIntMax;   // 跟 OutMax 对应，限制 ErrorInt 的最大绝对值
	float ErrorIntSep;   // 误差绝对值小于此值时，允许积分累加；0或负数表示不启用分离
} PID_t;

void PID_Update(PID_t *p);

#endif
