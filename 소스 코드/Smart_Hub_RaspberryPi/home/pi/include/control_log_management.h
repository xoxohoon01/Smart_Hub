// control_log_management.h
#ifndef CONTROL_LOG_MANAGEMENT_H
#define CONTROL_LOG_MANAGEMENT_H

#include <mysql/mysql.h>
#include <stdbool.h>

// 스키마에 따른 최대 길이 정의
#define LOG_DEVICE_ID_MAX_LEN 50
#define LOG_ACTION_MAX_LEN 50
#define LOG_VALUE_MAX_LEN 100
#define LOG_STATUS_MAX_LEN 20
#define LOG_SOURCE_MAX_LEN 50
// TEXT 타입은 최대 길이 제한이 크지만, C 문자열 버퍼에서는 적절히 큰 값을 잡거나 동적 할당을 고려해야 합니다.
// 여기서는 적절한 버퍼 크기를 지정합니다.
#define LOG_ERROR_MSG_MAX_LEN 500 // TEXT 타입이지만 예시로 500바이트로 제한

// ControlLog 구조체 정의
typedef struct {
    int id;
    char timestamp[20]; // YYYY-MM-DD HH:MM:SS
    char device_id[LOG_DEVICE_ID_MAX_LEN + 1];
    char action[LOG_ACTION_MAX_LEN + 1];
    char value[LOG_VALUE_MAX_LEN + 1];
    char status[LOG_STATUS_MAX_LEN + 1];
    char source[LOG_SOURCE_MAX_LEN + 1];
    char error_msg[LOG_ERROR_MSG_MAX_LEN + 1]; // NULL 허용 필드
} ControlLog;

// --- CRUD 함수 선언 ---

/**
 * @brief 제어 로그를 데이터베이스에 추가합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param action 수행된 동작 (예: "TURN_ON", "SET_TEMP")
 * @param value 동작과 관련된 값 (예: "25", "1")
 * @param status 동작 결과 상태 (예: "SUCCESS", "FAILED", "PENDING")
 * @param source 명령의 출처 (예: "MOBILE_APP", "SCHEDULE", "MANUAL")
 * @param error_msg 오류 메시지 (성공 시 NULL 또는 빈 문자열)
 * @return 성공 시 true, 실패 시 false
 */
bool add_control_log(MYSQL* conn, const char* device_id, const char* action, const char* value, const char* status, const char* source, const char* error_msg);

/**
 * @brief 특정 장치의 지정된 기간 내 제어 로그를 조회합니다.
 * 반환된 ControlLog 배열은 호출자가 free_control_logs 함수로 해제해야 합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 조회할 장치 ID
 * @param start_timestamp 조회 시작 시간 (YYYY-MM-DD HH:MM:SS 형식)
 * @param end_timestamp 조회 종료 시간 (YYYY-MM-DD HH:MM:SS 형식)
 * @param out_count 조회된 레코드의 수를 저장할 포인터
 * @return 조회된 ControlLog 구조체들의 동적 할당 배열 (실패 시 NULL)
 */
ControlLog* get_control_logs_by_device_and_period(MYSQL* conn, const char* device_id,
                                                   const char* start_timestamp, const char* end_timestamp, int* out_count);

/**
 * @brief get_control_logs_by_device_and_period 함수로 할당된 ControlLog 배열의 메모리를 해제합니다.
 * @param logs 해제할 ControlLog 배열의 포인터
 */
void free_control_logs(ControlLog* logs);

/**
 * @brief 지정된 일수보다 오래된 제어 로그를 삭제합니다.
 * @param conn MySQL 연결 핸들
 * @param days_old 삭제할 데이터의 최소 일수
 * @return 성공 시 true, 실패 시 false
 */
bool delete_old_control_logs(MYSQL* conn, int days_old);

#endif // CONTROL_LOG_MANAGEMENT_H