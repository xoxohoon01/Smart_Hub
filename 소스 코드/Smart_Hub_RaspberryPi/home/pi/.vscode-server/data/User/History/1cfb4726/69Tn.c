// analysis_data_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>

#include "include/analysis_data_management.h"

// --- 1. Create/Update: 일별 장치 센서 분석 요약 데이터 추가 또는 업데이트 (`add_or_update_device_daily_summary`) ---
bool add_or_update_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                                         const char* summary_date, double min_val, double max_val, double avg_val, int count) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[7]; // INSERT: device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count
                       // ON DUPLICATE KEY UPDATE: min_value, max_value, avg_value, data_points_count

    // UNIQUE (device_id, sensor_type, summary_date) 제약 조건이 있다고 가정하고 ON DUPLICATE KEY UPDATE 사용
    const char *query = "INSERT INTO device_daily_summary (device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count) "
                        "VALUES (?, ?, ?, ?, ?, ?, ?) "
                        "ON DUPLICATE KEY UPDATE min_value = VALUES(min_value), max_value = VALUES(max_value), avg_value = VALUES(avg_value), data_points_count = VALUES(data_points_count)";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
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
    bind[2].buffer = (char*)summary_date;
    bind[2].buffer_length = strlen(summary_date);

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
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_ADD_UPDATE] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 2. Read: 특정 날짜의 분석 요약 조회 (`get_device_daily_summary`) ---
bool get_device_daily_summary(MYSQL* conn, const char* device_id, const char* sensor_type,
                              const char* summary_date, DeviceDailySummary* out_summary) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[3];
    MYSQL_BIND result_bind[9]; // id, device_id, sensor_type, summary_date, min, max, avg, count, last_updated
    unsigned long str_len[5];
    my_bool is_null[5];

    const char *query = "SELECT id, device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count, last_updated FROM device_daily_summary WHERE device_id = ? AND sensor_type = ? AND summary_date = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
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

    bind[2].buffer_type = MYSQL_TYPE_DATE;
    bind[2].buffer = (char*)summary_date;
    bind[2].buffer_length = strlen(summary_date);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&out_summary->id;

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)out_summary->device_id;
    result_bind[1].buffer_length = sizeof(out_summary->device_id) - 1;
    result_bind[1].length = &str_len[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_summary->sensor_type;
    result_bind[2].buffer_length = sizeof(out_summary->sensor_type) - 1;
    result_bind[2].length = &str_len[1];

    result_bind[3].buffer_type = MYSQL_TYPE_DATE;
    result_bind[3].buffer = (char*)out_summary->summary_date;
    result_bind[3].buffer_length = sizeof(out_summary->summary_date) - 1;
    result_bind[3].length = &str_len[2];

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&out_summary->min_value;

    result_bind[5].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[5].buffer = (char*)&out_summary->max_value;

    result_bind[6].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[6].buffer = (char*)&out_summary->avg_value;

    result_bind[7].buffer_type = MYSQL_TYPE_LONG;
    result_bind[7].buffer = (char*)&out_summary->data_points_count;

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP;
    result_bind[8].buffer = (char*)out_summary->last_updated;
    result_bind[8].buffer_length = sizeof(out_summary->last_updated) - 1;
    result_bind[8].length = &str_len[3];

    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_bind_result() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int status = mysql_stmt_fetch(stmt);
    if (status == 1) { // 오류 발생
        fprintf(stderr, "[ANALYTICS_GET_SINGLE] mysql_stmt_fetch() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) { // 데이터 없음
        mysql_stmt_close(stmt);
        return false;
    }
    
    out_summary->device_id[str_len[0]] = '\0';
    out_summary->sensor_type[str_len[1]] = '\0';
    out_summary->summary_date[str_len[2]] = '\0';
    out_summary->last_updated[str_len[3]] = '\0';

    mysql_stmt_close(stmt);
    return true;
}

// --- 3. Read: 특정 기간의 분석 요약 조회 (`get_device_daily_summaries_in_period`) ---
DeviceDailySummary* get_device_daily_summaries_in_period(MYSQL* conn, const char* device_id, const char* sensor_type,
                                                         const char* start_date, const char* end_date, int* out_count) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[4]; // device_id, sensor_type, start_date, end_date
    MYSQL_BIND result_bind[9];
    unsigned long str_len[5];
    my_bool is_null[5];

    DeviceDailySummary* summaries = NULL;
    *out_count = 0;

    const char *query = "SELECT id, device_id, sensor_type, summary_date, min_value, max_value, avg_value, data_points_count, last_updated FROM device_daily_summary WHERE device_id = ? AND sensor_type = ? AND summary_date BETWEEN ? AND ? ORDER BY summary_date ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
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

    bind[2].buffer_type = MYSQL_TYPE_DATE;
    bind[2].buffer = (char*)start_date;
    bind[2].buffer_length = strlen(start_date);

    bind[3].buffer_type = MYSQL_TYPE_DATE;
    bind[3].buffer = (char*)end_date;
    bind[3].buffer_length = strlen(end_date);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_result_metadata() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_store_result() failed: %s\n", mysql_stmt_error(stmt));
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
    result_bind[1].buffer_length = sizeof(current_summary.device_id) - 1;
    result_bind[1].length = &str_len[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_summary.sensor_type;
    result_bind[2].buffer_length = sizeof(current_summary.sensor_type) - 1;
    result_bind[2].length = &str_len[1];

    result_bind[3].buffer_type = MYSQL_TYPE_DATE;
    result_bind[3].buffer = (char*)current_summary.summary_date;
    result_bind[3].buffer_length = sizeof(current_summary.summary_date) - 1;
    result_bind[3].length = &str_len[2];

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&current_summary.min_value;

    result_bind[5].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[5].buffer = (char*)&current_summary.max_value;

    result_bind[6].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[6].buffer = (char*)&current_summary.avg_value;

    result_bind[7].buffer_type = MYSQL_TYPE_LONG;
    result_bind[7].buffer = (char*)&current_summary.data_points_count;

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP;
    result_bind[8].buffer = (char*)current_summary.last_updated;
    result_bind[8].buffer_length = sizeof(current_summary.last_updated) - 1;
    result_bind[8].length = &str_len[3];


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[ANALYTICS_GET_PERIOD] mysql_stmt_bind_result() failed: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(summaries);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i) {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1 || status_fetch == MYSQL_NO_DATA) {
            fprintf(stderr, "[ANALYTICS_GET_PERIOD] Error fetching row or no more data: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_device_daily_summaries(summaries); // 이미 할당된 메모리 해제
            return NULL;
        }
        // 널 종료 문자 추가
        current_summary.device_id[str_len[0]] = '\0';
        current_summary.sensor_type[str_len[1]] = '\0';
        current_summary.summary_date[str_len[2]] = '\0';
        current_summary.last_updated[str_len[3]] = '\0';
        
        // 현재 읽은 데이터를 배열에 복사
        summaries[i] = current_summary;
    }

    mysql_free_result(res_meta);
    mysql_stmt_close(stmt);
    return summaries;
}

// 메모리 해제 함수
void free_device_daily_summaries(DeviceDailySummary* summaries) {
    if (summaries) {
        free(summaries);
    }
}