#include "thread_manager.h"
#include "sensor_data_management.h" // sensor_readings 테이블에 데이터를 추가하기 위함
#include "control_log_management.h" // 제어 로그를 추가하기 위함 (가정)

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>     // sleep
// #include <fcntl.h>      // for file control options like O_RDWR (이제 필요 없음)
// #include <termios.h>    // for serial port settings (이제 필요 없음)
#include <sys/socket.h> // for socket programming
#include <arpa/inet.h>  // for inet_ntop
#include <errno.h>      // for errno

// 외부에서 정의된 DB 연결 핸들 (main.c의 전역 변수를 사용)
// 이 부분은 main.c의 MYSQL *main_db_conn = NULL; 과 연결됩니다.
extern MYSQL *main_db_conn;

// --- 전역 변수 (thread_manager.c 내부에서 관리) ---
// static int arduino_serial_fd = -1; // 아두이노 시리얼 포트 파일 디스크립터 (제거됨)
static int server_socket_fd = -1;  // TCP 서버 소켓 파일 디스크립터

// 스레드 핸들
// static pthread_t arduino_reader_tid; // 제거됨
static pthread_t tcp_listener_tid;

// 스레드 실행 상태 플래그
// static volatile bool arduino_reader_thread_running = false; // 제거됨
static volatile bool tcp_listener_thread_running = false;

// 아두이노 최신 데이터 및 뮤텍스 정의 (제거됨)
// char arduino_latest_data[256] = "No data yet from Arduino";
// pthread_mutex_t arduino_data_mutex;

// --- 유틸리티 함수 (내부 사용) ---
// 문자열에서 개행 문자 제거
static void trim_newline(char *str) {
    str[strcspn(str, "\n")] = 0; // Remove newline character
    str[strcspn(str, "\r")] = 0; // Remove carriage return character
}

// --- 스레드 함수 정의 ---

// /**
//  * @brief 아두이노 시리얼 포트에서 데이터를 읽고 DB에 저장하는 스레드 함수 (제거됨)
//  * @param arg 시리얼 포트 경로 (char*)
//  */
// void* arduino_reader_thread_func(void* arg) {
//     // 이 함수 전체 내용이 제거됩니다.
//     return NULL;
// }


/**
 * @brief TCP 클라이언트 요청을 처리하는 워커 스레드 함수
 */
void* client_worker_thread_func(void* arg) {
    int client_socket = *(int*)arg;
    free(arg); // 동적으로 할당된 소켓 디스크립터 메모리 해제
    
    char client_ip[INET_ADDRSTRLEN];
    struct sockaddr_in client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    getpeername(client_socket, (struct sockaddr*)&client_addr, &client_addr_len);
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, sizeof(client_ip));
    printf("[TCP_WORKER] 클라이언트 %s:%d 연결됨 (소켓: %d)\n", client_ip, ntohs(client_addr.sin_port), client_socket);

    char buffer[1024];
    int bytes_read;

    while ((bytes_read = recv(client_socket, buffer, sizeof(buffer) - 1, 0)) > 0) {
        buffer[bytes_read] = '\0';
        trim_newline(buffer); // 개행 문자 제거

        printf("[TCP_WORKER] 클라이언트 %s:%d (소켓: %d) 요청: '%s'\n", client_ip, ntohs(client_addr.sin_port), client_socket, buffer);

        // 요청 처리 로직 (예: "SENSOR:device_id:type:value:unit" 요청 처리)
        if (strncmp(buffer, "SENSOR:", 7) == 0) { // SENSOR:device_id:type:value:unit 형식으로 가정
            char device_id[64];
            char sensor_type[64];
            double value;
            char unit[16];

            // 예: "SENSOR:ARDUINO_01:TEMPERATURE:25.5:C"
            if (sscanf(buffer, "SENSOR:%[^:]:%[^:]:%lf:%s", device_id, sensor_type, &value, unit) == 4) {
                if (main_db_conn != NULL) {
                    if (add_sensor_reading(main_db_conn, device_id, sensor_type, value, unit)) {
                        printf("[TCP_WORKER] 센서 데이터 저장: DeviceID=%s, Type=%s, Value=%.2f %s\n", device_id, sensor_type, value, unit);
                        send(client_socket, "SENSOR_DATA_SUCCESS\n", strlen("SENSOR_DATA_SUCCESS\n"), 0);
                    } else {
                        fprintf(stderr, "[TCP_WORKER] 센서 데이터 저장 실패: DeviceID=%s\n", device_id);
                        send(client_socket, "SENSOR_DATA_FAIL\n", strlen("SENSOR_DATA_FAIL\n"), 0);
                    }
                } else {
                    fprintf(stderr, "[TCP_WORKER] DB 연결 없음. 센서 데이터 기록 불가.\n");
                    send(client_socket, "DB_ERROR\n", strlen("DB_ERROR\n"), 0);
                }
            } else {
                send(client_socket, "INVALID_SENSOR_FORMAT\n", strlen("INVALID_SENSOR_FORMAT\n"), 0);
            }
        }
        else if (strncmp(buffer, "CONTROL:", 8) == 0) {
            // "CONTROL:device_id:action:value" 와 같은 형태 파싱
            char device_id[64];
            char action[64];
            char value_str[64];

            if (sscanf(buffer, "CONTROL:%[^:]:%[^:]:%s", device_id, action, value_str) == 3) {
                // 현재 시간을 가져오는 유틸리티 함수 사용 (main.c에 있는 get_current_datetime_str 함수)
                char current_datetime[20];
                get_current_datetime_str(current_datetime, sizeof(current_datetime));

                // 제어 로그 DB 저장 (main_db_conn 사용)
                if (main_db_conn != NULL) {
                    const char* status = "SUCCESS"; // 초기 상태는 성공으로 가정
                    const char* source = "TCP_CLIENT"; // 요청 출처
                    const char* error_msg = "";     // 초기 에러 메시지는 없음

                    if (add_control_log(main_db_conn, device_id, action, value_str, status, source, error_msg)) {
                        printf("[TCP_WORKER] 제어 요청 기록: DeviceID=%s, Action=%s, Value=%s, Status:%s, Source:%s\n", 
                               device_id, action, value_str, status, source);
                        send(client_socket, "CONTROL_SUCCESS\n", strlen("CONTROL_SUCCESS\n"), 0);
                    } else {
                        status = "FAIL";
                        error_msg = "DB_OPERATION_FAILED";
                        fprintf(stderr, "[TCP_WORKER] 제어 요청 기록 실패: DeviceID=%s, Error: %s\n", device_id, error_msg);
                        // 실패 로그도 기록
                        add_control_log(main_db_conn, device_id, action, value_str, status, source, error_msg); 
                        send(client_socket, "CONTROL_FAIL\n", strlen("CONTROL_FAIL\n"), 0);
                    }
                } else {
                    fprintf(stderr, "[TCP_WORKER] DB 연결 없음. 제어 요청 기록 불가.\n");
                    send(client_socket, "DB_ERROR\n", strlen("DB_ERROR\n"), 0);
                }
            } else {
                send(client_socket, "INVALID_CONTROL_FORMAT\n", strlen("INVALID_CONTROL_FORMAT\n"), 0);
            }
        }
        // 다른 명령어 처리 로직 추가 가능
        else {
            send(client_socket, "UNKNOWN_COMMAND\n", strlen("UNKNOWN_COMMAND\n"), 0);
        }
    }

    if (bytes_read == 0) {
        printf("[TCP_WORKER] 클라이언트 %s:%d 연결 종료 (소켓: %d)\n", client_ip, ntohs(client_addr.sin_port), client_socket);
    } else {
        perror("[TCP_WORKER] recv 오류");
    }
    close(client_socket);
    return NULL;
}


/**
 * @brief TCP 클라이언트 연결을 수락하고 워커 스레드를 생성하는 리스너 스레드 함수
 */
void* tcp_server_listener_thread_func(void* arg) {
    int port = *(int*)arg;
    free(arg); // 동적으로 할당된 포트 메모리 해제

    printf("[TCP_LISTENER] TCP 서버 리스너 스레드 시작. 포트: %d\n", port);

    server_socket_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (server_socket_fd == -1) {
        perror("[TCP_LISTENER] 소켓 생성 실패");
        tcp_listener_thread_running = false;
        return NULL;
    }

    // SO_REUSEADDR 옵션 설정 (서버 재시작 시 포트 바로 사용 가능)
    int optval = 1;
    if (setsockopt(server_socket_fd, SOL_SOCKET, SO_REUSEADDR, &optval, sizeof(optval)) < 0) {
        perror("[TCP_LISTENER] setsockopt 실패");
        close(server_socket_fd);
        server_socket_fd = -1;
        tcp_listener_thread_running = false;
        return NULL;
    }

    struct sockaddr_in server_addr;
    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY; // 모든 인터페이스에서 연결 수락
    server_addr.sin_port = htons(port);

    if (bind(server_socket_fd, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("[TCP_LISTENER] 바인드 실패");
        close(server_socket_fd);
        server_socket_fd = -1;
        tcp_listener_thread_running = false;
        return NULL;
    }

    if (listen(server_socket_fd, 5) == -1) { // 최대 5개 대기열
        perror("[TCP_LISTENER] 리슨 실패");
        close(server_socket_fd);
        server_socket_fd = -1;
        tcp_listener_thread_running = false;
        return NULL;
    }

    printf("[TCP_LISTENER] TCP 서버가 %d 포트에서 클라이언트 연결을 대기 중입니다...\n", port);

    struct sockaddr_in client_addr;
    socklen_t client_addr_len = sizeof(client_addr);
    
    while (tcp_listener_thread_running) {
        int* client_socket_ptr = (int*)malloc(sizeof(int));
        if (client_socket_ptr == NULL) {
            perror("[TCP_LISTENER] 클라이언트 소켓 메모리 할당 실패");
            sleep(1); // 잠시 대기 후 재시도
            continue;
        }

        // accept()는 블로킹 함수. 스레드 종료 플래그로 종료될 수 있도록 처리 필요
        // select() 또는 non-blocking accept()를 사용하여 플래그 확인 주기적으로 할 수 있음
        *client_socket_ptr = accept(server_socket_fd, (struct sockaddr*)&client_addr, &client_addr_len);
        if (*client_socket_ptr == -1) {
            // errno == EINTR (시그널로 인해 중단) 또는 다른 오류
            if (tcp_listener_thread_running) { // 스레드 종료 요청이 아니라면 오류
                perror("[TCP_LISTENER] 클라이언트 연결 수락 실패");
            }
            free(client_socket_ptr); // 할당된 메모리 해제
            break; // accept 실패 시 (종료 요청 포함) 루프 종료
        }

        pthread_t client_tid;
        if (pthread_create(&client_tid, NULL, client_worker_thread_func, (void*)client_socket_ptr) != 0) {
            perror("[TCP_LISTENER] 클라이언트 워커 스레드 생성 실패");
            close(*client_socket_ptr); // 스레드 생성 실패 시 소켓 닫기
            free(client_socket_ptr);
        } else {
            pthread_detach(client_tid); // 스레드 독립적으로 실행, 종료 시 자원 자동 해제
        }
    }

    if (server_socket_fd != -1) {
        close(server_socket_fd);
        server_socket_fd = -1;
    }
    printf("[TCP_LISTENER] TCP 서버 리스너 스레드 종료.\n");
    return NULL;
}


// --- 외부에서 호출될 스레드 시작 및 정리 함수 정의 ---

// /**
//  * @brief 아두이노 시리얼 리더 스레드를 시작합니다. (제거됨)
//  * @param serial_port_path 시리얼 포트 경로 (예: "/dev/ttyUSB0")
//  * @param baud_rate 통신 속도 (예: 9600)
//  */
// void start_arduino_reader_thread(const char* serial_port_path, int baud_rate) {
//     // 이 함수 전체 내용이 제거됩니다.
// }

/**
 * @brief TCP 서버 리스너 스레드를 시작합니다.
 * @param port 서버가 리슨할 포트 번호
 */
void start_tcp_server_listener_thread(int port) {
    int* port_ptr = (int*)malloc(sizeof(int));
    if (port_ptr == NULL) {
        perror("포트 메모리 할당 실패");
        return;
    }
    *port_ptr = port;

    tcp_listener_thread_running = true;
    if (pthread_create(&tcp_listener_tid, NULL, tcp_server_listener_thread_func, (void*)port_ptr) != 0) {
        perror("[THREAD_MANAGER] TCP 리스너 스레드 생성 실패");
        tcp_listener_thread_running = false;
        free(port_ptr);
    }
    // pthread_detach(tcp_listener_tid); // detach 대신 join으로 나중에 종료 대기
}

/**
 * @brief 모든 스레드를 정리하고 자원을 해제합니다.
 * 서버 종료 시 호출되어야 합니다.
 */
void cleanup_threads_and_resources() {
    printf("[THREAD_MANAGER] 모든 스레드 종료 요청 및 자원 정리 시작...\n");

    // 각 스레드에 종료 플래그 설정
    // arduino_reader_thread_running = false; // 제거됨
    tcp_listener_thread_running = false;

    // TCP 서버 소켓 닫기: accept() 블로킹을 해제하여 스레드가 종료되도록 함
    if (server_socket_fd != -1) {
        // TCP 서버의 listen 소켓에 종료 시그널 보내기
        // 이는 accept()가 블로킹 상태일 때 깨어나도록 합니다.
        // 연결이 맺어지지 않은 상태에서 close만으로는 accept가 바로 리턴되지 않을 수 있습니다.
        // shutdown 먼저 호출 후 close
        if (shutdown(server_socket_fd, SHUT_RDWR) == -1 && errno != ENOTCONN) {
            perror("[THREAD_MANAGER] TCP 서버 소켓 shutdown 실패");
        }
        if (close(server_socket_fd) == -1) {
             perror("[THREAD_MANAGER] TCP 서버 소켓 close 실패");
        }
        server_socket_fd = -1;
    }

    // 시리얼 포트 닫기: read() 블로킹을 해제하여 스레드가 종료되도록 함 (제거됨)
    // if (arduino_serial_fd != -1) {
    //     if (close(arduino_serial_fd) == -1) {
    //         perror("[THREAD_MANAGER] 아두이노 시리얼 포트 close 실패");
    //     }
    //     arduino_serial_fd = -1;
    // }

    // 각 스레드가 종료될 때까지 대기 (join)
    // pthread_join은 스레드가 이미 종료되었거나 detach된 경우 실패할 수 있습니다.
    // 스레드 생성 성공 여부를 확인하여 join을 시도하는 것이 더 견고합니다.
    // if (arduino_reader_tid != 0 && pthread_join(arduino_reader_tid, NULL) == 0) { // 제거됨
    //     printf("[THREAD_MANAGER] 아두이노 리더 스레드 종료 완료.\n");
    //     arduino_reader_tid = 0; // 조인 완료 표시
    // } else if (arduino_reader_tid != 0) {
    //     fprintf(stderr, "[THREAD_MANAGER] 아두이노 리더 스레드 종료 대기 실패 또는 이미 종료됨.\n");
    // }

    if (tcp_listener_tid != 0 && pthread_join(tcp_listener_tid, NULL) == 0) {
        printf("[THREAD_MANAGER] TCP 리스너 스레드 종료 완료.\n");
        tcp_listener_tid = 0; // 조인 완료 표시
    } else if (tcp_listener_tid != 0) {
        fprintf(stderr, "[THREAD_MANAGER] TCP 리스너 스레드 종료 대기 실패 또는 이미 종료됨.\n");
    }

    // 뮤텍스 해제 (아두이노 시리얼 데이터와 관련된 뮤텍스이므로 제거될 수 있음)
    // 만약 다른 용도로 뮤텍스가 사용된다면 유지해야 합니다.
    // 현재는 arduino_latest_data와 관련된 뮤텍스였으므로 함께 제거합니다.
    // if (pthread_mutex_destroy(&arduino_data_mutex) != 0) { // 제거됨
    //     perror("[THREAD_MANAGER] 뮤텍스 해제 실패 (이미 해제되었거나 초기화되지 않았을 수 있음)");
    // } else {
    //     printf("[THREAD_MANAGER] 뮤텍스 해제 완료.\n");
    // }

    printf("[THREAD_MANAGER] 모든 스레드 자원 정리 완료.\n");
}