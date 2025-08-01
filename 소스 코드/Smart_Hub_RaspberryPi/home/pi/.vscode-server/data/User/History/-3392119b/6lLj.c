// device_management.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <mysql/mysql.h>
#include <stdbool.h>
#include <ctype.h>

#include "device_management.h" // 자체 헤더 파일 포함

// --- 헬퍼 함수: 다음 device_id 생성 (이전과 동일) ---
char* generate_next_device_id(MYSQL* conn, const char* prefix) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1];
    char max_device_id_str[DEVICE_ID_MAX_LEN + 1];
    unsigned long str_len;
    int max_num = 0;
    char query[256];

    snprintf(query, sizeof(query),
             "SELECT MAX(CAST(SUBSTRING(device_id, %zu) AS UNSIGNED)) FROM devices WHERE device_id LIKE CONCAT(?, '%%');",
             strlen(prefix) + 1);

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)prefix;
    bind[0].buffer_length = strlen(prefix);
    bind[0].is_null = 0;

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)&max_device_id_str;
    bind[0].buffer_length = sizeof(max_device_id_str) - 1;
    my_bool is_max_id_null = true;
    bind[0].is_null = &is_max_id_null;
    bind[0].length = &str_len;

    if (mysql_stmt_bind_result(stmt, bind)) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    int fetch_status = mysql_stmt_fetch(stmt);
    if (fetch_status == 0) {
        if (!is_max_id_null) {
            max_device_id_str[str_len] = '\0';
            max_num = atoi(max_device_id_str);
        }
    } else if (fetch_status == 1) {
        fprintf(stderr, "[DB_GEN_ID] mysql_stmt_fetch() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    mysql_stmt_close(stmt);

    char* next_id = (char*)malloc(DEVICE_ID_MAX_LEN + 1);
    if (!next_id) {
        perror("[DB_GEN_ID] 실패했습니다 to allocate memory for next_id");
        return NULL;
    }
    snprintf(next_id, DEVICE_ID_MAX_LEN + 1, "%s%03d", prefix, max_num + 1);
    return next_id;
}


// --- 2. Read: ID로 장치 조회 (`get_device_by_id`) ---
bool get_device_by_id(MYSQL* conn, const char* device_id, Device* out_device) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1]; // device_id (param)
    MYSQL_BIND result_bind[9]; // All columns (results)
    unsigned long str_len[9]; // device_id, name, type, port, status, cap, settings, created_at, updated_at
    my_bool is_null[9]; // for nullable columns

    // MYSQL_TIME 구조체 선언 (날짜/시간 컬럼용)
    MYSQL_TIME created_at_mysql_time;
    MYSQL_TIME updated_at_mysql_time;

    const char *query = "SELECT device_id, device_name, device_type, arduino_port, status, capabilities, settings, created_at, updated_at FROM devices WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));
    
    result_bind[0].buffer_type = MYSQL_TYPE_STRING;
    result_bind[0].buffer = (char*)out_device->device_id;
    result_bind[0].buffer_length = sizeof(out_device->device_id); // -1 제거
    result_bind[0].length = &str_len[0];
    result_bind[0].is_null = &is_null[0];

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)out_device->device_name;
    result_bind[1].buffer_length = sizeof(out_device->device_name);
    result_bind[1].length = &str_len[1];
    result_bind[1].is_null = &is_null[1];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_device->device_type;
    result_bind[2].buffer_length = sizeof(out_device->device_type);
    result_bind[2].length = &str_len[2];
    result_bind[2].is_null = &is_null[2];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)out_device->arduino_port;
    result_bind[3].buffer_length = sizeof(out_device->arduino_port);
    result_bind[3].length = &str_len[3];
    result_bind[3].is_null = &is_null[3];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)out_device->status;
    result_bind[4].buffer_length = sizeof(out_device->status);
    result_bind[4].length = &str_len[4];
    result_bind[4].is_null = &is_null[4];

    result_bind[5].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[5].buffer = (char*)out_device->capabilities;
    result_bind[5].buffer_length = sizeof(out_device->capabilities);
    result_bind[5].length = &str_len[5];
    result_bind[5].is_null = &is_null[5];

    result_bind[6].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[6].buffer = (char*)out_device->settings;
    result_bind[6].buffer_length = sizeof(out_device->settings);
    result_bind[6].length = &str_len[6];
    result_bind[6].is_null = &is_null[6];

    result_bind[7].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[7].buffer = (char*)&created_at_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[7].buffer_length = sizeof(created_at_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[7].is_null = &is_null[7];

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[8].buffer = (char*)&updated_at_mysql_time; // **MYSQL_TIME 구조체에 바인딩**
    result_bind[8].buffer_length = sizeof(updated_at_mysql_time); // **sizeof(MYSQL_TIME)**
    result_bind[8].is_null = &is_null[8];


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int status = mysql_stmt_fetch(stmt);
    if (status == 1) { // 오류 발생
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_fetch() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) { // 데이터 없음
        mysql_stmt_close(stmt);
        return false; // 장치를 찾지 못함
    }
    
    // 널 종료 문자 추가 및 NULL 처리
    out_device->device_id[str_len[0]] = '\0'; // device_id는 PK이므로 NULL일 리 없으니 그냥 strlen
    
    if (!is_null[1]) out_device->device_name[str_len[1]] = '\0'; else out_device->device_name[0] = '\0';
    if (!is_null[2]) out_device->device_type[str_len[2]] = '\0'; else out_device->device_type[0] = '\0';
    if (!is_null[3]) out_device->arduino_port[str_len[3]] = '\0'; else out_device->arduino_port[0] = '\0';
    if (!is_null[4]) out_device->status[str_len[4]] = '\0'; else out_device->status[0] = '\0';
    if (!is_null[5]) out_device->capabilities[str_len[5]] = '\0'; else out_device->capabilities[0] = '\0';
    if (!is_null[6]) out_device->settings[str_len[6]] = '\0'; else out_device->settings[0] = '\0';
    
    // created_at 및 updated_at (DATETIME) 포맷팅
    // (컬럼 속성상 NULL 불가능하므로 is_null 체크는 생략해도 무방)
    sprintf(out_device->created_at, "%04d-%02d-%02d %02d:%02d:%02d",
            created_at_mysql_time.year,
            created_at_mysql_time.month,
            created_at_mysql_time.day,
            created_at_mysql_time.hour,
            created_at_mysql_time.minute,
            created_at_mysql_time.second);

    sprintf(out_device->updated_at, "%04d-%02d-%02d %02d:%02d:%02d",
            updated_at_mysql_time.year,
            updated_at_mysql_time.month,
            updated_at_mysql_time.day,
            updated_at_mysql_time.hour,
            updated_at_mysql_time.minute,
            updated_at_mysql_time.second);


    mysql_stmt_close(stmt);
    return true;
}


// --- 2. Read: ID로 장치 조회 (`get_device_by_id`) ---
bool get_device_by_id(MYSQL* conn, const char* device_id, Device* out_device) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[1]; // device_id (param)
    MYSQL_BIND result_bind[9]; // All columns (results)
    unsigned long str_len[8]; // device_id, name, type, port, status, cap, settings, created_at, updated_at
    my_bool is_null[8]; // for nullable columns

    const char *query = "SELECT device_id, device_name, device_type, arduino_port, status, capabilities, settings, created_at, updated_at FROM devices WHERE device_id = ?";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 파라미터 바인딩
    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    // 결과 바인딩
    memset(result_bind, 0, sizeof(result_bind));
    
    result_bind[0].buffer_type = MYSQL_TYPE_STRING;
    result_bind[0].buffer = (char*)out_device->device_id;
    result_bind[0].buffer_length = sizeof(out_device->device_id) - 1;
    result_bind[0].length = &str_len[0]; // device_id length

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)out_device->device_name;
    result_bind[1].buffer_length = sizeof(out_device->device_name) - 1;
    result_bind[1].length = &str_len[1];
    result_bind[1].is_null = &is_null[0];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)out_device->device_type;
    result_bind[2].buffer_length = sizeof(out_device->device_type) - 1;
    result_bind[2].length = &str_len[2];
    result_bind[2].is_null = &is_null[1];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)out_device->arduino_port;
    result_bind[3].buffer_length = sizeof(out_device->arduino_port) - 1;
    result_bind[3].length = &str_len[3];
    result_bind[3].is_null = &is_null[2];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)out_device->status;
    result_bind[4].buffer_length = sizeof(out_device->status) - 1;
    result_bind[4].length = &str_len[4];
    result_bind[4].is_null = &is_null[3];

    result_bind[5].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[5].buffer = (char*)out_device->capabilities;
    result_bind[5].buffer_length = sizeof(out_device->capabilities) - 1;
    result_bind[5].length = &str_len[5];
    result_bind[5].is_null = &is_null[4];

    result_bind[6].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[6].buffer = (char*)out_device->settings;
    result_bind[6].buffer_length = sizeof(out_device->settings) - 1;
    result_bind[6].length = &str_len[6];
    result_bind[6].is_null = &is_null[5];

    result_bind[7].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[7].buffer = (char*)out_device->created_at;
    result_bind[7].buffer_length = sizeof(out_device->created_at) - 1;
    result_bind[7].length = &str_len[7];
    result_bind[7].is_null = &is_null[6];

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[8].buffer = (char*)out_device->updated_at;
    result_bind[8].buffer_length = sizeof(out_device->updated_at) - 1;
    result_bind[8].length = &str_len[8];
    result_bind[8].is_null = &is_null[7];


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    int status = mysql_stmt_fetch(stmt);
    if (status == 1) { // 오류 발생
        fprintf(stderr, "[DEVICE_GET_BY_ID] mysql_stmt_fetch() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    } else if (status == MYSQL_NO_DATA) { // 데이터 없음
        mysql_stmt_close(stmt);
        return false; // 장치를 찾지 못함
    }
    
    // 널 종료 문자 추가 및 NULL 처리
    // device_id는 PK이므로 NULL일 리 없으니 항상 널 종료
    out_device->device_id[str_len[0]] = '\0';
    
    if (!is_null[0]) out_device->device_name[str_len[1]] = '\0'; else out_device->device_name[0] = '\0';
    if (!is_null[1]) out_device->device_type[str_len[2]] = '\0'; else out_device->device_type[0] = '\0';
    if (!is_null[2]) out_device->arduino_port[str_len[3]] = '\0'; else out_device->arduino_port[0] = '\0';
    if (!is_null[3]) out_device->status[str_len[4]] = '\0'; else out_device->status[0] = '\0';
    if (!is_null[4]) out_device->capabilities[str_len[5]] = '\0'; else out_device->capabilities[0] = '\0';
    if (!is_null[5]) out_device->settings[str_len[6]] = '\0'; else out_device->settings[0] = '\0';
    if (!is_null[6]) out_device->created_at[str_len[7]] = '\0'; else out_device->created_at[0] = '\0';
    if (!is_null[7]) out_device->updated_at[str_len[8]] = '\0'; else out_device->updated_at[0] = '\0';


    mysql_stmt_close(stmt);
    return true;
}

// --- 3. Read: 모든 장치 조회 (`get_all_devices`) ---
Device* get_all_devices(MYSQL* conn, int* out_count) {
    MYSQL_STMT *stmt;
    MYSQL_BIND result_bind[9]; // All columns (results)
    unsigned long str_len[9]; // device_id, name, type, port, status, cap, settings, created_at, updated_at
    my_bool is_null[9]; // for nullable columns

    Device* devices = NULL;
    *out_count = 0;

    const char *query = "SELECT device_id, device_name, device_type, arduino_port, status, capabilities, settings, created_at, updated_at FROM devices ORDER BY device_id ASC";

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return NULL;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 셋 메타데이터 가져오기
    MYSQL_RES *res_meta = mysql_stmt_result_metadata(stmt);
    if (!res_meta) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_result_metadata() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 동적으로 결과 받을 버퍼 할당
    if (mysql_stmt_store_result(stmt)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_store_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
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
        fprintf(stderr, "[DEVICE_GET_ALL] 실패했습니다 to allocate memory for devices.\n");
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        return NULL;
    }

    // 결과 바인딩 (각 로우를 반복하여 fetch)
    memset(result_bind, 0, sizeof(result_bind));
    Device current_device; // 데이터를 임시로 받을 버퍼

    // MYSQL_TIME 구조체 선언 (날짜/시간 컬럼용)
    MYSQL_TIME created_at_mysql_time;
    MYSQL_TIME updated_at_mysql_time;

    result_bind[0].buffer_type = MYSQL_TYPE_STRING;
    result_bind[0].buffer = (char*)current_device.device_id;
    result_bind[0].buffer_length = sizeof(current_device.device_id) - 1;
    result_bind[0].length = &str_len[0];
    result_bind[0].is_null = &is_null[0];

    result_bind[1].buffer_type = MYSQL_TYPE_STRING;
    result_bind[1].buffer = (char*)current_device.device_name;
    result_bind[1].buffer_length = sizeof(current_device.device_name) - 1;
    result_bind[1].length = &str_len[1];
    result_bind[1].is_null = &is_null[1];

    result_bind[2].buffer_type = MYSQL_TYPE_STRING;
    result_bind[2].buffer = (char*)current_device.device_type;
    result_bind[2].buffer_length = sizeof(current_device.device_type) - 1;
    result_bind[2].length = &str_len[2];
    result_bind[2].is_null = &is_null[2];

    result_bind[3].buffer_type = MYSQL_TYPE_STRING;
    result_bind[3].buffer = (char*)current_device.arduino_port;
    result_bind[3].buffer_length = sizeof(current_device.arduino_port) - 1;
    result_bind[3].length = &str_len[3];
    result_bind[3].is_null = &is_null[3];

    result_bind[4].buffer_type = MYSQL_TYPE_STRING;
    result_bind[4].buffer = (char*)current_device.status;
    result_bind[4].buffer_length = sizeof(current_device.status) - 1;
    result_bind[4].length = &str_len[4];
    result_bind[4].is_null = &is_null[4];

    result_bind[5].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[5].buffer = (char*)current_device.capabilities;
    result_bind[5].buffer_length = sizeof(current_device.capabilities) - 1;
    result_bind[5].length = &str_len[5];
    result_bind[5].is_null = &is_null[5];

    result_bind[6].buffer_type = MYSQL_TYPE_LONG_BLOB; // LONGTEXT
    result_bind[6].buffer = (char*)current_device.settings;
    result_bind[6].buffer_length = sizeof(current_device.settings) - 1;
    result_bind[6].length = &str_len[6];
    result_bind[6].is_null = &is_null[6];

    result_bind[7].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[7].buffer = (char*)current_device.created_at;
    result_bind[7].buffer_length = sizeof(current_device.created_at) - 1;
    result_bind[7].length = &str_len[7];
    result_bind[7].is_null = &is_null[7];

    result_bind[8].buffer_type = MYSQL_TYPE_TIMESTAMP; // DATETIME
    result_bind[8].buffer = (char*)current_device.updated_at;
    result_bind[8].buffer_length = sizeof(current_device.updated_at) - 1;
    result_bind[8].length = &str_len[8];
    result_bind[8].is_null = &is_null[8];


    if (mysql_stmt_bind_result(stmt, result_bind)) {
        fprintf(stderr, "[DEVICE_GET_ALL] mysql_stmt_bind_result() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_free_result(res_meta);
        mysql_stmt_close(stmt);
        free(devices);
        return NULL;
    }

    // 모든 로우를 가져와 배열에 저장
    for (int i = 0; i < *out_count; ++i) {
        int status_fetch = mysql_stmt_fetch(stmt);
        if (status_fetch == 1 || status_fetch == MYSQL_NO_DATA) {
            fprintf(stderr, "[DEVICE_GET_ALL] 레코드를 불러오는데 실패했습니다: %s\n", mysql_stmt_error(stmt));
            mysql_free_result(res_meta);
            mysql_stmt_close(stmt);
            free_devices(devices); // 이미 할당된 메모리 해제
            return NULL;
        }
        
        // 널 종료 문자 추가 및 NULL 처리
        current_device.device_id[str_len[0]] = '\0';
        if (!is_null[1]) current_device.device_name[str_len[1]] = '\0'; else current_device.device_name[0] = '\0';
        if (!is_null[2]) current_device.device_type[str_len[2]] = '\0'; else current_device.device_type[0] = '\0';
        if (!is_null[3]) current_device.arduino_port[str_len[3]] = '\0'; else current_device.arduino_port[0] = '\0';
        if (!is_null[4]) current_device.status[str_len[4]] = '\0'; else current_device.status[0] = '\0';
        if (!is_null[5]) current_device.capabilities[str_len[5]] = '\0'; else current_device.capabilities[0] = '\0';
        if (!is_null[6]) current_device.settings[str_len[6]] = '\0'; else current_device.settings[0] = '\0';
        
        // created_at 및 updated_at (DATETIME) 포맷팅
        // (컬럼 속성상 NULL 불가능하므로 is_null 체크는 생략해도 무방)
        sprintf(current_device.created_at, "%04d-%02d-%02d %02d:%02d:%02d",
                created_at_mysql_time.year,
                created_at_mysql_time.month,
                created_at_mysql_time.day,
                created_at_mysql_time.hour,
                created_at_mysql_time.minute,
                created_at_mysql_time.second);

        sprintf(current_device.updated_at, "%04d-%02d-%02d %02d:%02d:%02d",
                updated_at_mysql_time.year,
                updated_at_mysql_time.month,
                updated_at_mysql_time.day,
                updated_at_mysql_time.hour,
                updated_at_mysql_time.minute,
                updated_at_mysql_time.second);
        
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
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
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
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_UPDATE_STATUS] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}

// --- 5. Update: 장치 정보 업데이트 (`update_device_info`) ---
bool update_device_info(MYSQL* conn, const char* device_id, const char* new_name, const char* new_type,
                        const char* new_arduino_port, const char* new_capabilities, const char* new_settings) {
    MYSQL_STMT *stmt;
    MYSQL_BIND bind[6]; // Max 5 update fields + 1 device_id
    char query[512]; // 충분한 크기로 확장
    int param_count = 0;
    my_bool is_nulls[3]; // for arduino_port, capabilities, settings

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
    if (new_arduino_port != NULL) {
        strcat(query, "arduino_port = ?, ");
        param_count++;
    }
    if (new_capabilities != NULL) {
        strcat(query, "capabilities = ?, ");
        param_count++;
    }
    if (new_settings != NULL) {
        strcat(query, "settings = ?, ");
        param_count++;
    }

    // 업데이트할 필드가 없는 경우
    if (param_count == 0) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] 업데이트할 필드가 없습니다: %s.\n", device_id);
        return false;
    }

    // 마지막 ", " 제거
    query[strlen(query) - 2] = '\0';
    strcat(query, " WHERE device_id = ?");

    stmt = mysql_stmt_init(conn);
    if (!stmt) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(MYSQL_BIND) * (param_count + 1)); // param_count + device_id
    int bind_idx = 0;

    if (new_name != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_name;
        bind[bind_idx].buffer_length = strlen(new_name);
        bind[bind_idx].is_null = 0;
        bind_idx++;
    }
    if (new_type != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_type;
        bind[bind_idx].buffer_length = strlen(new_type);
        bind[bind_idx].is_null = 0;
        bind_idx++;
    }
    if (new_arduino_port != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
        bind[bind_idx].buffer = (char*)new_arduino_port;
        bind[bind_idx].buffer_length = strlen(new_arduino_port);
        is_nulls[0] = (new_arduino_port[0] == '\0'); // 빈 문자열이면 NULL로 처리
        bind[bind_idx].is_null = &is_nulls[0];
        bind_idx++;
    }
    if (new_capabilities != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_LONG_BLOB;
        bind[bind_idx].buffer = (char*)new_capabilities;
        bind[bind_idx].buffer_length = strlen(new_capabilities);
        is_nulls[1] = (new_capabilities[0] == '\0'); // 빈 문자열이면 NULL로 처리
        bind[bind_idx].is_null = &is_nulls[1];
        bind_idx++;
    }
    if (new_settings != NULL) {
        bind[bind_idx].buffer_type = MYSQL_TYPE_LONG_BLOB;
        bind[bind_idx].buffer = (char*)new_settings;
        bind[bind_idx].buffer_length = strlen(new_settings);
        is_nulls[2] = (new_settings[0] == '\0'); // 빈 문자열이면 NULL로 처리
        bind[bind_idx].is_null = &is_nulls[2];
        bind_idx++;
    }
    
    // 마지막 파라미터는 device_id
    bind[bind_idx].buffer_type = MYSQL_TYPE_STRING;
    bind[bind_idx].buffer = (char*)device_id;
    bind[bind_idx].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_UPDATE_INFO] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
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
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_init() 실패했습니다: %s\n", mysql_error(conn));
        return false;
    }

    if (mysql_stmt_prepare(stmt, query, strlen(query))) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_prepare() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    memset(bind, 0, sizeof(bind));
    bind[0].buffer_type = MYSQL_TYPE_STRING;
    bind[0].buffer = (char*)device_id;
    bind[0].buffer_length = strlen(device_id);

    if (mysql_stmt_bind_param(stmt, bind)) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_bind_param() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    if (mysql_stmt_execute(stmt)) {
        fprintf(stderr, "[DEVICE_DELETE] mysql_stmt_execute() 실패했습니다: %s\n", mysql_stmt_error(stmt));
        mysql_stmt_close(stmt);
        return false;
    }

    mysql_stmt_close(stmt);
    return true;
}