#include <Keypad.h>
#include <HX711.h>

// --- 1. 키패드 설정 ---
const byte ROWS = 4;
const byte COLS = 4;

char hexaKeys[ROWS][COLS] = {
    {'9', '6', '3', '#'},
    {'8', '5', '2', '0'},
    {'7', '4', '1', '*'},
    {'A', 'B', 'C', 'D'}
};

byte rowPins[ROWS] = {9, 8, 7, 6};
byte colPins[COLS] = {5, 4, 3, 2};

Keypad customKeypad = Keypad(makeKeymap(hexaKeys), rowPins, colPins, ROWS, COLS);

// --- 2. LED 핀 설정 ---
const int ledGreen = 10;
const int ledRed   = 11;

// --- 3. 로드셀 설정 (D13 충돌 방지 → A3, A4로 변경) ---
const int LOADCELL_DOUT_PIN = A3;
const int LOADCELL_SCK_PIN  = A4;
HX711 scale;

// --- 4. 74HC595 핀 설정 ---
const int DS    = 4;   // 데이터 입력
const int SH_CP = 5;   // 시프트 클럭
const int ST_CP = 6;   // 래치 클럭

// --- 5. FND (CA) 세그먼트 패턴 (0~9) ---
// CA이므로 0=LOW가 켜짐, 비트 순서: abcdefg(dp)
const byte FND_PATTERNS[10] = {
    0b00000011,  // 0
    0b10011111,  // 1
    0b00100101,  // 2
    0b00001101,  // 3
    0b10011001,  // 4
    0b01001001,  // 5
    0b01000001,  // 6
    0b00011111,  // 7
    0b00000001,  // 8
    0b00001001   // 9
};

// --- 6. 변수 설정 ---
String inputAmount    = "";
long   targetPrice    = 0;
const long UNIT_PRICE = 100;   // 물건 1개당 가격 (원)

// =============================================

void displayFND(int num) {
    // 0~9 범위 벗어나면 모든 세그먼트 끔 (CA이므로 HIGH)
    byte pattern = (num >= 0 && num <= 9) ? FND_PATTERNS[num] : 0xFF;

    digitalWrite(ST_CP, LOW);
    shiftOut(DS, SH_CP, MSBFIRST, pattern);
    digitalWrite(ST_CP, HIGH);
}

// =============================================

void setup() {
    Serial.begin(9600);

    pinMode(ledGreen, OUTPUT);
    pinMode(ledRed,   OUTPUT);
    pinMode(DS,       OUTPUT);
    pinMode(SH_CP,    OUTPUT);
    pinMode(ST_CP,    OUTPUT);

    // 평상시 초록불 켜둠
    digitalWrite(ledGreen, HIGH);
    digitalWrite(ledRed,   LOW);

    // FND 초기값 0 표시
    displayFND(0);

    // 로드셀 초기화
    scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
    scale.set_scale(-218.09);  // 캘리브레이션 팩터 적용

    // HX711 안정화 대기 후 영점 조정
    Serial.println("로드셀 초기화 중... 아무것도 올리지 마세요.");
    delay(2000);
    scale.tare();

    Serial.println("영점 조정 완료!");
    Serial.println("==== 스마트 편의점 시스템 ====");
    Serial.println("결제금액을 입력해주세요.");
}

// =============================================

void loop() {
    // --- FND 실시간 수량 표시 ---
    if (scale.is_ready()) {
        float currentWeight = scale.get_units(10);
        if (currentWeight < 0) currentWeight = 0;

        // 총가격 / 1개당 가격 = 수량
        long   totalPrice = (long)(currentWeight * 18);
        int    quantity   = (UNIT_PRICE > 0) ? (int)(totalPrice / UNIT_PRICE) : 0;

        // 1자리 FND이므로 0~9만 표시, 초과 시 9로 고정
        if (quantity > 9) quantity = 9;
        displayFND(quantity);
    }

    // --- 키패드 입력 처리 ---
    char customKey = customKeypad.getKey();

    if (customKey) {

        // # 버튼: 결제 확인
        if (customKey == '#') {

            if (!scale.is_ready()) {
                Serial.println("⚠️ 로드셀 준비 중... 잠시 후 다시 시도해주세요.");
                return;
            }

            float currentWeight = scale.get_units(10);
            if (currentWeight < 0) currentWeight = 0;

            // 1g당 18원 공식
            targetPrice    = (long)(currentWeight * 18);
            long paidAmount = inputAmount.toInt();
            int  quantity   = (UNIT_PRICE > 0) ? (int)(targetPrice / UNIT_PRICE) : 0;
            if (quantity > 9) quantity = 9;

            Serial.println("\n--- 결제 영수증 ---");
            Serial.print("무게: ");        Serial.print(currentWeight); Serial.println(" g");
            Serial.print("물건 수량: ");   Serial.print(quantity);      Serial.println(" 개");
            Serial.print("물건 가격: ");   Serial.print(targetPrice);   Serial.println(" 원");
            Serial.print("입력 금액: ");   Serial.print(paidAmount);    Serial.println(" 원");

            if (paidAmount >= targetPrice && targetPrice > 0) {
                long change = paidAmount - targetPrice;
                Serial.println("=> 결제 완료! 이용해 주셔서 감사합니다.");
                Serial.print("=> 거스름돈: "); Serial.print(change); Serial.println(" 원");
                digitalWrite(ledGreen, HIGH);
                digitalWrite(ledRed,   LOW);

            } else if (targetPrice == 0) {
                Serial.println("⚠️ 무게가 측정되지 않았습니다. 물건을 올려주세요.");

            } else {
                Serial.println("=> 결제 실패: 잔액이 부족합니다!");
                digitalWrite(ledGreen, LOW);
                digitalWrite(ledRed,   HIGH);
            }

            inputAmount = "";
        }

        // * 버튼: 초기화
        else if (customKey == '*') {
            Serial.println("입력 취소. 초기화합니다.");
            inputAmount = "";
            digitalWrite(ledGreen, HIGH);
            digitalWrite(ledRed,   LOW);
        }

        // 숫자 버튼 (0~9)
        else if (customKey >= '0' && customKey <= '9') {
            inputAmount += customKey;
            Serial.print("현재 입력 금액: ");
            Serial.println(inputAmount);
        }
    }
}
