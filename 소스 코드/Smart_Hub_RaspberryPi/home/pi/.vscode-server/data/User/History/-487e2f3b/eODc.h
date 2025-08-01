// sensor_data_management.h
#ifndef SENSOR_DATA_MANAGEMENT_H
#define SENSOR_DATA_MANAGEMENT_H

#include <mysql/mysql.h>
#include <stdbool.h>

// 스키마에 따른 최대 길이 정의
#define SENSOR_DEVICE_ID_MAX_LEN 50
#define SENSOR_TYPE_MAX_LEN 50
#define SENSOR_UNIT_MAX_LEN 10

// SensorReading 구조체 정의
typedef struct {
    int id;
    char timestamp[20]; // YYYY-MM-DD HH:MM:SS
    char device_id[SENSOR_DEVICE_ID_MAX_LEN + 1];
    char sensor_type[SENSOR_TYPE_MAX_LEN + 1];
    double value; // DECIMAL(10,4)는 C에서 double로 처리하는 것이 일반적
    char unit[SENSOR_UNIT_MAX_LEN + 1];
} SensorReading;

// --- CRUD 함수 선언 ---

/**
 * @brief 센서 데이터를 데이터베이스에 추가합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입 (예: "TEMPERATURE", "HUMIDITY")
 * @param value 센서 값
 * @param unit 값의 단위 (예: "C", "%")
 * @return 성공 시 true, 실패 시 false
 */
bool add_sensor_reading(MYSQL* conn, const char* device_id, const char* sensor_type, double value, const char* unit);

/**
 * @brief 특정 장치와 센서 타입의 가장 최신 센서 값을 조회합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입
 * @param out_reading 조회된 데이터를 저장할 SensorReading 구조체 포인터
 * @return 데이터 조회 성공 시 true, 실패 또는 데이터 없음 시 false
 */
bool get_latest_sensor_reading(MYSQL* conn, const char* device_id, const char* sensor_type, SensorReading* out_reading);

/**
 * @brief 특정 장치와 센서 타입의 지정된 기간 내 센서 데이터를 조회합니다.
 * 반환된 SensorReading 배열은 호출자가 free_sensor_readings 함수로 해제해야 합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입
 * @param start_timestamp 조회 시작 시간 (YYYY-MM-DD HH:MM:SS 형식)
 * @param end_timestamp 조회 종료 시간 (YYYY-MM-DD HH:MM:SS 형식)
 * @param out_count 조회된 레코드의 수를 저장할 포인터
 * @return 조회된 SensorReading 구조체들의 동적 할당 배열 (실패 시 NULL)
 */
SensorReading* get_sensor_readings_in_period(MYSQL* conn, const char* device_id, const char* sensor_type,
                                            const char* start_timestamp, const char* end_timestamp, int* out_count);

/**
 * @brief get_sensor_readings_in_period 함수로 할당된 SensorReading 배열의 메모리를 해제합니다.
 * @param readings 해제할 SensorReading 배열의 포인터
 */
void free_sensor_readings(SensorReading* readings);


/**
 * @brief 지정된 일수보다 오래된 센서 데이터를 삭제합니다.
 * @param conn MySQL 연결 핸들
 * @param days_old 삭제할 데이터의 최소 일수 (예: 30일 -> 30일보다 오래된 데이터 삭제)
 * @return 성공 시 true, 실패 시 false
 */
bool delete_old_sensor_readings(MYSQL* conn, int days_old);

#endif // SENSOR_DATA_MANAGEMENT_H