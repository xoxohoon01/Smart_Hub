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