// main.c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>      // time(), localtime(), strftime()
#include <unistd.h>    // sleep()
#include <pthread.h>   // pthread_create, pthread_join
#include <mysql/mysql.h> // MySQL C API
#include <signal.h>    // signal handling for graceful shutdown
#include <stdbool.h>   // bool type

// 이전에 작성한 모듈들의 헤더 파일을 포함합니다.
#include "DB_connection.h"          // DB 연결 및 해제 함수
#include "device_management.h"      // devices 테이블 CRUD
#include "sensor_data_management.h" // sensor_readings 테이블 CRUD
#include "control_log_management.h" // control_logs 테이블 CRUD
#include "analysis_data_management.h" // device_daily_summary 테이블 CRUD (분석 결과 저장)
#include "thread_manager.h"         // 스레드 관리 모듈 추가

// 전역 변수로 MySQL 연결 핸들을 선언합니다.
// thread_manager.c 에서 extern 으로 이 변수를 사용합니다.
MYSQL *main_db_conn = NULL; // 메인 서버 또는 클라이언트 워커 스레드용
MYSQL *analysis_db_conn = NULL; // 분석 스레드 전용

// 분석 스레드 종료를 위한 플래그
volatile bool analysis_thread_running = true;

// Ctrl+C (SIGINT) 시그널 핸들링을 위한 플래그
volatile sig_atomic_t server_running = 1;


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
void* analysis_thread_func(void* arg)
{
    // 분석 스레드 전용 DB 연결 (main_db_conn과 분리)
    analysis_db_conn = db_connect("localhost", "root", "1234", "smart_hub_db");
    if (!analysis_db_conn)
    {
        fprintf(stderr, "[ANALYSIS_THREAD] DB연결에 실패했습니다. 분석 스레드를 종료합니다.\n");
        analysis_thread_running = false; // 스레드 종료 플래그 설정
        return NULL;
    }

    printf("[ANALYSIS_THREAD] 분석 스레드가 시작됐습니다.\n");

    while (analysis_thread_running)
    {
        printf("[ANALYSIS_THREAD] 오늘의 분석을 시작합니다.\n");

        // 1. 현재 날짜 (오늘)와 어제 날짜를 구함 (일별 요약을 위함)
        char current_date_str[11];
        char yesterday_date_str[11];
        get_current_date_str(current_date_str, sizeof(current_date_str));
        get_past_date_str(yesterday_date_str, sizeof(yesterday_date_str), 1); // 어제 날짜

        // 어제 00:00:00 부터 오늘 00:00:00 (전날 23:59:59)까지의 데이터를 분석하는 로직
        char analysis_start_time[20];
        char analysis_end_time[20];
        // 실제 분석은 어제의 데이터를 하는 것이 맞으므로 yesterday_date_str 사용
        snprintf(analysis_start_time, sizeof(analysis_start_time), "%s 00:00:00", yesterday_date_str);
        snprintf(analysis_end_time, sizeof(analysis_end_time), "%s 23:59:59", yesterday_date_str);


        // 2. 모든 장치 목록을 조회
        int device_count = 0;
        Device* devices = get_all_devices(analysis_db_conn, &device_count);

        if (devices)
        {
            printf("[ANALYSIS_THREAD] %d 개의 장치에 대한 분석을 시작합니다.\n", device_count);
            for (int i = 0; i < device_count; ++i)
            {
                // 각 장치별로 센서 타입(예: TEMPERATURE, HUMIDITY)을 가정하고 분석
                // 실제로는 `sensor_readings`에서 DISTINCT `sensor_type`을 조회해야 정확하지만,
                // 예시를 위해 몇 가지 타입만 지정합니다.
                const char* sensor_types[] = {"TEMPERATURE", "HUMIDITY", "LIGHT"}; // 실제 센서 타입에 따라 변경
                int num_sensor_types = sizeof(sensor_types) / sizeof(sensor_types[0]);

                for (int j = 0; j < num_sensor_types; ++j)
                {
                    const char* current_device_id = devices[i].device_id;
                    const char* current_sensor_type = sensor_types[j];

                    int reading_count = 0;
                    // 특정 장치, 특정 센서 타입, 특정 기간의 모든 센서 데이터 조회
                    SensorReading* readings = get_sensor_readings_in_period(
                        analysis_db_conn, current_device_id, current_sensor_type,
                        analysis_start_time, analysis_end_time, &reading_count
                    );

                    if (readings && reading_count > 0)
                    {
                        double min_val = readings[0].value;
                        double max_val = readings[0].value;
                        double sum_val = 0.0;

                        for (int k = 0; k < reading_count; ++k)
                        {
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

                        if (success)
                        {
                            printf("[ANALYSIS_THREAD] 장치 '%s'의 분석 결과 저장: Type: %s, Date: %s - Min: %.2f, Max: %.2f, Avg: %.2f, Count: %d\n",
                                   current_device_id, current_sensor_type, yesterday_date_str, min_val, max_val, avg_val, reading_count);
                        }
                        else
                        {
                            fprintf(stderr, "[ANALYSIS_THREAD] 장치 '%s'의 분석 결과 저장 실패: Type: %s, Date: %s\n",
                                    current_device_id, current_sensor_type, yesterday_date_str);
                        }
                        free_sensor_readings(readings); // 조회된 센서 데이터 메모리 해제
                    }
                    else
                    {
                        printf("[ANALYSIS_THREAD] 장치 '%s'의 센서 데이터를 찾을 수 없습니다. Type: %s on Date: %s.\n",
                               current_device_id, current_sensor_type, yesterday_date_str);
                    }
                }
            }
            free_devices(devices); // 조회된 장치 목록 메모리 해제
        }
        else
        {
            fprintf(stderr, "[ANALYSIS_THREAD] 장치 목록을 불러오는데 실패했거나 장치가 없습니다.\n");
        }
        
        // 오래된 로그 및 센서 데이터 정리 (예: 30일 이상된 데이터 삭제)
        printf("[ANALYSIS_THREAD] 오래된 센서 데이터를 정리합니다. (30일 이상된 데이터)\n");
        delete_old_sensor_readings(analysis_db_conn, 30);
        printf("[ANALYSIS_THREAD] 오래된 제어 로그 데이터를 정리합니다. (30일 이상된 데이터)\n");
        delete_old_control_logs(analysis_db_conn, 30);


        // 다음 분석까지 대기
        printf("[ANALYSIS_THREAD] 분석을 완료했습니다. 다음 분석까지 1시간 대기합니다.\n");
        // Ctrl+C 시그널을 받으면 바로 종료될 수 있도록 sleep 대신 짧은 주기 sleep + 플래그 확인
        for (int i = 0; i < 3600 / 5 && analysis_thread_running; ++i) { // 1시간 (3600초) 대기, 5초마다 확인
            sleep(5); 
        }
        // 실제 운영 환경에서는 매일 자정 등에 실행되도록 스케줄링 로직을 더 정교하게 만들 수 있습니다.
    }

    // 스레드 종료 시 DB 연결 해제
    if (analysis_db_conn) {
        db_disconnect(analysis_db_conn);
        analysis_db_conn = NULL;
    }
    printf("[ANALYSIS_THREAD] 분석 스레드가 종료되었습니다.\n");
    return NULL;
}

// Ctrl+C 시그널 핸들러
void sigint_handler(int signum)
{
    printf("\n[MAIN] SIGINT (Ctrl+C) 신호가 감지되었습니다. 서버를 종료합니다...\n");
    server_running = 0; // 메인 루프 종료 플래그 설정
    analysis_thread_running = false; // 분석 스레드 종료 플래그 설정
    cleanup_threads_and_resources(); // thread_manager의 정리 함수 호출
}


int main()
{
    // SIGINT 시그널 핸들러 등록
    signal(SIGINT, sigint_handler);

    // MySQL 라이브러리 초기화
    if (mysql_library_init(0, NULL, NULL))
    {
        fprintf(stderr, "MySQL client 라이브러리 초기화에 실패했습니다.\n");
        return EXIT_FAILURE;
    }

    // 메인 DB 연결
    main_db_conn = db_connect("localhost", "root", "1234", "smart_hub_db");
    if (!main_db_conn)
    {
        fprintf(stderr, "DB 연결에 실패했습니다.\n");
        mysql_library_end();
        return EXIT_FAILURE;
    }
    printf("[MAIN] 메인 DB 연결 성공.\n");

    // --- 분석 스레드 시작 ---
    pthread_t analysis_tid;
    if (pthread_create(&analysis_tid, NULL, analysis_thread_func, NULL) != 0)
    {
        fprintf(stderr, "분석 스레드 생성에 실패했습니다.\n");
        db_disconnect(main_db_conn);
        mysql_library_end();
        return EXIT_FAILURE;
    }
    printf("[MAIN] 분석 스레드 시작 요청.\n");

    // --- 스레드 관리 모듈을 통해 TCP 서버 리스너 스레드 시작 ---
    // 아두이노 시리얼 리더 스레드 관련 호출 제거됨
    // const char* arduino_port = "/dev/ttyACM4"; // 실제 아두이노 연결 포트에 따라 변경 필요
    // int arduino_baud_rate = 9600; 
    // start_arduino_reader_thread(arduino_port, arduino_baud_rate); // 이 줄을 제거 또는 주석 처리
    // printf("[MAIN] 아두이노 리더 스레드 시작 요청.\n"); // 이 줄을 제거 또는 주석 처리

    // TCP 서버 포트 (예시)
    int tcp_server_port = 8080;
    start_tcp_server_listener_thread(tcp_server_port);
    printf("[MAIN] TCP 서버 리스너 스레드 시작 요청. 포트: %d\n", tcp_server_port);


    printf("\n[MAIN] Smart Hub 서버가 실행중입니다. Ctrl+C를 눌러 중지할 수 있습니다.\n");

    // 메인 서버 루프: server_running 플래그가 0이 될 때까지 대기
    while (server_running)
    {
        // 메인 스레드는 다른 스레드들의 작업을 방해하지 않으면서
        // 서버의 전체적인 상태를 모니터링하거나 주기적인 작업을 수행할 수 있습니다.
        sleep(1); // CPU 사용량 줄이기
    }

    // --- 서버 종료 및 자원 정리 ---
    printf("\n[MAIN] 서버 종료 프로세스 시작...\n");

    // 분석 스레드 종료 요청 (시그널 핸들러에서 이미 설정되었을 수 있지만 다시 확인)
    analysis_thread_running = false;
    if (pthread_join(analysis_tid, NULL) == 0)
    {
        printf("[MAIN] 분석 스레드 종료 완료.\n");
    }
    else
    {
        fprintf(stderr, "[MAIN] 분석 스레드 종료 대기 실패.\n");
    }

    // thread_manager 내부의 스레드들은 cleanup_threads_and_resources()에서 join/정리됩니다.
    // 시그널 핸들러에서 이미 호출되었으므로, 여기서는 추가로 호출할 필요가 없습니다.
    // 만약 시그널 핸들러 없이 종료하는 로직이라면, 여기서도 호출해야 합니다.

    // 메인 DB 연결 해제
    if (main_db_conn)
    {
        db_disconnect(main_db_conn);
        main_db_conn = NULL;
        printf("[MAIN] 메인 DB 연결 해제 완료.\n");
    }

    // MySQL 라이브러리 종료
    mysql_library_end();
    printf("[MAIN] MySQL 라이브러리 종료 완료.\n");

    printf("[MAIN] 서버가 완전히 종료되었습니다.\n");
    return EXIT_SUCCESS;
}