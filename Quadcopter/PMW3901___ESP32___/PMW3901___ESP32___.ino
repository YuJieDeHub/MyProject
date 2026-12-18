#include <SPI.h>
#include "Bitcraze_PMW3901.h" // 引入第三方光流传感器库

// ---------------------------------------------------------
// PMW3901 光流传感器单独测试代码
// 引脚接线说明 (基于标准 ESP32)：
// 3V3 -> 3.3V
// GND -> GND
// MOS(MOSI) -> GPIO 23
// MIS(MISO) -> GPIO 19
// CLK(SCK)  -> GPIO 18
// CS(片选)  -> GPIO 25 (此引脚可修改)
// RST、MOT、VRE 悬空不接
// ---------------------------------------------------------

// 定义片选引脚，使用之前建议的 GPIO 25
const int CS_PIN = 25;

// 创建光流传感器对象实例
Bitcraze_PMW3901 flow(CS_PIN);

void setup() {
  // 初始化硬件串口通讯，波特率设置为115200，用于在电脑端查看打印信息
  Serial.begin(115200);
  
  // 等待串口稳定
  delay(1000); 
  
  Serial.println("======================================");
  Serial.println("  PMW3901 光流传感器测试程序启动  ");
  Serial.println("======================================");
  Serial.println("正在初始化传感器...");
  
  // 初始化传感器
  // flow.begin() 内部会自动使用默认的硬件 SPI 引脚 (MOSI=23, MISO=19, SCK=18)
  if (!flow.begin()) {
    Serial.println("[错误] 初始化失败！请检查以下事项：");
    Serial.println(" 1. 杜邦线连线是否松动或接错");
    Serial.println(" 2. 确认模块的 3V3 接入了 3.3V，而非 5V");
    Serial.println(" 3. 确认 MOS(23), MIS(19), CLK(18), CS(25) 引脚对应无误");
    
    // 如果初始化失败，程序进入死循环，不再往下执行
    while (1) {
      delay(100);
    }
  }
  
  Serial.println("[成功] 初始化完成！开始读取数据...");
  Serial.println("--------------------------------------");
}

void loop() {
  // 定义两个 16 位有符号整型变量，用于存储 X 轴和 Y 轴的像素位移量
  // 必须使用有符号整数，因为移动方向分正负
  int16_t deltaX, deltaY;
  
  // 核心逻辑：从传感器读取最新的像素位移数据
  // 该函数会将底层的 SPI 寄存器数据读取出来，并存入我们传入的变量地址中
  flow.readMotionCount(&deltaX, &deltaY);
  
  // 完全移除所有的串口打印和延时，以保证最高性能运行
}
