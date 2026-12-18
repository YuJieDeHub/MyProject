// 基于陀螺仪和加速度计的姿态计算
// Attitude estimation from gyro and accelerometer

#include "quaternion.h"
#include "vector.h"
#include "lpf.h"
#include "util.h"
#include <VL53L1X.h>
#include <Bitcraze_PMW3901.h>

float twoKp = 0.5f;     // Mahony 比例项增益 (2 * Kp)
float twoKi = 0.001f;   // Mahony 积分项增益 (2 * Ki)
Vector integralFB(0.0f, 0.0f, 0.0f); // 积分误差累积

// applyLevel has been removed to fix attitude estimation defects

extern float controlRoll, controlPitch; // 飞手摇杆输入，定义于 CF-Drone.ino
LowPassFilter<Vector> ratesFilter(0.2); // cutoff frequency ~ 40 Hz

void estimate() {
	applyMahonyAHRS();
	estimatePosition();
}

// 2D 卡尔曼滤波参数 (Z轴定高)
float kalmanQz = 0.001f;   // 位置过程噪声方差
float kalmanQvz = 0.01f;   // 速度过程噪声方差
float kalmanR = 0.01f;     // 激光雷达测量噪声方差 (假设误差~10cm)
float kalmanGate = 9.0f;   // 异常跳变拒绝门限 (马氏距离平方，9 相当于 3倍标准差)

// 2D 卡尔曼协方差矩阵 P (2x2)
float kalmanP00 = 1.0f, kalmanP01 = 0.0f;
float kalmanP10 = 0.0f, kalmanP11 = 1.0f;

// 互补滤波参数 (XY轴光流)
float estXYKp = 2.0f; // 光流修正水平速度的增益
float estZLeak = 0.5f; // 垂直速度积分泄漏系数 (drag coefficient, 1/s)
float estXYLeak = 0.5f; // XY轴速度积分泄漏系数 (drag coefficient, 1/s)

// 位置与速度状态 (世界坐标系)
float estimatedAltitude = 0.0f; // m
float estimatedVelocityZ = 0.0f; // m/s
float estimatedVelocityX = 0.0f; // m/s
float estimatedVelocityY = 0.0f; // m/s

uint32_t lastAltitudeUpdate = 0;
uint32_t lastFlowUpdate = 0;
float accWeight = 0.01f; // 保留供 parameters.ino 使用
float levelGateThreshold = 0.8f; // 保留供 parameters.ino 使用
float levelBiasGain = 0.0f; // 保留供 parameters.ino 使用

extern VL53L1X lidar;
extern bool lidarInitialized;
extern float lidarGroundOffset; // mm
extern Bitcraze_PMW3901 flow;
extern bool flowInitialized;

void estimatePosition() {
	extern bool landed;
	if (landed) {
		estimatedAltitude = 0.0f;
		estimatedVelocityZ = 0.0f;
		estimatedVelocityX = 0.0f;
		estimatedVelocityY = 0.0f;
		// 起飞前重置卡尔曼协方差，确保初始拥有足够的信任度（允许起飞阶段接纳大的高度变化）
		kalmanP00 = 1.0f; kalmanP01 = 0.0f; 
		kalmanP10 = 0.0f; kalmanP11 = 1.0f;
		
		lastAltitudeUpdate = micros();
		lastFlowUpdate = micros();
		return;
	}

	uint32_t t = micros();
	float dt = (t - lastAltitudeUpdate) / 1000000.0f;
	lastAltitudeUpdate = t;

	// 1. 卡尔曼预测步 (Prediction)
	// 致命Bug修正：原代码使用 rotateVector 会调用 conjugateInversed（即世界系转机体系），
	// 导致原本在机体系下的 acc 被错误地反向旋转，倾斜时会产生巨大的虚假水平和垂直加速度！
	// 必须使用 conjugate() 将机体系转为世界系。
	Vector accWorld = attitude.conjugate(acc);
	float accZ = accWorld.z - ONE_G; 

	// 状态预测 (Z轴)
	estimatedVelocityZ += accZ * dt;
	estimatedAltitude += estimatedVelocityZ * dt;
	estimatedVelocityZ *= (1.0f - estZLeak * dt); // 类似空气阻力模型，用于限制速度发散

	// 状态预测 (XY轴：解耦出光流外)
	float accX = accWorld.x;
	float accY = accWorld.y;
	estimatedVelocityX += accX * dt;
	estimatedVelocityY += accY * dt;
	estimatedVelocityX *= (1.0f - estXYLeak * dt); // 应用泄露因子，无光流时逐渐归零
	estimatedVelocityY *= (1.0f - estXYLeak * dt);

	// 协方差预测传播: P = F*P*F' + Q
	// 状态转移矩阵 F = [1, dt; 0, 1]
	float P00_temp = kalmanP00 + dt * (kalmanP10 + kalmanP01 + dt * kalmanP11) + kalmanQz;
	float P01_temp = kalmanP01 + dt * kalmanP11;
	float P10_temp = kalmanP10 + dt * kalmanP11;
	float P11_temp = kalmanP11 + kalmanQvz;

	kalmanP00 = P00_temp;
	kalmanP01 = P01_temp;
	kalmanP10 = P10_temp;
	kalmanP11 = P11_temp;

	// 2. 卡尔曼更新步 (Update) & 异常值门控
	if (lidarInitialized && lidar.dataReady()) {
		lidar.read(false); // 非阻塞读取
		if (!lidar.timeoutOccurred()) {
			float measuredAltMm = lidar.ranging_data.range_mm - lidarGroundOffset;
			if (measuredAltMm < 0) measuredAltMm = 0;
			
			// 倾斜补偿
			float upActualZ = Quaternion::rotateVector(Vector(0, 0, 1), attitude).z;
			float measuredAlt = (measuredAltMm / 1000.0f) * upActualZ;

			// 计算创新(残差)和新息协方差
			float innovation = measuredAlt - estimatedAltitude;
			float S = kalmanP00 + kalmanR; // 观测模型 H = [1, 0]，所以 H*P*H' = P00
			float mahalanobis2 = (innovation * innovation) / S; // 马氏距离平方

			if (mahalanobis2 < kalmanGate) {
				// 接受数据，计算卡尔曼增益 K = P * H' / S
				float K0 = kalmanP00 / S;
				float K1 = kalmanP10 / S;

				// 状态更新
				estimatedAltitude += K0 * innovation;
				estimatedVelocityZ += K1 * innovation;

				// 协方差更新 P = (I - K*H) * P
				// I - K*H = [1-K0, 0 ; -K1, 1]
				float P00_new = (1.0f - K0) * kalmanP00;
				float P01_new = (1.0f - K0) * kalmanP01;
				float P10_new = -K1 * kalmanP00 + kalmanP10;
				float P11_new = -K1 * kalmanP01 + kalmanP11;

				kalmanP00 = P00_new;
				kalmanP01 = P01_new;
				kalmanP10 = P10_new;
				kalmanP11 = P11_new;
			} 
			// 否则：遇到异常跳变（障碍物/跌落），触发门控保护！
			// 什么都不做，只凭 IMU 预测继续飞行。
			// kalmanP 矩阵的不确定性会在下一次预测步中不断变大，
			// 最终 S 增大导致 mahalanobis2 < kalmanGate，自动接纳新高度！
		}
	}

	// 3. 光流修正 (水平速度)
	if (flowInitialized) {
		int16_t deltaX, deltaY;
		flow.readMotionCount(&deltaX, &deltaY);
		
		float flowDt = (t - lastFlowUpdate) / 1000000.0f;
		if (flowDt > 0.005f) {
			// 结合实际高度计算物理速度 (像素移位 * 比例系数 * 绝对高度 / dt)
			// 参考 Crazyflie 开源飞控：PMW3901 输出的是 1/10 像素级别的偏移量！
			// scale = (0.1 * 2 * sin(42/2)) / 35 = 0.002048
			float flowScale = 0.00205f;
			float h = (estimatedAltitude > 0.05f) ? estimatedAltitude : 0.05f;
			// 修正光流传感器的物理安装方向：
			// 实测：往前平移 deltaY 为负，往左平移 deltaX 为负
			// 映射：期望前方为 +X，左方为 +Y，所以做映射 deltaX_new = -deltaY, deltaY_new = -deltaX
			float flowVx = ((float)(-deltaY) * flowScale * h) / flowDt;
			float flowVy = ((float)(-deltaX) * flowScale * h) / flowDt;

			// 用陀螺仪数据补偿机身旋转带来的假位移
			// 修正Bug：物理几何上 V = w * h，倍率必须是 1.0，原代码 0.5 导致补偿不足，且由于之前 flowScale 极小，此项曾反向主导了速度估计引发剧烈震荡
			flowVx += rates.y * h; 
			flowVy -= rates.x * h;

			// 预测步已移至循环外，保证无光流时也有基础积分和泄露

			// 光流速度（机体坐标系）根据当前偏航角旋转到世界坐标系
			float yaw = attitude.getYaw();
			float cosyaw = cos(yaw);
			float sinyaw = sin(yaw);
			float flowWorldVx = flowVx * cosyaw - flowVy * sinyaw;
			float flowWorldVy = flowVx * sinyaw + flowVy * cosyaw;

			// 更新步: 使用旋转后的光流世界坐标系速度进行互补滤波修正
			float errX = flowWorldVx - estimatedVelocityX;
			float errY = flowWorldVy - estimatedVelocityY;

			estimatedVelocityX += errX * estXYKp * dt;
			estimatedVelocityY += errY * estXYKp * dt;
			lastFlowUpdate = t;
		}
	}
}

void applyMahonyAHRS() {
	float accNorm = acc.norm();
	landed = !motorsActive() && abs(accNorm - ONE_G) < ONE_G * 0.1f;

	Vector halfex(0.0f, 0.0f, 0.0f);

	if (accNorm > 0.01f) {
		Vector accNormalized = acc / accNorm;
		
		// 机体坐标系下的 "上" 向量（即估计的重力方向）
		Vector halfvz = Quaternion::rotateVector(Vector(0, 0, 1), attitude);
		
		// 误差：测量到的加速度与估计的重力方向的叉乘
		halfex = Vector::cross(accNormalized, halfvz);
		
		// 动态权重（剧烈机动时减弱修正）
		// 致命Bug修正：原代码阈值 0.2G 太小，飞行时的常规震动会轻易超过，导致飞控在整个飞行过程中完全丢弃加速度计（变成纯陀螺仪积分）。
		// 这会导致姿态随时间逐渐漂移（一直朝着一个方向偏），最终超过位置控制器的纠正极限而侧翻！放宽到 1.0G。
		float weight = 1.0f;
		float accError = abs(accNorm - ONE_G);
		if (accError > ONE_G * 1.0f) {
			weight = 0.0f;
		} else {
			weight *= (1.0f - accError / (ONE_G * 1.0f));
		}
		
		halfex = halfex * weight;
	}

	// 积分误差补偿 (防止积分饱和)
	if (twoKi > 0.0f) {
		integralFB += halfex * (twoKi * dt);
	} else {
		integralFB = Vector(0.0f, 0.0f, 0.0f);
	}

	// 比例补偿 + 积分补偿
	Vector correctedGyro = gyro + integralFB + halfex * twoKp;

	rates = ratesFilter.update(correctedGyro);

	// 积分更新四元数 (使用未经过低通滤波的瞬时数据，彻底消除姿态解算相位延迟)
	attitude = Quaternion::rotate(attitude, Quaternion::fromRotationVector(correctedGyro * dt));
}
