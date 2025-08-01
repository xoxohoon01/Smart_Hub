// db_connection.c
#include <stdio.h>   // fprintf, stderr
#include <stdlib.h>  // exit
#include <mysql/mysql.h> // MySQL C API
#include <stdbool.h> // bool

#include "include/db_connection.h" // 자체 헤더 파일 포함

MYSQL* db_connect(const char* host, const char* user, const char* password, const char* db_name) {
    MYSQL *conn = mysql_init(NULL); // MYSQL 구조체 초기화

    if (conn == NULL) {
        fprintf(stderr, "[DB_CONNECT] mysql_init() failed\n");
        return NULL;
    }

    // 데이터베이스 연결 시도
    if (mysql_real_connect(conn, host, user, password, db_name, 0, NULL, 0) == NULL) {
        fprintf(stderr, "[DB_CONNECT] Failed to connect to database: %s\n", mysql_error(conn));
        mysql_close(conn); // 연결 실패 시 핸들 해제
        return NULL;
    }

    // 문자 집합을 UTF-8로 설정 (한글 처리 등)
    if (mysql_set_character_set(conn, "utf8mb4")) {
        fprintf(stderr, "[DB_CONNECT] Failed to set character set: %s\n", mysql_error(conn));
        mysql_close(conn);
        return NULL;
    }
    
    printf("[DB_CONNECT] Successfully connected to database '%s' as user '%s' on host '%s'\n", db_name, user, host);
    return conn;
}

void db_disconnect(MYSQL* conn) {
    if (conn != NULL) {
        mysql_close(conn); // MySQL 연결 닫기
        printf("[DB_DISCONNECT] Database connection closed.\n");
    }
}