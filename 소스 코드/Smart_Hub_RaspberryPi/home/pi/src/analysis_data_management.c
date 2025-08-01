// analysis_data_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>

#include "analysis_data_management.h"

// --- 1. Create/Update: 일별 장치 센서 분석 요약 데이터 추가 또는 업데이트 (`add_or_update_device_daily_summary`) ---
bool add_or_update_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                                         const char* summary_date_str, double min_val, double max_val, double avg_val, int count)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[7];
    MYSQL_TIME summary_date_mysql_time; // MYSQL_TIME 구조체 선언

    // summary_date_str 파싱 (YYYY-MM-DD)
    if (sscanf(summary_date_str, "%d-%d-%d",
               &summary_date_mysql_time.year,
               &summary_date_mysql_time.month,
               &summary_date_mysql_time.day) != 3) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] Invalid summary_date format. Expected YYYY-MM-DD.\n");
        return false;
    }
    summary_date_mysql_time.hour = 0; // 시간 정보는 0으로 초기화
    summary_date_mysql_time.minute = 0;
    summary_date_mysql_time.second = 0;
    summary_date_mysql_time.second_part = 0;
    summary_date_mysql_time.neg = 0;
    summary_date_mysql_time.time_type = MYSQL_TIMESTAMP_DATE; // DATE 타입


    const char *query = "INSERT INTO device_daily_summary (device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count) "
                        "VALUES (?, ?, ?, ?, ?, ?, ?) "
                        "ON DUPLICATE KEY UPDATE min_value = VALUES(min_value), max_value = VALUES(max_value), avg_value = VALUES(avg_value), data_points_count = VALUES(data_points_count)";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)sensor_type;
    bind[1].buffer_length = strlen(sensor_type);

    bind[2].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    bind[2].buffer = (char*)&summary_date_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    bind[2].buffer_length = sizeof(summary_date_mysql_time); // **sizeof(MYSQL_TIME)**

    bind[3].buffer_type = MYSQL_TYPE_DOUBLE;
    bind[3].buffer = (char*)&min_val;
    bind[3].buffer_length = sizeof(min_val);

    bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    bind[4].buffer = (char*)&max_val;
    bind[4].buffer_length = sizeof(max_val);

    bind[5].buffer_type = MYSQL_TYPE_DOUBLE;
    bind[5].buffer = (char*)&avg_val;
    bind[5].buffer_length = sizeof(avg_val);

    bind[6].buffer_type = MYSQL_TYPE_LONG;
    bind[6].buffer = (char*)&count;
    bind[6].buffer_length = sizeof(count);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 2. Read: 특정 날짜의 분석 요약 조회 (`get_device_daily_summary`) ---
bool get_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                              const char* summary_date_str, DeviceDailySummary* out_summary)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[3];
    MYSQL_BIND result_bind[9]; // id, device_id, sensor_type, summary_date, min, max, avg, count, last_updated
    unsigned long str_len[9]; // 9개 컬럼 모두에 대해 길이 필요
    // my_bool is_null[5]; // device_daily_summary 테이블에는 NULL 허용 컬럼이 없으므로 필요 없음

    // MYSQL_TIME 구조체 선언 (파라미터 및 결과용)
    MYSQL_TIME summary_date_param_mysql_time; // 파라미터용
    MYSQL_TIME summary_date_result_mysql_time; // 결과용
    MYSQL_TIME last_updated_mysql_time; // 결과용

    // summary_date_str 파싱
    if (sscanf(summary_date_str, "%d-%d-%d",
               &summary_date_param_mysql_time.year,
               &summary_date_param_mysql_time.month,
               &summary_date_param_mysql_time.day) != 3) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] Invalid summary_date format. Expected YYYY-MM-DD.\n");
        return false;
    }
    summary_date_param_mysql_time.hour = 0;
    summary_date_param_mysql_time.minute = 0;
    summary_date_param_mysql_time.second = 0;
    summary_date_param_mysql_time.second_part = 0;
    summary_date_param_mysql_time.neg = 0;
    summary_date_param_mysql_time.time_type = MYSQL_TIMESTAMP_DATE;


    const char *query = "SELECT id, device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count, last_updated FROM device_daily_summary WHERE device_id = ? AND sensor_type = ? AND summary_date = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)sensor_type;
    bind[1].buffer_length = strlen(sensor_type);

    bind[2].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    bind[2].buffer = (char*)&summary_date_param_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    bind[2].buffer_length = sizeof(summary_date_param_mysql_time); // **sizeof(MYSQL_TIME)**

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&out_summary->id;

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)out_summary->device_id;
    result_bind[1].buffer_length = sizeof(out_summary->device_id); // -1 제거
    result_bind[1].length = &str_len[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_summary->sensor_type;
    result_bind[2].buffer_length = sizeof(out_summary->sensor_type); // -1 제거
    result_bind[2].length = &str_len[1];

    result_bind[3].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    result_bind[3].buffer = (char*)&summary_date_result_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[3].buffer_length = sizeof(summary_date_result_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[3].length = &str_len[2];

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&out_summary->min_value;

    result_bind[5].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[5].buffer = (char*)&out_summary->max_value;

    result_bind[6].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[6].buffer = (char*)&out_summary->avg_value;

    result_bind[7].buffer_type = MYSQL_TYPE_LONG;
    result_bind[7].buffer = (char*)&out_summary->data_points_count;

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME 타입
    result_bind[8].buffer = (char*)&last_updated_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[8].buffer_length = sizeof(last_updated_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[8].length = &str_len[3]; // last_updated length


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int status = mysql_stmt_fetch(stmt);
    if (status == 1) { // 오류 발생
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_fetch() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) { // 데이터 없음
        mysql_stmt_close(stmt);
        return false;
    }
    
    // 널 종료 문자 추가 및 MYSQL_TIME 포맷팅
    out_summary->device_id[str_len[0]] = '\0';
    out_summary->sensor_type[str_len[1]] = '\0';
    
    sprintf(out_summary->summary_date, "%04d-%02d-%02d",
            summary_date_result_mysql_time.year,
            summary_date_result_mysql_time.month,
            summary_date_result_mysql_time.day);

    sprintf(out_summary->last_updated, "%04d-%02d-%02d %02d:%02d:%02d",
            last_updated_mysql_time.year,
            last_updated_mysql_time.month,
            last_updated_mysql_time.day,
            last_updated_mysql_time.hour,
            last_updated_mysql_time.minute,
            last_updated_mysql_time.second);

    mysql_stmt_close(stmt);
    return true;
}

// --- 3. Read: 특정 기간의 분석 요약 조회 (`get_device_daily_summaries_in_period`) ---
DeviceDailySummary* get_device_daily_summaries_in_period(MYSQL* conn, const char* device_id, const char* sensor_type,
                                                         const char* start_date_str, const char* end_date_str, int* out_count)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[4]; // device_id, sensor_type, start_date, end_date
    MYSQL_BIND result_bind[9];
    unsigned long str_len[9]; // 9개 컬럼 모두에 대해 길이 필요
    // my_bool is_null[5]; // device_daily_summary 테이블에는 NULL 허용 컬럼이 없으므로 필요 없음

    DeviceDailySummary* summaries = NULL;
    *out_count = 0;

    // MYSQL_TIME 구조체 선언 (파라미터 및 결과용)
    MYSQL_TIME start_date_mysql_time;
    MYSQL_TIME end_date_mysql_time;
    MYSQL_TIME current_summary_date_mysql_time; // 결과용 summary_date
    MYSQL_TIME current_summary_last_updated_mysql_time; // 결과용 last_updated

    // start_date_str 파싱 (YYYY-MM-DD)
    if (sscanf(start_date_str, "%d-%d-%d",
               &start_date_mysql_time.year,
               &start_date_mysql_time.month,
               &start_date_mysql_time.day) != 3) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] Invalid start_date format. Expected YYYY-MM-DD.\n");
        return NULL;
    }
    start_date_mysql_time.hour = 0;
    start_date_mysql_time.minute = 0;
    start_date_mysql_time.second = 0;
    start_date_mysql_time.second_part = 0;
    start_date_mysql_time.neg = 0;
    start_date_mysql_time.time_type = MYSQL_TIMESTAMP_DATE;

    // end_date_str 파싱 (YYYY-MM-DD)
    if (sscanf(end_date_str, "%d-%d-%d",
               &end_date_mysql_time.year,
               &end_date_mysql_time.month,
               &end_date_mysql_time.day) != 3) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] Invalid end_date format. Expected YYYY-MM-DD.\n");
        return NULL;
    }
    end_date_mysql_time.hour = 0;
    end_date_mysql_time.minute = 0;
    end_date_mysql_time.second = 0;
    end_date_mysql_time.second_part = 0;
    end_date_mysql_time.neg = 0;
    end_date_mysql_time.time_type = MYSQL_TIMESTAMP_DATE;


    const char *query = "SELECT id, device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count, last_updated FROM device_daily_summary WHERE device_id = ? AND sensor_type = ? AND summary_date BETWEEN ? AND ? ORDER BY summary_date ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)sensor_type;
    bind[1].buffer_length = strlen(sensor_type);

    bind[2].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    bind[2].buffer = (char*)&start_date_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    bind[2].buffer_length = sizeof(start_date_mysql_time);

    bind[3].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    bind[3].buffer = (char*)&end_date_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    bind[3].buffer_length = sizeof(end_date_mysql_time);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_result_metadata() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_store_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    *out_count = mysql_stmt_num_rows(stmt);
    if (*out_count == 0) {
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL; // 데이터 없음
    }

    summaries = (DeviceDailySummary*)malloc(sizeof(DeviceDailySummary) * (*out_count));
    if (!summaries) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] Failed to allocate memory for summaries.\n");
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 바인딩 (각 로우를 반복하여 fetch)
    memset(result_bind, 0, sizeof(result_bind));
    DeviceDailySummary current_summary; // 데이터를 임시로 받을 버퍼

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&current_summary.id;

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)current_summary.device_id;
    result_bind[1].buffer_length = sizeof(current_summary.device_id); // -1 제거
    result_bind[1].length = &str_len[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_summary.sensor_type;
    result_bind[2].buffer_length = sizeof(current_summary.sensor_type); // -1 제거
    result_bind[2].length = &str_len[1];

    result_bind[3].buffer_type = MYSQL_TYPE_DATE; // DATE 타입
    result_bind[3].buffer = (char*)&current_summary_date_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[3].buffer_length = sizeof(current_summary_date_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[3].length = &str_len[2];

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&current_summary.min_value;

    result_bind[5].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[5].buffer = (char*)&current_summary.max_value;

    result_bind[6].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[6].buffer = (char*)&current_summary.avg_value;

    result_bind[7].buffer_type = MYSQL_TYPE_LONG;
    result_bind[7].buffer = (char*)&current_summary.data_points_count;

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME 타입
    result_bind[8].buffer = (char*)&current_summary_last_updated_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[8].buffer_length = sizeof(current_summary_last_updated_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[8].length = &str_len[8]; // 올바른 인덱스


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(summaries);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i) {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1) { // 오류 발생
            fprintf(stderr, "[ANALYTICS_GET_PERIOD] Error fetching row: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_device_daily_summaries(summaries); // 이미 할당된 메모리 해제
            return NULL;
        } else if (status_fetch == MYSQL_NO_DATA) { // 더 이상 데이터 없음
            break; // 루프 종료 (mysql_stmt_num_rows가 정확하지 않을 경우 대비)
        }
        
        // 널 종료 문자 추가 및 MYSQL_TIME 포맷팅
        current_summary.device_id[str_len[0]] = '\0';
        current_summary.sensor_type[str_len[1]] = '\0';
        
        sprintf(current_summary.summary_date, "%04d-%02d-%02d",
                current_summary_date_mysql_time.year,
                current_summary_date_mysql_time.month,
                current_summary_date_mysql_time.day);

        sprintf(current_summary.last_updated, "%04d-%02d-%02d %02d:%02d:%02d",
                current_summary_last_updated_mysql_time.year,
                current_summary_last_updated_mysql_time.month,
                current_summary_last_updated_mysql_time.day,
                current_summary_last_updated_mysql_time.hour,
                current_summary_last_updated_mysql_time.minute,
                current_summary_last_updated_mysql_time.second);
        
        // 현재 읽은 데이터를 배열에 복사
        summaries[i] = current_summary;
    }

    mysql_free_result(res_meta);
    mysql_stmt_close(stmt);
    return summaries;
}

// --- 4. New Function: 장치 확인 및 추가 (`check_and_add_device`) ---
// device_name과 device_type은 필요에 따라 기본값을 사용하거나 아두이노에서 받도록 로직 변경
bool check_and_add_device(MYSQL* conn, const char* device_id, const char* device_name, const char* device_type)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1];
    long device_count = 0; // COUNT(*) 결과를 받을 변수

    // 1. device_id가 이미 존재하는지 확인
    const char *check_query = "SELECT COUNT(*) FROM devices WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_init() (check) 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, check_query, strlen(check_query))) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_prepare() (check) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_bind_param() (check) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_execute() (check) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩 및 가져오기
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = (char*)&device_count;
    bind[0].buffer_length = sizeof(device_count);

    if (mysql_stmt_bind_result(stmt, bind)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_bind_result() (check) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_fetch(stmt) != 0) { // 0: 성공, MYSQL_NO_DATA: 데이터 없음, 1: 오류
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_fetch() (check) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }
    
    mysql_stmt_close(stmt); // 첫 번째 statement 닫기

    if (device_count > 0) {
        printf("[DEVICE_ADD] device_id '%s' 는 이미 존재합니다. 새로운 장치를 추가하지 않습니다.\n", device_id);
        return true; // 이미 존재하므로 성공으로 간주
    }

    // 2. device_id가 존재하지 않으면 새로운 장치 추가
    // created_at, updated_at은 DB DEFAULT CURRENT_TIMESTAMP로 자동 입력되도록 쿼리에서 제외
    // arduino_port, status, capabilities, settings는 NULL 또는 기본값으로 설정 (테이블 스키마에 맞게)
    const char *insert_query = "INSERT INTO devices (device_id, device_name, device_type) VALUES (?, ?, ?)";
    // 만약 device_name이나 device_type이 NULL 허용이 아니라면, 여기서 유효한 기본값을 넣어줘야 합니다.
    // 예를 들어, device_name = 'Unknown Device', device_type = 'Unknown'

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_init() (insert) 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, insert_query, strlen(insert_query))) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_prepare() (insert) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)device_name; // 아두이노에서 받거나, 기본값 설정
    bind[1].buffer_length = strlen(device_name);

    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = (char*)device_type; // 아두이노에서 받거나, 기본값 설정
    bind[2].buffer_length = strlen(device_type);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_bind_param() (insert) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_execute() (insert) 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    printf("[DEVICE_ADD] 새로운 장치 '%s' 이(가) devices 테이블에 추가되었습니다.\n", device_id);
    mysql_stmt_close(stmt);
    return true;
}

// 메모리 해제 함수
void free_device_daily_summaries(DeviceDailySummary* summaries)
{
    if (summaries) {
        free(summaries);
    }
}