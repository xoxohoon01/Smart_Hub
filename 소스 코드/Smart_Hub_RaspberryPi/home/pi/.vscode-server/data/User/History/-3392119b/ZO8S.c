// device_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>

#include "include/device_management.h"

// --- 1. Create: 장치 추가 함수 (`add_device`) ---
bool add_device(MYSQL* conn, const char* device_id, const char* device_name, const char* device_type, const char* location, const char* status) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[5];

    const char *query = "INSERT INTO devices (device_id, device_name, device_type, location, status) VALUES (?, ?, ?, ?, ?)";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)device_name;
    bind[1].buffer_length = strlen(device_name);

    bind[2].buffer_type = MYSQL_TYPE_STRING;
    bind[2].buffer = (char*)device_type;
    bind[2].buffer_length = strlen(device_type);

    bind[3].buffer_type = MYSQL_TYPE_STRING;
    bind[3].buffer = (char*)location;
    bind[3].buffer_length = strlen(location);

    bind[4].buffer_type = MYSQL_TYPE_STRING;
    bind[4].buffer = (char*)status;
    bind[4].buffer_length = strlen(status);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_ADD] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 2. Read: ID로 장치 조회 (`get_device_by_id`) ---
bool get_device_by_id(MYSQL* conn, const char* device_id, Device* out_device) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1]; // device_id (param)
    MYSQL_BIND result_bind[6]; // All columns (results)
    unsigned long str_len[5]; // device_name, device_type, location, status, last_updated
    my_bool is_null[5];

    const char *query = "SELECT device_id, device_name, device_type, location, status, last_updated FROM devices WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));
    
    result_bind[0].buffer_type = MYSQL_TYPE_STRING;
    result_bind[0].buffer = (char*)out_device->device_id;
    result_bind[0].buffer_length = sizeof(out_device->device_id) - 1;

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)out_device->device_name;
    result_bind[1].buffer_length = sizeof(out_device->device_name) - 1;
    result_bind[1].length = &str_len[0];
    result_bind[1].is_null = &is_null[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_device->device_type;
    result_bind[2].buffer_length = sizeof(out_device->device_type) - 1;
    result_bind[2].length = &str_len[1];
    result_bind[2].is_null = &is_null[1];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)out_device->location;
    result_bind[3].buffer_length = sizeof(out_device->location) - 1;
    result_bind[3].length = &str_len[2];
    result_bind[3].is_null = &is_null[2];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)out_device->status;
    result_bind[4].buffer_length = sizeof(out_device->status) - 1;
    result_bind[4].length = &str_len[3];
    result_bind[4].is_null = &is_null[3];

    result_bind[5].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[5].buffer = (char*)out_device->last_updated;
    result_bind[5].buffer_length = sizeof(out_device->last_updated) - 1;
    result_bind[5].length = &str_len[4];
    result_bind[5].is_null = &is_null[4];


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_result() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int status = mysql_stmt_fetch(stmt);
    if (status == 1) { // 오류 발생
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_fetch() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) { // 데이터 없음
        mysql_stmt_close(stmt);
        return false; // 장치를 찾지 못함
    }
    
    // 널 종료 문자 추가
    out_device->device_id[strlen(out_device->device_id)] = '\0'; // device_id는 PK이므로 NULL일 리 없으니 그냥 strlen
    if (!is_null[0]) out_device->device_name[str_len[0]] = '\0'; else out_device->device_name[0] = '\0';
    if (!is_null[1]) out_device->device_type[str_len[1]] = '\0'; else out_device->device_type[0] = '\0';
    if (!is_null[2]) out_device->location[str_len[2]] = '\0'; else out_device->location[0] = '\0';
    if (!is_null[3]) out_device->status[str_len[3]] = '\0'; else out_device->status[0] = '\0';
    if (!is_null[4]) out_device->last_updated[str_len[4]] = '\0'; else out_device->last_updated[0] = '\0';

    mysql_stmt_close(stmt);
    return true;
}

// --- 3. Read: 모든 장치 조회 (`get_all_devices`) ---
Device* get_all_devices(MYSQL* conn, int* out_count) {
    MYSQL_STMT *stmt;
    MYSQL_BIND result_bind[6];
    unsigned long str_len[5];
    my_bool is_null[5];

    Device* devices = NULL;
    *out_count = 0;

    const char *query = "SELECT device_id, device_name, device_type, location, status, last_updated FROM devices ORDER BY device_id ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_result_metadata() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_store_result() failed: %s\n", mysql_stmt_error(stmt));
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

    devices = (Device*)malloc(sizeof(Device) * (*out_count));
    if (!devices) {
        fprintf(stderr, "[DEVICE_GET_ALL] Failed to allocate memory for devices.\n");
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 바인딩 (각 로우를 반복하여 fetch)
    memset(result_bind, 0, sizeof(result_bind));
    Device current_device; // 데이터를 임시로 받을 버퍼

    result_bind[0].buffer_type = MYSQL_TYPE_STRING;
    result_bind[0].buffer = (char*)current_device.device_id;
    result_bind[0].buffer_length = sizeof(current_device.device_id) - 1;

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)current_device.device_name;
    result_bind[1].buffer_length = sizeof(current_device.device_name) - 1;
    result_bind[1].length = &str_len[0];
    result_bind[1].is_null = &is_null[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_device.device_type;
    result_bind[2].buffer_length = sizeof(current_device.device_type) - 1;
    result_bind[2].length = &str_len[1];
    result_bind[2].is_null = &is_null[1];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)current_device.location;
    result_bind[3].buffer_length = sizeof(current_device.location) - 1;
    result_bind[3].length = &str_len[2];
    result_bind[3].is_null = &is_null[2];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)current_device.status;
    result_bind[4].buffer_length = sizeof(current_device.status) - 1;
    result_bind[4].length = &str_len[3];
    result_bind[4].is_null = &is_null[3];

    result_bind[5].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[5].buffer = (char*)current_device.last_updated;
    result_bind[5].buffer_length = sizeof(current_device.last_updated) - 1;
    result_bind[5].length = &str_len[4];
    result_bind[5].is_null = &is_null[4];

    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_bind_result() failed: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(devices);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i) {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1 || status_fetch == MYSQL_NO_DATA) {
            fprintf(stderr, "[DEVICE_GET_ALL] Error fetching row or no more data: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_devices(devices); // 이미 할당된 메모리 해제
            return NULL;
        }
        
        // 널 종료 문자 추가 및 NULL 처리
        current_device.device_id[strlen(current_device.device_id)] = '\0';
        if (!is_null[0]) current_device.device_name[str_len[0]] = '\0'; else current_device.device_name[0] = '\0';
        if (!is_null[1]) current_device.device_type[str_len[1]] = '\0'; else current_device.device_type[0] = '\0';
        if (!is_null[2]) current_device.location[str_len[2]] = '\0'; else current_device.location[0] = '\0';
        if (!is_null[3]) current_device.status[str_len[3]] = '\0'; else current_device.status[0] = '\0';
        if (!is_null[4]) current_device.last_updated[str_len[4]] = '\0'; else current_device.last_updated[0] = '\0';
        
        // 현재 읽은 데이터를 배열에 복사
        devices[i] = current_device;
    }

    mysql_free_result(res_meta);
    mysql_stmt_close(stmt);
    return devices;
}

// 메모리 해제 함수
void free_devices(Device* devices) {
    if (devices) {
        free(devices);
    }
}

// --- 4. Update: 장치 상태 업데이트 (`update_device_status`) ---
bool update_device_status(MYSQL* conn, const char* device_id, const char* new_status) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[2];

    const char *query = "UPDATE devices SET status = ? WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));

    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)new_status;
    bind[0].buffer_length = strlen(new_status);

    bind[1].buffer_type = MYSQL_TYPE_STRING;
    bind[1].buffer = (char*)device_id;
    bind[1].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 5. Update: 장치 정보 업데이트 (`update_device_info`) ---
bool update_device_info(MYSQL* conn, const char* device_id, const char* new_name, const char* new_type, const char* new_location) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[4];
    char query[256]; // 쿼리 문자열을 동적으로 생성하기 위함
    int param_count = 0;
    
    // 동적으로 UPDATE 쿼리 생성
    strcpy(query, "UPDATE devices SET ");
    
    if (new_name != NULL) {
        strcat(query, "device_name = ?, ");
        param_count++;
    }
    if (new_type != NULL) {
        strcat(query, "device_type = ?, ");
        param_count++;
    }
    if (new_location != NULL) {
        strcat(query, "location = ?, ");
        param_count++;
    }

    // 마지막 콤마 제거
    query[strlen(query) - 2] = '\0';
    strcat(query, " WHERE device_id = ?");

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    int bind_idx = 0;

    if (new_name != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_name;
        bind[bind_idx].buffer_length = strlen(new_name);
        bind_idx++;
    }
    if (new_type != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_type;
        bind[bind_idx].buffer_length = strlen(new_type);
        bind_idx++;
    }
    if (new_location != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_location;
        bind[bind_idx].buffer_length = strlen(new_location);
        bind_idx++;
    }
    
    // 마지막 파라미터는 device_id
    bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
    bind[bind_idx].buffer = (char*)device_id;
    bind[bind_idx].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 6. Delete: 장치 삭제 함수 (`delete_device`) ---
bool delete_device(MYSQL* conn, const char* device_id) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1];

    const char *query = "DELETE FROM devices WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_init() failed: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_prepare() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_bind_param() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_execute() failed: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}