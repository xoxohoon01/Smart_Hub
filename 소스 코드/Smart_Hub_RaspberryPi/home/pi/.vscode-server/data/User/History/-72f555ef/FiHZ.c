// control_log_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>

#include "control_log_management.h"

// --- 1. Create: 제어 로그 추가 함수 (`add_control_log`) ---
bool add_control_log(MYSQL* conn, const char* device_id, const char* action, const char* value, const char* status, const char* source, const char* error_msg)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[6]; // device_id, action, value, status, source, error_msg (timestamp는 DB 자동)
    my_bool is_null_error_msg = (error_msg == NULL || strlen(error_msg) == 0);

    const char *query = "INSERT INTO control_logs (device_id, action, value, status, source, error_msg) VALUES (?, ?, ?, ?, ?, ?)";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[LOG_ADD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[LOG_ADD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)action;
    bind[1].buffer_length = strlen(action);

    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = (char*)value;
    bind[2].buffer_length = strlen(value);

    bind[3].buffer_type = MYSQL_TYPE_STRING;
    bind[3].buffer = (char*)status;
    bind[3].buffer_length = strlen(status);

    bind[4].buffer_type = MYSQL_TYPE_STRING;
    bind[4].buffer = (char*)source;
    bind[4].buffer_length = strlen(source);

    bind[5].buffer_type = MYSQL_TYPE_STRING;
    bind[5].buffer = (char*)error_msg;
    bind[5].buffer_length = is_null_error_msg ? 0 : strlen(error_msg); // NULL이면 길이 0
    bind[5].is_null = &is_null_error_msg; // NULL 여부 설정

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[LOG_ADD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[LOG_ADD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 2. Read: 특정 기간 제어 로그 조회 (`get_control_logs_by_device_and_period`) ---
ControlLog* get_control_logs_by_device_and_period(MYSQL* conn, const char* device_id,
                                                   const char* start_timestamp_str, const char* end_timestamp_str, int* out_count)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[3]; // device_id, start_timestamp, end_timestamp
    MYSQL_BIND result_bind[8]; // id, timestamp, device_id, action, value, status, source, error_msg (8개 컬럼)
    unsigned long str_len[7]; // timestamp, device_id, action, value, status, source, error_msg
    my_bool is_null[7]; // value, error_msg (NULL 허용 컬럼)

    ControlLog* logs = NULL;
    *out_count = 0;

    // MYSQL_TIME 구조체 선언 (파라미터 및 결과용)
    MYSQL_TIME start_time_mysql_time;
    MYSQL_TIME end_time_mysql_time;
    MYSQL_TIME current_log_timestamp_mysql_time;

    // start_timestamp_str 파싱
    if (sscanf(start_timestamp_str, "%d-%d-%d %d:%d:%d",
               &start_time_mysql_time.year,
               &start_time_mysql_time.month,
               &start_time_mysql_time.day,
               &start_time_mysql_time.hour,
               &start_time_mysql_time.minute,
               &start_time_mysql_time.second) != 6) {
        fprintf(stderr, "[LOG_GET_PERIOD] Invalid start_timestamp format. Expected YYYY-MM-DD HH:MM:SS.\n");
        return NULL;
    }
    start_time_mysql_time.second_part = 0;
    start_time_mysql_time.neg = 0;
    start_time_mysql_time.time_type = MYSQL_TIMESTAMP_DATETIME;

    // end_timestamp_str 파싱
    if (sscanf(end_timestamp_str, "%d-%d-%d %d:%d:%d",
               &end_time_mysql_time.year,
               &end_time_mysql_time.month,
               &end_time_mysql_time.day,
               &end_time_mysql_time.hour,
               &end_time_mysql_time.minute,
               &end_time_mysql_time.second) != 6) {
        fprintf(stderr, "[LOG_GET_PERIOD] Invalid end_timestamp format. Expected YYYY-MM-DD HH:MM:SS.\n");
        return NULL;
    }
    end_time_mysql_time.second_part = 0;
    end_time_mysql_time.neg = 0;
    end_time_mysql_time.time_type = MYSQL_TIMESTAMP_DATETIME;


    const char *query = "SELECT id, timestamp, device_id, action, value, status, source, error_msg FROM control_logs WHERE device_id = ? AND timestamp BETWEEN ? AND ? ORDER BY timestamp ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    bind[1].buffer = (char*)&start_time_mysql_time; // MYSQL_TIME 구조체에 바인딩
    bind[1].buffer_length = sizeof(start_time_mysql_time);

    bind[2].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    bind[2].buffer = (char*)&end_time_mysql_time; // MYSQL_TIME 구조체에 바인딩
    bind[2].buffer_length = sizeof(end_time_mysql_time);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_result_metadata() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt)) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_store_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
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

    logs = (ControlLog*)malloc(sizeof(ControlLog) * (*out_count));
    if (!logs) {
        fprintf(stderr, "[LOG_GET_PERIOD] 실패했습니다 to allocate memory for control logs.\n");
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 바인딩 (각 로우를 반복하여 fetch)
    memset(result_bind, 0, sizeof(result_bind));
    ControlLog current_log; // 데이터를 임시로 받을 버퍼

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&current_log.id;

    result_bind[1].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    result_bind[1].buffer = (char*)&current_log_timestamp_mysql_time; // MYSQL_TIME 구조체에 바인딩
    result_bind[1].buffer_length = sizeof(current_log_timestamp_mysql_time);

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_log.device_id;
    result_bind[2].buffer_length = sizeof(current_log.device_id); // -1 제거
    result_bind[2].length = &str_len[0];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)current_log.action;
    result_bind[3].buffer_length = sizeof(current_log.action); // -1 제거
    result_bind[3].length = &str_len[1];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)current_log.value;
    result_bind[4].buffer_length = sizeof(current_log.value); // -1 제거
    result_bind[4].length = &str_len[2];
    result_bind[4].is_null = &is_null[0]; // value는 NULL 허용

    result_bind[5].buffer_type = MYSQL_TYPE_STRING;
    result_bind[5].buffer = (char*)current_log.status;
    result_bind[5].buffer_length = sizeof(current_log.status); // -1 제거
    result_bind[5].length = &str_len[3];

    result_bind[6].buffer_type = MYSQL_TYPE_STRING;
    result_bind[6].buffer = (char*)current_log.source;
    result_bind[6].buffer_length = sizeof(current_log.source); // -1 제거
    result_bind[6].length = &str_len[4];

    result_bind[7].buffer_type = MYSQL_TYPE_LONG_BLOB; // TEXT 타입
    result_bind[7].buffer = (char*)current_log.error_msg;
    result_bind[7].buffer_length = sizeof(current_log.error_msg); // -1 제거
    result_bind[7].length = &str_len[5];
    result_bind[7].is_null = &is_null[1]; // error_msg는 NULL 허용


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[LOG_GET_PERIOD] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(logs);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i) {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1) { // 오류 발생
            fprintf(stderr, "[LOG_GET_PERIOD] Error fetching row: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_control_logs(logs); // 이미 할당된 메모리 해제
            return NULL;
        } else if (status_fetch == MYSQL_NO_DATA) { // 더 이상 데이터 없음
            break; // 루프 종료 (mysql_stmt_num_rows가 정확하지 않을 경우 대비)
        }
        
        // 널 종료 문자 추가 및 MYSQL_TIME 포맷팅
        sprintf(current_log.timestamp, "%04d-%02d-%02d %02d:%02d:%02d",
                current_log_timestamp_mysql_time.year,
                current_log_timestamp_mysql_time.month,
                current_log_timestamp_mysql_time.day,
                current_log_timestamp_mysql_time.hour,
                current_log_timestamp_mysql_time.minute,
                current_log_timestamp_mysql_time.second);

        current_log.device_id[str_len[0]] = '\0';
        current_log.action[str_len[1]] = '\0';
        if (!is_null[0]) current_log.value[str_len[2]] = '\0'; else current_log.value[0] = '\0'; // value는 NULL 허용
        current_log.status[str_len[3]] = '\0';
        current_log.source[str_len[4]] = '\0';
        if (!is_null[1]) current_log.error_msg[str_len[5]] = '\0'; else current_log.error_msg[0] = '\0'; // error_msg는 NULL 허용

        // 현재 읽은 데이터를 배열에 복사
        logs[i] = current_log;
    }

    mysql_free_result(res_meta);
    mysql_stmt_close(stmt);
    return logs;
}

// --- 3. Delete: 오래된 제어 로그 삭제 (`delete_old_control_logs`) ---
bool delete_old_control_logs(MYSQL* conn, int days_old)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1];

    const char *query = "DELETE FROM control_logs WHERE timestamp < NOW() - INTERVAL ? DAY";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[LOG_DEL_OLD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[LOG_DEL_OLD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = (char*)&days_old;
    bind[0].buffer_length = sizeof(days_old);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[LOG_DEL_OLD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[LOG_DEL_OLD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    printf("[LOG_DEL_OLD] %llu 열을 삭제했습니다.\n", mysql_stmt_affected_rows(stmt));

    mysql_stmt_close(stmt);
    return true;
}

// 메모리 해제 함수
void free_control_logs(ControlLog* logs)
{
    if (logs) {
        free(logs);
    }
}