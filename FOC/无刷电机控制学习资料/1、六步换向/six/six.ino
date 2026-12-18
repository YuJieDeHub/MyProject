#define IN1 9  
#define IN2 10
#define IN3 11
#define EN 8
int stepIndex = 0;
int dTime = 100;

const int stepTable[6][3] = {
  {HIGH, LOW, LOW},  // Step 1：100
  {HIGH, HIGH, LOW}, // Step 2：110
  {LOW, HIGH, LOW},  // Step 3：010
  {LOW, HIGH, HIGH}, // Step 4：011
  {LOW, LOW, HIGH},  // Step 5：001
  {HIGH, LOW, HIGH}  // Step 6：101
};

void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(EN, OUTPUT);
  digitalWrite(EN, HIGH);
}

void loop() {
  if (Serial.available() > 0) {
    String input = Serial.readStringUntil('\n');  // 读取串口输入直到换行符
    input.trim();  // 移除前后空格
    int t = input.toFloat();  // 转换为浮点数
    if (t != 0.0 || input == "0") {  // 确保输入有效
      dTime = t;    
    }
  }

  digitalWrite(IN1, stepTable[stepIndex][0]);
  digitalWrite(IN2, stepTable[stepIndex][1]);
  digitalWrite(IN3, stepTable[stepIndex][2]);

  stepIndex = (stepIndex + 1) % 6;  // 循环六步换向
  delay(dTime);  // 控制换向速度

  Serial.print("d: ");
  Serial.print(digitalRead(IN1));
  Serial.print(", ");
  Serial.print(digitalRead(IN2)+3);
  Serial.print(", ");
  Serial.println(digitalRead(IN3)+6);

}
