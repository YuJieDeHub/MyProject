// 激光测距传感器 VL53L1X (Lidar)
// 依赖库: VL53L1X (by Pololu)

#include <Wire.h>
#include <VL53L1X.h>

#include <VL53L1X.h>

VL53L1X lidar;
bool lidarInitialized = false;
float lidarGroundOffset = 0.0f; // mm

// 业务意图：初始化激光测距传感器并在控制台输出状态
void setupLidar() {
	print("Setup Lidar (VL53L1X)\n");
	// 初始化 I2C，标准 ESP32 默认为 SDA=21, SCL=22
	Wire.begin();
	Wire.setClock(400000); // 400kHz I2C 速率以保证读取速度
	Wire.setTimeout(150); // 设置 150ms 超时，防止因未接传感器导致死锁重启
	
	if (!lidar.init()) {
		print("  VL53L1X init failed! (Sensor missing?)\n");
		lidarInitialized = false;
	} else {
		lidar.setTimeout(500);
		// 配置为长距离测量模式，并启动连续测量（50ms周期）
		lidar.setDistanceMode(VL53L1X::Long);
		lidar.setMeasurementTimingBudget(50000);
		lidar.startContinuous(50);
		print("  VL53L1X initialized OK\n");
		lidarInitialized = true;
	}
}

// 业务意图：调试命令，持续输出10秒激光数据以供测距确认
void testLidar() {
	if (!lidarInitialized) {
		print("Error: Lidar not initialized. Check wiring (SDA=21, SCL=22) and library.\n");
		return;
	}
	
	print("=== 激光测试模式 (持续10秒) ===\n");
	float startTime = t;
	
	// 持续10秒输出数据
	while (t - startTime < 10.0) {
		lidar.read();
		
		if (lidar.timeoutOccurred()) {
			print("Lidar: TIMEOUT (Sensor error)\n");
		} else {
			// 距离数据（毫米）
			uint16_t distance = lidar.ranging_data.range_mm;
			print("Lidar: Distance = %u mm\n", distance);
		}
		
		// 使用原生 pause 控制 10Hz 输出频率，且保障 WebRC 不断连
		pause(0.1);
	}
	print("=== 激光测试结束 ===\n");
}
