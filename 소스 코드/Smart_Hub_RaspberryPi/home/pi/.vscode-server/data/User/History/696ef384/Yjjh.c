// sensor_data_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>

#include "sensor_data_management.h"

// --- 1. Create: 센서 데이터 추가 함수 (`add_sensor_reading`) ---
bool add_sensor_reading(MYSQL* conn, const char* device_id, const char* sensor_type, double value, const char* unit)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[4]; // device_id, sensor_type, value, unit

    const char *query = "INSERT INTO sensor_readings (device_id, sensor_type, value, unit) VALUES (?, ?, ?, ?)";

    stmt = mysql_stmt_init(conn);
    if (!stmt)
    {
        fprintf(stderr, "[SENSOR_ADD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        fprintf(stderr, "[SENSOR_ADD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)sensor_type;
    bind[1].buffer_length = strlen(sensor_type);

    bind[2].buffer_type = MYSQL_TYPE_DOUBLE; // DECIMAL(10,4)는 double로 바인딩
    bind[2].buffer = (char*)&value;
    bind[2].buffer_length = sizeof(value);

    bind[3].buffer_type = MYSQL_TYPE_STRING;
    bind[3].buffer = (char*)unit;
    bind[3].buffer_length = strlen(unit);

    if (mysql_stmt_bind_param(stmt, bind))
    {
        fprintf(stderr, "[SENSOR_ADD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "[SENSOR_ADD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 2. Read: 가장 최신 센서 값 조회 (`get_latest_sensor_reading`) ---
bool get_latest_sensor_reading(MYSQL* conn, const char* device_id, const char* sensor_type, SensorReading* out_reading)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[2]; // device_id, sensor_type (params)
    MYSQL_BIND result_bind[6]; // id, timestamp, device_id, sensor_type, value, unit (results)
    unsigned long str_len[4]; // device_id, sensor_type, unit (timestamp는 MYSQL_TIME으로 받음)
    my_bool is_null[4]; // (unit이 NULL 허용이므로)

    // MYSQL_TIME 구조체 선언
    MYSQL_TIME timestamp_mysql_time;

    const char *query = "SELECT id, timestamp, device_id, sensor_type, value, unit FROM sensor_readings WHERE device_id = ? AND sensor_type = ? ORDER BY timestamp DESC LIMIT 1";

    stmt = mysql_stmt_init(conn);
    if (!stmt)
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)sensor_type;
    bind[1].buffer_length = strlen(sensor_type);

    if (mysql_stmt_bind_param(stmt, bind))
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&out_reading->id;

    result_bind[1].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    result_bind[1].buffer = (char*)&timestamp_mysql_time; // MYSQL_TIME 구조체에 바인딩
    result_bind[1].buffer_length = sizeof(timestamp_mysql_time); // sizeof(MYSQL_TIME)

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_reading->device_id;
    result_bind[2].buffer_length = sizeof(out_reading->device_id); // -1 제거
    result_bind[2].length = &str_len[0]; // device_id length

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)out_reading->sensor_type;
    result_bind[3].buffer_length = sizeof(out_reading->sensor_type); // -1 제거
    result_bind[3].length = &str_len[1]; // sensor_type length

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&out_reading->value;

    result_bind[5].buffer_type = MYSQL_TYPE_STRING;
    result_bind[5].buffer = (char*)out_reading->unit;
    result_bind[5].buffer_length = sizeof(out_reading->unit); // -1 제거
    result_bind[5].length = &str_len[2]; // unit length
    result_bind[5].is_null = &is_null[0]; // unit은 NULL 허용


    if (mysql_stmt_bind_result(stmt, result_bind))
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 가져오기
    int status = mysql_stmt_fetch(stmt);
    if (status == 1) // 오류 발생
    {
        fprintf(stderr, "[SENSOR_GET_LATEST] mysql_stmt_fetch() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) // 데이터 없음
    {
        mysql_stmt_close(stmt);
        return false; // 센서 데이터를 찾지 못함
    }

    // 문자열 널 종료 및 MYSQL_TIME 포맷팅
    sprintf(out_reading->timestamp, "%04d-%02d-%02d %02d:%02d:%02d",
            timestamp_mysql_time.year,
            timestamp_mysql_time.month,
            timestamp_mysql_time.day,
            timestamp_mysql_time.hour,
            timestamp_mysql_time.minute,
            timestamp_mysql_time.second);

    out_reading->device_id[str_len[0]] = '\0';
    out_reading->sensor_type[str_len[1]] = '\0';
    if (!is_null[0]) out_reading->unit[str_len[2]] = '\0'; else out_reading->unit[0] = '\0'; // unit은 NULL 허용

    mysql_stmt_close(stmt);
    return true;
}

// --- 3. Read: 특정 기간 센서 데이터 조회 (`get_sensor_readings_in_period`) ---
SensorReading* get_sensor_readings_in_period(MYSQL* conn, const char* device_id, const char* sensor_type,
                                             const char* start_timestamp_str, const char* end_timestamp_str, int* out_count)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[4]; // device_id, sensor_type, start_timestamp, end_timestamp
    MYSQL_BIND result_bind[6];
    unsigned long str_len[4]; // device_id, sensor_type, unit
    my_bool is_null[4]; // unit

    SensorReading* readings = NULL;
    *out_count = 0;

    // MYSQL_TIME 구조체 선언 (파라미터 및 결과용)
    MYSQL_TIME start_time_mysql_time;
    MYSQL_TIME end_time_mysql_time;
    MYSQL_TIME current_reading_timestamp_mysql_time;

    // start_timestamp_str 파싱
    if (sscanf(start_timestamp_str, "%d-%d-%d %d:%d:%d",
               &start_time_mysql_time.year,
               &start_time_mysql_time.month,
               &start_time_mysql_time.day,
               &start_time_mysql_time.hour,
               &start_time_mysql_time.minute,
               &start_time_mysql_time.second) != 6) {
        fprintf(stderr, "[SENSOR_GET_PERIOD] Invalid start_timestamp format. Expected YYYY-MM-DD HH:MM:SS.\n");
        return NULL;
    }
    start_time_mysql_time.second_part = 0; // 마이크로초 부분 초기화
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
        fprintf(stderr, "[SENSOR_GET_PERIOD] Invalid end_timestamp format. Expected YYYY-MM-DD HH:MM:SS.\n");
        return NULL;
    }
    end_time_mysql_time.second_part = 0; // 마이크로초 부분 초기화
    end_time_mysql_time.neg = 0;
    end_time_mysql_time.time_type = MYSQL_TIMESTAMP_DATETIME;


    const char *query = "SELECT id, timestamp, device_id, sensor_type, value, unit FROM sensor_readings WHERE device_id = ? AND sensor_type = ? AND timestamp BETWEEN ? AND ? ORDER BY timestamp ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt)
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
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

    bind[2].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    bind[2].buffer = (char*)&start_time_mysql_time; // MYSQL_TIME 구조체에 바인딩
    bind[2].buffer_length = sizeof(start_time_mysql_time);

    bind[3].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    bind[3].buffer = (char*)&end_time_mysql_time; // MYSQL_TIME 구조체에 바인딩
    bind[3].buffer_length = sizeof(end_time_mysql_time);

    if (mysql_stmt_bind_param(stmt, bind))
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta)
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_result_metadata() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt))
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_store_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    *out_count = mysql_stmt_num_rows(stmt);
    if (*out_count == 0)
    {
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL; // 데이터 없음
    }

    readings = (SensorReading*)malloc(sizeof(SensorReading) * (*out_count));
    if (!readings)
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] 실패했습니다 to allocate memory for sensor readings.\n");
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 바인딩 (각 로우를 반복하여 fetch)
    memset(result_bind, 0, sizeof(result_bind));
    SensorReading current_reading; // 데이터를 임시로 받을 버퍼

    result_bind[0].buffer_type = MYSQL_TYPE_LONG;
    result_bind[0].buffer = (char*)&current_reading.id;

    result_bind[1].buffer_type = MYSQL_TYPE_DATETIME; // DATETIME 타입
    result_bind[1].buffer = (char*)&current_reading_timestamp_mysql_time; // MYSQL_TIME 구조체에 바인딩
    result_bind[1].buffer_length = sizeof(current_reading_timestamp_mysql_time);

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_reading.device_id;
    result_bind[2].buffer_length = sizeof(current_reading.device_id); // -1 제거
    result_bind[2].length = &str_len[0];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)current_reading.sensor_type;
    result_bind[3].buffer_length = sizeof(current_reading.sensor_type); // -1 제거
    result_bind[3].length = &str_len[1];

    result_bind[4].buffer_type = MYSQL_TYPE_DOUBLE;
    result_bind[4].buffer = (char*)&current_reading.value;

    result_bind[5].buffer_type = MYSQL_TYPE_STRING;
    result_bind[5].buffer = (char*)current_reading.unit;
    result_bind[5].buffer_length = sizeof(current_reading.unit); // -1 제거
    result_bind[5].length = &str_len[2];
    result_bind[5].is_null = &is_null[0]; // unit은 NULL 허용


    if (mysql_stmt_bind_result(stmt, result_bind))
    {
        fprintf(stderr, "[SENSOR_GET_PERIOD] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(readings);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i)
    {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1) { // 오류 발생
            fprintf(stderr, "[SENSOR_GET_PERIOD] Error fetching row: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_sensor_readings(readings); // 이미 할당된 메모리 해제
            return NULL;
        } else if (status_fetch == MYSQL_NO_DATA) { // 더 이상 데이터 없음
            break; // 루프 종료 (mysql_stmt_num_rows가 정확하지 않을 경우 대비)
        }
        
        // 널 종료 문자 추가 및 MYSQL_TIME 포맷팅
        sprintf(current_reading.timestamp, "%04d-%02d-%02d %02d:%02d:%02d",
                current_reading_timestamp_mysql_time.year,
                current_reading_timestamp_mysql_time.month,
                current_reading_timestamp_mysql_time.day,
                current_reading_timestamp_mysql_time.hour,
                current_reading_timestamp_mysql_time.minute,
                current_reading_timestamp_mysql_time.second);

        current_reading.device_id[str_len[0]] = '\0';
        current_reading.sensor_type[str_len[1]] = '\0';
        if (!is_null[0]) current_reading.unit[str_len[2]] = '\0'; else current_reading.unit[0] = '\0'; // unit은 NULL 허용
        
        // 현재 읽은 데이터를 배열에 복사
        readings[i] = current_reading;
    }

    mysql_free_result(res_meta);
    mysql_stmt_close(stmt);
    return readings;
}

// 메모리 해제 함수
void free_sensor_readings(SensorReading* readings)
{
    if (readings) {
        free(readings);
    }
}

// 메모리 해제 함수
void free_sensor_readings(SensorReading* readings)
{
    if (readings) {
        free(readings);
    }
}

// --- 4. Delete: 오래된 센서 데이터 삭제 (`delete_old_sensor_readings`) ---
bool delete_old_sensor_readings(MYSQL* conn, int days_old)
{
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1]; // days_old (INT)

    const char *query = "DELETE FROM sensor_readings WHERE timestamp < NOW() - INTERVAL ? DAY";

    stmt = mysql_stmt_init(conn);
    if (!stmt)
    {
        fprintf(stderr, "[SENSOR_DEL_OLD] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query)))
    {
        fprintf(stderr, "[SENSOR_DEL_OLD] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_LONG;
    bind[0].buffer = (char*)&days_old;
    bind[0].buffer_length = sizeof(days_old);

    if (mysql_stmt_bind_param(stmt, bind))
    {
        fprintf(stderr, "[SENSOR_DEL_OLD] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt))
    {
        fprintf(stderr, "[SENSOR_DEL_OLD] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    printf("[SENSOR_DEL_OLD] %llu rows deleted from sensor_readings table.\n", mysql_stmt_affected_rows(stmt));

    mysql_stmt_close(stmt);
    return true;
}