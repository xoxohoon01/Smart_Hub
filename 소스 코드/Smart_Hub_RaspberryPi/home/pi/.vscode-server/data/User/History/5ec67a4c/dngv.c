#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <wiringPi.h>
#include <wiringSerial.h>
#include <stdlib.h>
#include "mysql.h"
#include <time.h>
// extern이란 여기는 없지만 다른파일 어딘가에는 있다는 뜻입니다.
// 아래 4개 함수는 사실 ControlDB.c 파일에 구현되어 있습니다. 
extern int initDB(MYSQL*, const char * host, const char * id, const char * pw, const char * db);
extern int writeDB(MYSQL*, int door, int gas, int flame, int fan, int pin);
extern int readDB(MYSQL*, char * buff, int size, int idRow); extern int closeDB(MYSQL *);
extern int addDeviceDB(MYSQL* mysql, char* device_id, char* device_name, char* device_type);
extern int retrieveDataFromDB(MYSQL *mysql, char *buf, size_t buf_size,
                       const char *table_name, const char *pk_column_name, int pk_value_int,
                       const char *columns_to_select);

int main()
{
    printf("(i) This is a test program for the ControlDB.\n"); // 인삿말

    MYSQL mysql; // mysql DB의 연결 상태를 관리할 구조체 변수 생성

    // DB에 연결해보자. 로컬에 접속하고, id는 root, 비번은 12341, DB명은 ssw 이다.
    if(initDB(&mysql, "localhost","root","1234","smart_hub_db")<0)
    {
        printf("(!) initDB failed\n"); // 실패
        return -1;
    }
    else 
    {
        printf("(i) initDB successd!\n"); // 성공
    }
    int pin = 6; // 추가적으로 필요한 필드(별거 아님;)

    // DB에 쓰기 - 성공 시 0, 실패 시 -1 반홖
    int res = addDeviceDB(&mysql, "AC001", "에어컨01", "AIR_CONDITIONER");

    if(res<0)
    {
        printf("(!) writeDB failed\n");
        return -1;
    }
    else
    {
        printf("(i) writeDB success!, \n");
    }
    // 이제 삽입한 row의 값을 다시 읽어와 보자.
    char buf[256]=""; // 결과를 받아올 문자열 버퍼
    int rowId = 1; // 테스트로 id가 1인 row의 값을 읽어온다.
    //res = readDB(&mysql, buf, 256, 'AC001'); // 읽기 실행 
    res = retrieveDataFromDB(&mysql, buf, 256, 'devices', 'device_id', 'AC001', "device_name, device_type");
    if(res<0) // 실패
    {
        printf("(!) readDB failed\n");
        return -1; 
    }
    else
    {
        printf("(i) readDB success!, buf=%s\n", buf); // 성공
        // --- 여기서부터 파싱 로직 ---
        char *token;
        char *rest_of_string = buf; // strtok_r을 위한 포인터 (원본 buf를 보존하려면 buf 복사본 사용)

        // 첫 번째 토큰은 항상 구분자 "|"이므로 건너뛴다.
        token = strtok(rest_of_string, "|"); // 첫 번째 "|" 전까지는 비어있는 문자열이거나 NULL

        // 실제로 필요한 데이터 토큰들을 순서대로 추출
        token = strtok(NULL, "|"); // 첫 번째 실제 값 (device_name)
        if (token != NULL) {
            printf("(i) device_name: %s\n", token);
        } else {
            printf("(i) device_name: Not found\n");
        }

        token = strtok(NULL, "|"); // 두 번째 실제 값 (device_type)
        if (token != NULL) {
            printf("(i) device_type: %s\n", token);
        } else {
            printf("(i) device_type: Not found\n");
        }
    }
    
    if(closeDB(&mysql)<0) // DB 연결 끊기
    { 
        printf("(!) clseDB failed\n"); //실패
        return -1;
    } 
    else 
    {
        printf("(i) closeDB success\n"); //성공
    }
    // 종료 알림
    printf("(i) This program will be closed.\n");
    return 0;
}