// db_connection.h
#ifndef DB_CONNECTION_H
#define DB_CONNECTION_H

#include <mysql/mysql.h> // MySQL C API를 사용하기 위해 필요
#include <stdbool.h>     // bool 타입 사용을 위해 필요

/**
 * @brief MySQL 데이터베이스에 연결합니다.
 *
 * @param host 데이터베이스 호스트 주소 (예: "localhost", "127.0.0.1")
 * @param user 데이터베이스 사용자 이름
 * @param password 데이터베이스 사용자 비밀번호
 * @param db_name 연결할 데이터베이스 이름
 * @return 연결 성공 시 초기화된 MYSQL 핸들 포인터, 실패 시 NULL
 */
MYSQL* db_connect(const char* host, const char* user, const char* password, const char* db_name);

/**
 * @brief MySQL 데이터베이스 연결을 해제합니다.
 *
 * @param conn 해제할 MYSQL 핸들 포인터
 */
void db_disconnect(MYSQL* conn);

#endif // DB_CONNECTION_H