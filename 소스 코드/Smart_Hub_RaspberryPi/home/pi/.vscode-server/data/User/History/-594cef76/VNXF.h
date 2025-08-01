#ifndef THREAD_MANAGER_H
#define THREAD_MANAGER_H

#include <pthread.h>
#include <stdbool.h>
#include <mysql/mysql.h> // For MYSQL* type

// 외부에서 접근할 수 있는 최신 아두이노 데이터
extern char arduino_latest_data[256];
extern pthread_mutex_t arduino_data_mutex; // 아두이노 데이터 접근을 위한 뮤텍스

// DB 연결 핸들 (main.c에서 전역으로 선언된 것을 사용)
extern MYSQL *main_db_conn;

// 스레드 시작 함수들
void start_arduino_reader_thread(const char* serial_port_path, int baud_rate);
void start_tcp_server_listener_thread(int port);

// 모든 스레드를 정리하고 자원을 해제하는 함수
void cleanup_threads_and_resources();

#endif // THREAD_MANAGER_H