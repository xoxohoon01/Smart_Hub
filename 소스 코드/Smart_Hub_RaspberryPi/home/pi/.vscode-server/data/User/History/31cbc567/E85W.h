// analysis_data_management.h
#ifndef ANALYSIS_DATA_MANAGEMENT_H
#define ANALYSIS_DATA_MANAGEMENT_H

#include <mysql/mysql.h>
#include <stdbool.h>

// 스키마에 따른 최대 길이 정의 (device_daily_summary 테이블용)
#define ANALYTICS_DEVICE_ID_MAX_LEN 50
#define ANALYTICS_SENSOR_TYPE_MAX_LEN 50

// DeviceDailySummary 구조체 정의 (분석 결과를 저장할 테이블)
typedef struct {
    int id;
    char device_id[ANALYTICS_DEVICE_ID_MAX_LEN + 1];
    char sensor_type[ANALYTICS_SENSOR_TYPE_MAX_LEN + 1];
    char summary_date[11]; // YYYY-MM-DD
    double min_value;
    double max_value;
    double avg_value;
    int data_points_count;
    char last_updated[20]; // YYYY-MM-DD HH:MM:SS
} DeviceDailySummary;

// --- CRUD 함수 선언 ---

/**
 * @brief 일별 장치 센서 분석 요약 데이터를 추가하거나 업데이트합니다.
 * device_id, sensor_type, summary_date가 중복될 경우 UPDATE를 수행합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입
 * @param summary_date 분석 요약 날짜 (YYYY-MM-DD 형식)
 * @param min_val 최소 값
 * @param max_val 최대 값
 * @param avg_val 평균 값
 * @param count 해당 기간의 데이터 포인트 수
 * @return 성공 시 true, 실패 시 false
 */
bool add_or_update_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                                         const char* summary_date, double min_val, double max_val, double avg_val, int count);

/**
 * @brief 특정 장치, 센서 타입, 날짜에 대한 일별 분석 요약 데이터를 조회합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입
 * @param summary_date 분석 요약 날짜 (YYYY-MM-DD 형식)
 * @param out_summary 조회된 데이터를 저장할 DeviceDailySummary 구조체 포인터
 * @return 조회 성공 시 true, 실패 또는 데이터 없음 시 false
 */
bool get_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                              const char* summary_date, DeviceDailySummary* out_summary);

/**
 * @brief 특정 장치와 센서 타입의 지정된 기간 내 일별 분석 요약 데이터를 조회합니다.
 * 반환된 DeviceDailySummary 배열은 호출자가 free_device_daily_summaries 함수로 해제해야 합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 ID
 * @param sensor_type 센서 타입
 * @param start_date 조회 시작 날짜 (YYYY-MM-DD 형식)
 * @param end_date 조회 종료 날짜 (YYYY-MM-DD 형식)
 * @param out_count 조회된 레코드의 수를 저장할 포인터
 * @return 조회된 DeviceDailySummary 구조체들의 동적 할당 배열 (실패 시 NULL)
 */
DeviceDailySummary* get_device_daily_summaries_in_period(MYSQL* conn, const char* device_id, const char* sensor_type,
                                                         const char* start_date, const char* end_date, int* out_count);

/**
 * @brief get_device_daily_summaries_in_period 함수로 할당된 DeviceDailySummary 배열의 메모리를 해제합니다.
 * @param summaries 해제할 DeviceDailySummary 배열의 포인터
 */
void free_device_daily_summaries(DeviceDailySummary* summaries);

#endif // ANALYSIS_DATA_MANAGEMENT_H