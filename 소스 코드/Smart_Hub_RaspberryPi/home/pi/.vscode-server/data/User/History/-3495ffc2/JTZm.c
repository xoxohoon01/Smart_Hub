#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <wiringPi.h>
#include <wiringSerial.h>
#include <stdlib.h>
#include "mysql.h"
#include <time.h>
// MySQL DB를 초기화 하고 사용할 수 있도록 연결하는 함수
int initDB(
    YSQL * mysql,
    const char * host,
    const char * id,
    const char * pw,
    const char * db)
{
    printf("(i) initDB called, host=%s, id=%s, pw=%s, db=%s\n", host, id, pw, db);
    mysql_init(mysql); // DB 초기화
    if(mysql_real_connect(mysql, host, id, pw, db,0,NULL,0)) // DB 접속
    {
        printf("(i) mysql_real_connect success\n"); return 0; // 성공
    }
    printf("(!) mysql_real_connect failed\n");
    return -1; // 실패
}

// DB에 쓰는 함수 - 정수형 인자 5개는 DB Table의 각 field라고 가정
int writeDB(MYSQL * mysql, int door, int gas, int flame, int fan, int pin)
{ char strQuery[255]=""; // 쿼리 작성에 사용할 버퍼
    // 삽입 쿼리 작성, time 필드는 DATE 타입의 현재 시각 sprintf(strQuery, "INSERT INTO twoteam(id, door, gas, flame, fan, pin, time) values(null, %d, %d, %d, %d, %d, now())", door, gas, flame, fan, pin);
    int res = mysql_query(mysql, strQuery); // 삽입 쿼리의 실행
    if (!res) // 성공 { printf("(i) inserted %lu rows.\n", (unsigned long)mysql_affected_rows(mysql)); } else // 실패 { fprintf(stderr, "(!) insert error %d : %s\n", mysql_errno(mysql), mysql_error(mysql)); return -1; }
        return 0;
}