#include <Wire.h>
#include <VL53L1X.h> // 必须在 Arduino 库管理器中安装 Pololu 提供的 "VL53L1X" 库

// ---------------------------------------------------------
// VL53L1X 激光测距传感器独立测试代码
// 
// 引脚接线说明 (基于 CF-Drone 默认 ESP32 配置中的空闲引脚)：
// 3V3 -> 3.3V 
// GND -> GND
// SCL -> GPIO 22 (ESP32 标准 I2C SCL，CF-Drone 中目前未使用)
// SDA -> GPIO 21 (ESP32 标准 I2C SDA，CF-Drone 中目前未使用)
// 
// 业务意图：
// VL53L1X 是基于 I2C 协议通信的传感器。虽然您提到可使用 SPI 引脚，
// 但由于飞控中 SPI 常被 IMU（姿态传感器）或 PMW3901（光流）占用，
// 混用 I2C 和硬件 SPI 引脚容易引发总线冲突，且接线不便。
// 因此强烈推荐直接使用 ESP32 默认且在您飞控板中完全空闲的 21 和 22 引脚。
// ---------------------------------------------------------

// 实例化激光传感器对象
VL53L1X sensor;

void setup() {
  // 初始化串口通讯，波特率设为 115200，便于在电脑端接收和查看数据
  Serial.begin(115200);
  
  // 延时等待串口建立连接
  delay(1000); 
  
  Serial.println("======================================");
  Serial.println("  VL53L1X 激光测距传感器测试程序启动  ");
  Serial.println("======================================");
  
  // 初始化 I2C 总线，明确指定 SDA=21, SCL=22
  // 提示：如果您确实想复用 SPI 引脚充当 I2C 引脚（例如 SDA=23, SCL=18），请修改此处数字
  Wire.begin(21, 22); 
  
  // 将 I2C 时钟频率提高至 400 kHz，以保障快速、低延迟的数据传输
  Wire.setClock(400000);

  Serial.println("正在初始化传感器...");
  
  // 设定传感器 I2C 通信超时时间为 500 毫秒，防止因断线导致程序死锁
  sensor.setTimeout(500);
  
  // 启动并校验传感器初始化
  if (!sensor.init()) {
    Serial.println("[错误] 初始化失败！请检查以下事项：");
    Serial.println(" 1. 杜邦线是否松动或接错");
    Serial.println(" 2. 确认模块的 3V3 接入了 3.3V 而非 5V");
    Serial.println(" 3. 确认 SDA 接 21 引脚，SCL 接 22 引脚");
    
    // 初始化失败则进入死循环
    while (1) {
      delay(100);
    }
  }
  
  Serial.println("[成功] 初始化完成！");
  Serial.println("--------------------------------------");

  // 配置测距模式为长距离模式 (Long)
  // 短距离模式 (Short) 测量更快更稳但距离短；长距离模式 (Long) 在黑暗环境中可达 4 米
  sensor.setDistanceMode(VL53L1X::Long);
  
  // 配置测量时间预算（单位：微秒）。
  // 设定为 50000 微秒（即 50 毫秒）。时间越长，测量结果越稳定精准。
  sensor.setMeasurementTimingBudget(50000);

  // 开启连续测距模式，传入参数为测量间隔（单位：毫秒）
  // 间隔时间应大于等于设定的测量时间预算（50 毫秒）
  sensor.startContinuous(50);
}

void loop() {
  // 核心逻辑：从传感器寄存器中读取当前的距离值，单位为毫米 (mm)
  uint16_t distance = sensor.read();
  
  // 将读取到的距离数据打印到 Arduino IDE 的串口监视器
  Serial.print("当前距离: ");
  Serial.print(distance);
  Serial.print(" 毫米 (mm)");
  
  // 校验在读取过程中是否发生了 I2C 通信超时
  if (sensor.timeoutOccurred()) { 
    Serial.print(" [警告: 读取数据超时，请检查接线]"); 
  }
  
  Serial.println(); // 打印换行符
  
  // 延时 100 毫秒，限制数据输出速率约为 10Hz，方便肉眼观察
  // 注意：在实际无人机系统的控制循环（PID 运算）中，不应使用 delay() 阻塞系统
  delay(100);
}
