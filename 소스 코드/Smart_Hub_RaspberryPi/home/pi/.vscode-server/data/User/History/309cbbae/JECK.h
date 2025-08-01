// device_management.h
#ifndef DEVICE_MANAGEMENT_H
#define DEVICE_MANAGEMENT_H

#include <mysql/mysql.h>
#include <stdbool.h>

// 스키마에 따른 최대 길이 정의
#define DEVICE_ID_MAX_LEN 50
#define DEVICE_NAME_MAX_LEN 100
#define DEVICE_TYPE_MAX_LEN 50
#define ARDUINO_PORT_MAX_LEN 50 // 새로 추가된 컬럼
#define DEVICE_STATUS_MAX_LEN 20
#define CAPABILITIES_MAX_LEN 65535 // LONGTEXT는 매우 크지만, C 버퍼에서는 적절히 제한하거나 동적 할당 고려
#define SETTINGS_MAX_LEN 65535     // LONGTEXT
// DATETIME은 YYYY-MM-DD HH:MM:SS\0 이므로 20바이트
#define DATETIME_STR_LEN 20

// Device 구조체 정의
typedef struct {
    char device_id[DEVICE_ID_MAX_LEN + 1];
    char device_name[DEVICE_NAME_MAX_LEN + 1];
    char device_type[DEVICE_TYPE_MAX_LEN + 1];
    char arduino_port[ARDUINO_PORT_MAX_LEN + 1]; // 새로 추가
    char status[DEVICE_STATUS_MAX_LEN + 1];
    char capabilities[CAPABILITIES_MAX_LEN + 1]; // 새로 추가
    char settings[SETTINGS_MAX_LEN + 1];         // 새로 추가
    char created_at[DATETIME_STR_LEN];           // DB 자동 관리
    char updated_at[DATETIME_STR_LEN];           // DB 자동 관리
} Device;

// --- CRUD 함수 선언 ---

/**
 * @brief 새로운 장치 정보를 데이터베이스에 추가합니다.
 * created_at, updated_at은 DB에서 자동 관리됩니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 장치 고유 ID
 * @param device_name 장치 이름
 * @param device_type 장치 종류
 * @param arduino_port 아두이노 포트 (NULL 또는 빈 문자열 허용)
 * @param status 장치 현재 상태
 * @param capabilities 장치 기능 (JSON/XML 등, NULL 또는 빈 문자열 허용)
 * @param settings 장치 설정 (JSON/XML 등, NULL 또는 빈 문자열 허용)
 * @return 성공 시 true, 실패 시 false
 */
bool add_device(MYSQL* conn, const char* device_id, const char* device_name, const char* device_type,
                const char* arduino_port, const char* status, const char* capabilities, const char* settings);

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
 * @brief 특정 장치의 정보를 업데이트합니다 (status, created_at, updated_at 제외).
 * NULL 또는 빈 문자열을 전달하여 해당 필드를 업데이트하지 않거나 NULL로 설정할 수 있습니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 정보를 업데이트할 장치 ID
 * @param new_name 새로운 장치 이름 (NULL인 경우 업데이트 안함)
 * @param new_type 새로운 장치 종류 (NULL인 경우 업데이트 안함)
 * @param new_arduino_port 새로운 아두이노 포트 (NULL인 경우 업데이트 안함)
 * @param new_capabilities 새로운 기능 문자열 (NULL인 경우 업데이트 안함)
 * @param new_settings 새로운 설정 문자열 (NULL인 경우 업데이트 안함)
 * @return 성공 시 true, 실패 시 false
 */
bool update_device_info(MYSQL* conn, const char* device_id, const char* new_name, const char* new_type,
                        const char* new_arduino_port, const char* new_capabilities, const char* new_settings);

/**
 * @brief device_id를 사용하여 특정 장치 정보를 데이터베이스에서 삭제합니다.
 * @param conn MySQL 연결 핸들
 * @param device_id 삭제할 장치 ID
 * @return 성공 시 true, 실패 시 false
 */
bool delete_device(MYSQL* conn, const char* device_id);

#endif // DEVICE_MANAGEMENT_H