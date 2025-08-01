// device_management.h
#ifndef DEVICE_MANAGEMENT_H
#define DEVICE_MANAGEMENT_H

#include <mysql/mysql.h>
#include <stdbool.h>

// 스키마에 따른 최대 길이 정의
#define DEVICE_ID_MAX_LEN 50
#define DEVICE_NAME_MAX_LEN 100
#define DEVICE_TYPE_MAX_LEN 50
#define DEVICE_LOCATION_MAX_LEN 100
#define DEVICE_STATUS_MAX_LEN 20

// Device 구조체 정의
typedef struct {
    char device_id[DEVICE_ID_MAX_LEN + 1];
    char device_name[DEVICE_NAME_MAX_LEN + 1];
    char device_type[DEVICE_TYPE_MAX_LEN + 1];
    char location[DEVICE_LOCATION_MAX_LEN + 1];
    char status[DEVICE_STATUS_MAX_LEN + 1];
    char last_updated[20]; // YYYY-MM-DD HH:MM:SS
} Device;

// --- CRUD 함수 선언 ---

/**
 * @brief 새로운 장치 정보를 데이터베이스에 추가합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 고유 ID
 * @param device_name 장치 이름
 * @param device_type 장치 종류 (예: "LED", "SENSOR", "AC")
 * @param location 장치 설치 위치
 * @param status 장치 현재 상태 (예: "online", "offline", "active")
 * @return 성공 시 true, 실패 시 false
 */
bool add_device(MYSQL* conn, const char* device_id, const char* device_name, const char* device_type, const char* location, const char* status);

/**
 * @brief device_id를 사용하여 특정 장치 정보를 조회합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 조회할 장치 ID
 * @param out_device 조회된 장치 정보를 저장할 Device 구조체 포인터
 * @return 장치 조회 성공 시 true, 실패 또는 장치 없음 시 false
 */
bool get_device_by_id(MYSQL* conn, const char* device_id, Device* out_device);

/**
 * @brief 모든 장치 정보를 조회합니다.
 * 반환된 Device 배열은 호출자가 free_devices 함수로 해제해야 합니다.
 * @param conn MySQL 연결 핸들
 * @param out_count 조회된 장치 레코드의 수를 저장할 포인터
 * @return 조회된 Device 구조체들의 동적 할당 배열 (실패 시 NULL)
 */
Device* get_all_devices(MYSQL* conn, int* out_count);

/**
 * @brief get_all_devices 함수로 할당된 Device 배열의 메모리를 해제합니다.
 * @param devices 해제할 Device 배열의 포인터
 */
void free_devices(Device* devices);

/**
 * @brief 특정 장치의 상태를 업데이트합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 상태를 업데이트할 장치 ID
 * @param new_status 새로운 상태 값
 * @return 성공 시 true, 실패 시 false
 */
bool update_device_status(MYSQL* conn, const char* device_id, const char* new_status);

/**
 * @brief 특정 장치의 정보를 업데이트합니다 (status 제외).
 * @param conn MySQL 연결 핸들
 * @param device_id 정보를 업데이트할 장치 ID
 * @param new_name 새로운 장치 이름 (NULL인 경우 업데이트 안함)
 * @param new_type 새로운 장치 종류 (NULL인 경우 업데이트 안함)
 * @param new_location 새로운 장치 위치 (NULL인 경우 업데이트 안함)
 * @return 성공 시 true, 실패 시 false
 */
bool update_device_info(MYSQL* conn, const char* device_id, const char* new_name, const char* new_type, const char* new_location);

/**
 * @brief device_id를 사용하여 특정 장치 정보를 데이터베이스에서 삭제합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 삭제할 장치 ID
 * @return 성공 시 true, 실패 시 false
 */
bool delete_device(MYSQL* conn, const char* device_id);

#endif // DEVICE_MANAGEMENT_H