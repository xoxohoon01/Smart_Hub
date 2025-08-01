#include <SoftwareSerial.h>
SoftwareSerial espSerial(10, 11); // 아두이노 D10 핀이 RX, D11 핀이 TX (ESP의 TX->D10, ESP의 RX->D11)

#include <DHT.h>
#define DHTPIN 8    // DHT 센서 핀 (디지털)
#define DHTTYPE DHT11 // DHT 센서 타입, 사용하는 DHT 센서 타입에 맞게 변경

#define LIGHTSENSOR A0 // 조도 센서 핀 (아날로그)

#define IRSENSOR A1 // 적외선 센서 핀 (아날로그)

// 조명 데이터 핀 (디지털)
#define LIGHT1 0
#define LIGHT2 1
#define LIGHT3 2
#define LIGHT4 3

// === Wi-Fi 및 서버 설정 ===
const char* wifiSSID = "Smart Hub";     // <<-- 여기에 실제 Wi-Fi SSID 입력!
const char* wifiPassword = "12345678"; // <<-- 여기에 실제 Wi-Fi 비밀번호 입력!
const char* serverIP = "192.168.0.101";   // <<-- 여기에 데이터를 보낼 라즈베리파이 서버 IP 주소 입력!
const int serverPort = 8080;          // <<-- 여기에 데이터를 보낼 서버 포트 번호 입력!

// === 장치 ID 설정 ===
const char* DEVICE_ID = "AC001"; // 이 아두이노 보드의 고유 ID. 라즈베리파이 DB에 저장될 때 사용됩니다.


DHT dht(DHTPIN, DHTTYPE);

void setup()
{
  // Serial (PC 모니터), ESP 모듈 통신 초기화
  Serial.begin(9600);
  espSerial.begin(9600);

  Serial.println("Arduino Setup Start...");
  // 센서 초기화
  dht.begin();

  // 1. Wi-Fi 모드 설정 (Station 모드: AP에 연결하는 클라이언트 모드)
  Serial.println("Setting WiFi Mode to Station (AT+CWMODE=1)...");
  sendATCommand("AT+CWMODE=1", 1000); // 1초 대기

  // 2. Wi-Fi 연결 시도
  String connectCommand = "AT+CWJAP=\"" + String(wifiSSID) + "\",\"" + String(wifiPassword) + "\"";
  Serial.println("Connecting to WiFi (AT+CWJAP)...");
  String connectResponse = sendATCommand(connectCommand, 15000); // 15초 대기 (연결 시간 고려, 충분히 길게)

  if (connectResponse.indexOf("WIFI CONNECTED") != -1 || connectResponse.indexOf("OK") != -1)
  {
    Serial.println("WiFi Connected!");
    Serial.println("Checking IP address (AT+CIFSR)...");
    sendATCommand("AT+CIFSR", 1000); // IP 주소 확인
  }
  else
  {
    Serial.println("Failed to connect to WiFi. Check SSID/Password or signal. Retrying in loop...");
    // setup에서 무한 대기 대신, loop에서 재시도하도록 변경하여 복구 가능성을 높입니다.
  }
}

void loop()
{
  // Wi-Fi 연결 상태 확인 (loop 시작 시마다)
  // AT+CWJAP? 명령으로 현재 연결 상태를 확인하고, 연결되어 있지 않으면 다시 시도합니다.
  String checkWifiStatus = sendATCommand("AT+CWJAP?", 2000);
  if (checkWifiStatus.indexOf("+CWJAP:") == -1 && checkWifiStatus.indexOf("WIFI CONNECTED") == -1)
  {
      Serial.println("WiFi not connected. Re-attempting connection...");
      String connectCommand = "AT+CWJAP=\"" + String(wifiSSID) + "\",\"" + String(wifiPassword) + "\"";
      String connectResponse = sendATCommand(connectCommand, 15000); // 15초 대기
      if (connectResponse.indexOf("WIFI CONNECTED") == -1 && connectResponse.indexOf("OK") == -1)
      {
          Serial.println("Still failed to connect to WiFi. Skipping this cycle.");
          delay(10000); // 다음 시도까지 10초 대기
          return;
      }
      Serial.println("WiFi Reconnected!");
  }


  // 1. DHT 센서 값 읽기
  float humidity = dht.readHumidity();
  float temperature = dht.readTemperature();
  float light = analogRead(LIGHTSENSOR);
  float ir = analogRead(IRSENSOR);

  // 센서 값 유효성 검사 (센서값이 아무것도 없으면 재시도)
  if (isnan(humidity) && isnan(temperature) && isnan(light) && isnan(ir))
  {
    Serial.println("Couldn't read sensor data! Please check sensors.");
    delay(5000); // 5초 후 다시 시도
    return;
  }

  // 센서 값 출력
  if (!isnan(humidity))
  {
    Serial.print("Humidity: ");
    Serial.print(humidity);
    Serial.println(" %");
  }
  if (!isnan(temperature))
  {
    Serial.print("Temperature: ");
    Serial.print(temperature);
    Serial.println(" *C");
  }
  if (!isnan(light))
  {
    Serial.print("Light: ");
    Serial.print(light);
    Serial.println(" P");
  }
  if (!isnan(ir))
  {
    Serial.print("IR: ");
    Serial.print(ir);
    Serial.println(" D");
  }

  // 2. TCP 연결 설정 (다중 연결 허용 모드 AT+CIPMUX=1 이 아닐 경우, 기존 연결 종료 후 재연결)
  Serial.print("Attempting to connect to server: ");
  Serial.print(serverIP);
  Serial.print(":");
  Serial.println(serverPort);

  // 현재 연결 상태를 먼저 확인하고, 연결되어 있다면 닫습니다. (선택 사항이지만 안전함)
  sendATCommand("AT+CIPSTATUS", 1000); // 현재 연결 상태 확인
  sendATCommand("AT+CIPCLOSE", 1000); // 혹시 모를 이전 연결 강제 종료

  String connectServerCommand = "AT+CIPSTART=\"TCP\",\"" + String(serverIP) + "\"," + String(serverPort);
  String serverConnectResponse = sendATCommand(connectServerCommand, 5000); // 5초 대기 (서버 연결 시간)

  if (serverConnectResponse.indexOf("CONNECT") != -1)
  {
    Serial.println("Connected to server!");

    // 3. 데이터 전송
    // SENSOR:device_id:type:value:unit 형식
    sendData("TEMPERATURE", temperature, "C"); // 온도
    sendData("HUMIDITY", humidity, "%"); // 습도
    //sendData("LIGHT", light, "P"); // 조도
    //sendData("IR", ir, "D"); // 적외선

    // 4. 서버 연결 종료
    Serial.println("Closing server connection (AT+CIPCLOSE)...");
    sendATCommand("AT+CIPCLOSE", 1000); // 연결 종료 (OK 응답이 올 때까지 1초 대기)
    Serial.println("Server connection closed.");

  }
  else
  {
    Serial.println("Failed to connect to server. Response: " + serverConnectResponse);
  }

  delay(10000); // 다음 데이터 전송 시도까지 10초 대기
}

// AT 명령어를 espSerial(SoftwareSerial)로 보내고 응답을 기다리는 함수
String sendATCommand(String command, int timeout)
{
  espSerial.println(command); // 명령어를 보낼 때 자동으로 '\r\n'이 추가됩니다.
  String response = "";
  long startTime = millis();
  while (millis() - startTime < timeout)
  {
    if (espSerial.available())
    {
      char c = espSerial.read();
      response += c;
    }
  }
  Serial.print("AT Command Sent: ");
  Serial.println(command);
  Serial.print("AT Response: ");
  Serial.println(response); // 개행문자 포함하여 출력
  return response;
}

void sendData(String sensorType, float dataValue, String unit)
{
  // 데이터 전송
  // SENSOR:device_id:type:value:unit 형식
  String data = "SENSOR:" + String(DEVICE_ID) + ":" + sensorType + ":" + String(dataValue, 2) + ":" + unit; // h, 2는 소수점 2자리
  Serial.print("Sending " + sensorType + ": ");
  Serial.println(data);
  String sendCommand = "AT+CIPSEND=" + String(data.length() + 2); // +2 for '\r\n'
  String sendCommandResponse = sendATCommand(sendCommand, 1000); // 데이터 길이 전송
  if (sendCommandResponse.indexOf("OK") != -1 && sendCommandResponse.indexOf(">") != -1) // ">"는 데이터 전송 준비 완료 프롬프트
  {
    String dataSendResponse = sendATCommand(data, 5000); // 실제 데이터 전송 및 응답 대기
    if (dataSendResponse.indexOf("SEND OK") != -1)
    {
      Serial.println(sensorType + " data sent successfully!");
    }
    else
    {
      Serial.println("Failed to send " + sensorType + " data. Response: " + dataSendResponse);
    }
  }
  else
  {
    Serial.println("Failed to prepare " + sensorType + " data send. Response: " + sendCommandResponse);
  }
}