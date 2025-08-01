// main.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>      // time(), localtime(), strftime()
#include <unistd.h>    // sleep()
#include <pthread.h>   // pthread_create, pthread_join
#include <mysql/mysql.h> // MySQL C API

// 이전에 작성한 모듈들의 헤더 파일을 포함합니다.
#include "include/db_connection.h"          // DB 연결 및 해제 함수
#include "include/device_management.h"      // devices 테이블 CRUD
#include "include/sensor_data_management.h" // sensor_readings 테이블 CRUD
#include "include/control_log_management.h" // control_logs 테이블 CRUD
#include "include/analysis_data_management.h" // device_daily_summary 테이블 CRUD (분석 결과 저장)

// 전역 변수로 MySQL 연결 핸들을 선언합니다.
// 여러 스레드가 사용할 경우, 스레드별로 독립적인 연결을 사용하거나
// 적절한 동기화 메커니즘이 필요합니다. 여기서는 분석 스레드용으로 별도 연결을 만듭니다.
MYSQL *main_db_conn = NULL; // 메인 서버 또는 클라이언트 워커 스레드용
MYSQL *analysis_db_conn = NULL; // 분석 스레드 전용

// 분석 스레드 종료를 위한 플래그
volatile bool analysis_thread_running = true;

// 현재 날짜/시간 문자열을 가져오는 유틸리티 함수
void get_current_datetime_str(char* buffer, size_t buffer_size) {
    time_t timer;
    struct tm* tm_info;
    time(&timer);
    tm_info = localtime(&timer);
    strftime(buffer, buffer_size, "%Y-%m-%d %H:%M:%S", tm_info);
}

// 현재 날짜 문자열을 가져오는 유틸리티 함수
void get_current_date_str(char* buffer, size_t buffer_size) {
    time_t timer;
    struct tm* tm_info;
    time(&timer);
    tm_info = localtime(&timer);
    strftime(buffer, buffer_size, "%Y-%m-%d", tm_info);
}

// 특정 일 전의 날짜 문자열을 가져오는 유틸리티 함수
void get_past_date_str(char* buffer, size_t buffer_size, int days_ago) {
    time_t timer;
    struct tm* tm_info;
    time(&timer);
    timer -= (time_t)days_ago * 24 * 60 * 60; // 초 단위로 빼기
    tm_info = localtime(&timer);
    strftime(buffer, buffer_size, "%Y-%m-%d", tm_info);
}

// 특정 시간 전의 날짜/시간 문자열을 가져오는 유틸리티 함수
void get_past_datetime_str(char* buffer, size_t buffer_size, int hours_ago) {
    time_t timer;
    struct tm* tm_info;
    time(&timer);
    timer -= (time_t)hours_ago * 60 * 60; // 초 단위로 빼기
    tm_info = localtime(&timer);
    strftime(buffer, buffer_size, "%Y-%m-%d %H:%M:%S", tm_info);
}


/**
 * @brief 주기적으로 센서 데이터를 분석하고 요약 테이블에 저장하는 스레드 함수
 */
void* analysis_thread_func(void* arg) {
    // 분석 스레드 전용 DB 연결 (main_db_conn과 분리)
    analysis_db_conn = db_connect("localhost", "root", "1234", "smart_hub_db");
    if (!analysis_db_conn) {
        fprintf(stderr, "[ANALYSIS_THREAD] Failed to connect to database. Exiting analysis thread.\n");
        analysis_thread_running = false; // 스레드 종료 플래그 설정
        return NULL;
    }

    printf("[ANALYSIS_THREAD] Analysis thread started.\n");

    while (analysis_thread_running) {
        printf("[ANALYSIS_THREAD] Performing daily data analysis...\n");

        // 1. 현재 날짜 (오늘)와 어제 날짜를 구함 (일별 요약을 위함)
        char current_date_str[11];
        char yesterday_date_str[11];
        get_current_date_str(current_date_str, sizeof(current_date_str));
        get_past_date_str(yesterday_date_str, sizeof(yesterday_date_str), 1); // 어제 날짜

        // 어제 00:00:00 부터 오늘 00:00:00 (전날 23:59:59)까지의 데이터를 분석하는 로직
        char analysis_start_time[20];
        char analysis_end_time[20];
        snprintf(analysis_start_time, sizeof(analysis_start_time), "%s 00:00:00", yesterday_date_str);
        snprintf(analysis_end_time, sizeof(analysis_end_time), "%s 23:59:59", yesterday_date_str);


        // 2. 모든 장치 목록을 조회
        int device_count = 0;
        Device* devices = get_all_devices(analysis_db_conn, &device_count);

        if (devices) {
            printf("[ANALYSIS_THREAD] Found %d devices for analysis.\n", device_count);
            for (int i = 0; i < device_count; ++i) {
                // 각 장치별로 센서 타입(예: TEMPERATURE, HUMIDITY)을 가정하고 분석
                // 실제로는 `sensor_readings`에서 DISTINCT `sensor_type`을 조회해야 정확하지만,
                // 예시를 위해 몇 가지 타입만 지정합니다.
                const char* sensor_types[] = {"TEMPERATURE", "HUMIDITY", "LIGHT"}; // 실제 센서 타입에 따라 변경
                int num_sensor_types = sizeof(sensor_types) / sizeof(sensor_types[0]);

                for (int j = 0; j < num_sensor_types; ++j) {
                    const char* current_device_id = devices[i].device_id;
                    const char* current_sensor_type = sensor_types[j];

                    int reading_count = 0;
                    // 특정 장치, 특정 센서 타입, 특정 기간의 모든 센서 데이터 조회
                    SensorReading* readings = get_sensor_readings_in_period(
                        analysis_db_conn, current_device_id, current_sensor_type,
                        analysis_start_time, analysis_end_time, &reading_count
                    );

                    if (readings && reading_count > 0) {
                        double min_val = readings[0].value;
                        double max_val = readings[0].value;
                        double sum_val = 0.0;

                        for (int k = 0; k < reading_count; ++k) {
                            if (readings[k].value < min_val) min_val = readings[k].value;
                            if (readings[k].value > max_val) max_val = readings[k].value;
                            sum_val += readings[k].value;
                        }
                        double avg_val = sum_val / reading_count;

                        // 분석된 데이터를 device_daily_summary 테이블에 저장 또는 업데이트
                        bool success = add_or_update_device_daily_summary(
                            analysis_db_conn,
                            current_device_id,
                            current_sensor_type,
                            yesterday_date_str, // 어제 날짜에 대한 요약
                            min_val,
                            max_val,
                            avg_val,
                            reading_count
                        );

                        if (success) {
                            printf("[ANALYSIS_THREAD] Summary for Device: %s, Type: %s, Date: %s - Min: %.2f, Max: %.2f, Avg: %.2f, Count: %d\n",
                                   current_device_id, current_sensor_type, yesterday_date_str, min_val, max_val, avg_val, reading_count);
                        } else {
                            fprintf(stderr, "[ANALYSIS_THREAD] Failed to save summary for Device: %s, Type: %s, Date: %s\n",
                                    current_device_id, current_sensor_type, yesterday_date_str);
                        }
                        free_sensor_readings(readings); // 조회된 센서 데이터 메모리 해제
                    } else {
                        printf("[ANALYSIS_THREAD] No sensor data found for Device: %s, Type: %s on Date: %s.\n",
                               current_device_id, current_sensor_type, yesterday_date_str);
                    }
                }
            }
            free_devices(devices); // 조회된 장치 목록 메모리 해제
        } else {
            fprintf(stderr, "[ANALYSIS_THREAD] No devices found or failed to retrieve devices.\n");
        }
        
        // 오래된 로그 및 센서 데이터 정리 (예: 30일 이상된 데이터 삭제)
        printf("[ANALYSIS_THREAD] Deleting old sensor readings (older than 30 days)...\n");
        delete_old_sensor_readings(analysis_db_conn, 30);
        printf("[ANALYSIS_THREAD] Deleting old control logs (older than 30 days)...\n");
        delete_old_control_logs(analysis_db_conn, 30);


        // 다음 분석까지 대기
        printf("[ANALYSIS_THREAD] Analysis complete. Sleeping for 1 hour...\n");
        sleep(3600); // 1시간 (3600초) 대기
        // 실제 운영 환경에서는 매일 자정 등에 실행되도록 스케줄링 로직을 더 정교하게 만들 수 있습니다.
    }

    // 스레드 종료 시 DB 연결 해제
    if (analysis_db_conn) {
        db_disconnect(analysis_db_conn);
        analysis_db_conn = NULL;
    }
    printf("[ANALYSIS_THREAD] Analysis thread terminated.\n");
    return NULL;
}


int main() {
    // MySQL 라이브러리 초기화
    if (mysql_library_init(0, NULL, NULL)) {
        fprintf(stderr, "Could not initialize MySQL client library\n");
        return EXIT_FAILURE;
    }

    // 메인 DB 연결
    main_db_conn = db_connect("localhost", "root", "1234", "smart_hub_db");
    if (!main_db_conn) {
        fprintf(stderr, "Failed to connect to main database.\n");
        mysql_library_end();
        return EXIT_FAILURE;
    }
    printf("Successfully connected to the main database.\n");

    // --- 분석 스레드 시작 ---
    pthread_t analysis_tid;
    if (pthread_create(&analysis_tid, NULL, analysis_thread_func, NULL) != 0) {
        fprintf(stderr, "Failed to create analysis thread.\n");
        db_disconnect(main_db_conn);
        mysql_library_end();
        return EXIT_FAILURE;
    }

    // --- 메인 서버 루프 (클라이언트 연결 대기 및 처리) ---
    printf("\n[MAIN] Smart Hub Server is running. Press Ctrl+C to stop.\n");
    printf("[MAIN] (Placeholder for socket server logic, e.g., accept client connections and create worker threads)\n");

    // 실제 서버라면 이 부분에서 클라이언트 연결을 수락하고,
    // 각 연결에 대해 별도의 워커 스레드를 생성하여 처리하는 로직이 들어갑니다.
    // 여기서는 간단히 무한 루프를 돌면서 서버가 실행 중임을 나타냅니다.
    while (true) {
        // 서버의 주요 작업 수행 (예: 클라이언트 요청 처리, 장치 제어 등)
        // 이 예제에서는 단순 대기
        sleep(5); // 5초마다 대기 (CPU 낭비 방지)
    }

    // --- 서버 종료 및 자원 정리 ---
    // (Ctrl+C 등 시그널 핸들링을 통해 이 부분으로 점프하도록 구성하는 것이 일반적)

    printf("\n[MAIN] Shutting down server...\n");

    // 분석 스레드 종료 요청
    analysis_thread_running = false;
    // 분석 스레드가 종료될 때까지 대기
    pthread_join(analysis_tid, NULL);
    printf("[MAIN] Analysis thread joined.\n");

    // 메인 DB 연결 해제
    db_disconnect(main_db_conn);
    main_db_conn = NULL;
    printf("[MAIN] Main database connection closed.\n");

    // MySQL 라이브러리 종료
    mysql_library_end();
    printf("[MAIN] MySQL client library ended.\n");

    return EXIT_SUCCESS;
}