// 光流传感器 PMW3901 (Optical Flow)
// 依赖库: Bitcraze_PMW3901

#include <Bitcraze_PMW3901.h>
#include <SPI.h>

const int PMW3901_CS = 25; // 光流传感器的独立片选引脚，根据实施计划配置为GPIO 25

// 初始化光流传感器对象
Bitcraze_PMW3901 flow(PMW3901_CS);

bool flowInitialized = false;

// 业务意图：初始化光流传感器并在控制台输出状态
void setupFlow() {
	print("Setup Flow (PMW3901)\n");
	if (!flow.begin()) {
		print("  PMW3901 init failed!\n");
		flowInitialized = false;
	} else {
		print("  PMW3901 initialized OK\n");
		flowInitialized = true;
	}
}

// 业务意图：调试命令，持续输出10秒光流数据以供校准和方向确认
void testFlow() {
	if (!flowInitialized) {
		print("Error: Optical flow not initialized. Check wiring and library.\n");
		return;
	}
	
	print("=== 光流测试模式 (持续10秒) ===\n");
	float startTime = t;
	int16_t deltaX, deltaY;
	
	// 持续10秒输出数据
	while (t - startTime < 10.0) {
		// 读取光流位移数据
		flow.readMotionCount(&deltaX, &deltaY);
		
		print("Flow: X = %d, Y = %d\n", deltaX, deltaY);
		
		// 使用项目原生的 pause 函数，它内部已经完美处理了所有串口、WebRC、Mavlink的回调
		// pause(0.1) 相当于等待 0.1 秒，这样不仅控制了 10Hz 的打印频率，还不会卡死网页请求
		pause(0.1);
	}
	print("=== 光流测试结束 ===\n");
}
