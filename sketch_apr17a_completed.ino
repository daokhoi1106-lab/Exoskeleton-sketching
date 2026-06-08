/*vcc = 3.3v
gnd = gnd
clk = IO22
DT = IO23
SW = IO21*/

//Thêm vào thư viện
#include "BluetoothSerial.h"
#include "AiEsp32RotaryEncoder.h"
#include "Arduino.h"

//Định nghĩa pin nào của encoder gắn với pin nào của esp
#define ROTARY_DT_PIN 23
#define ROTARY_CLK_PIN 22
#define ROTARY_SW_PIN 21
#define ROTARY_VCC_PIN -1
#define ROTARY_STEPS 4

//Định nghĩa và đặt điều kiện của biến
const float pulsesPerRevolution = 20.0; 
unsigned long startTime = 0; 
float averageVelocity = 0;
bool isMeasuring = false; 

//Định nghĩa đường truyền bluetooth
BluetoothSerial SerialBT;

AiEsp32RotaryEncoder rotaryEncoder = AiEsp32RotaryEncoder(ROTARY_DT_PIN, ROTARY_CLK_PIN, ROTARY_SW_PIN, ROTARY_VCC_PIN, ROTARY_STEPS);

//Định nghĩa vị trí của encoder cho esp + xác định ưu tiên của encoder là đọc thông số góc
void IRAM_ATTR readEncoderISR() {
    rotaryEncoder.readEncoder_ISR();
}

//Lệnh show thông tin qua bluetooth
void broadcast(String message) {
    Serial.println(message);   //Show trên máy tính qua dây USB
    SerialBT.println(message); //Show trên máy tính qua bluetooth
}

//Set up chính
void setup() {
    Serial.begin(115200);

    // Khởi động bluetooth
    // Tên của bluetooth trên setting máy tính
    if(!SerialBT.begin("ESP32_Smoke")){
        Serial.println("Bluetooth error!");
    } else {
        Serial.println("Bluetooth Ready! Pair with 'ESP32_Rehab_Classic' on Windows.");
    }

    // Khởi động esp
    rotaryEncoder.begin();
    rotaryEncoder.setup(readEncoderISR);
    //Đặt giới hạn cao cho việc quay encoder nhiều lần, có thể bỏ đi do khớp khối cx không quay được nhiều
    rotaryEncoder.setBoundaries(-10000, 10000, false); 
    rotaryEncoder.disableAcceleration(); 

    //Khởi động bộ đếm thời gian
    startTime = millis(); 
}


// MAIN LOOP
void loop() {
    rotary_loop();
    delay(15); // Ổn định bluetooth
}

// Code chức năng encoder
void rotary_loop() {
    if (rotaryEncoder.encoderChanged()) {
        if (!isMeasuring) {
            startTime = millis();
            isMeasuring = true;
            broadcast(">>> Chuyển động bắt đầu <<<");
        }
        
        long currentCount = rotaryEncoder.readEncoder();
        float degrees = (currentCount % (long)pulsesPerRevolution) * (360.0 / pulsesPerRevolution);
        if (degrees < 0) degrees += 360;

        // Gửi thông tin
        broadcast("Góc: " + String(degrees, 1) + "°");
    }
    //Check xem nút được bấm chưa
    if (rotaryEncoder.isEncoderButtonClicked()) {
        rotary_onButtonClick();
    }
}

void rotary_onButtonClick() {
    static unsigned long lastTimePressed = 0;
    //Debouncing tránh nhiễu nút bấm
    if (millis() - lastTimePressed < 500) return;
    lastTimePressed = millis();

    //Đọc thời gian kết thúc
    if (isMeasuring) {
        unsigned long endTime = millis();
        long finalCount = rotaryEncoder.readEncoder();
        float timeElapsed = (endTime - startTime) / 1000.0; 
        float totalDegrees = finalCount * (360.0 / pulsesPerRevolution); //thời gian giữa end và start time

        //Vận tốc góc trung bình
        if (timeElapsed > 0) {
            averageVelocity = totalDegrees / timeElapsed;
        }

        //Định nghĩa đầu ra
        String summary = "\n--- Kết luận ---\n";
        summary += "Thời gian di chuyển: " + String(timeElapsed, 1) + "s\n";
        summary += "Góc quay: " + String(totalDegrees, 1) + "°\n";
        summary += "Vận tốc góc trung bình: " + String(averageVelocity, 1) + "°/s\n";
        broadcast(summary);
    } else {
        broadcast("Không có chuyển động.");
    }

    //Bấm nút reset hệ thống
    rotaryEncoder.setEncoderValue(0); 
    isMeasuring = false; 
    broadcast("--- Reset hệ thống ---\n");
}