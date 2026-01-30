#ifndef CLIENT_H
#define CLIENT_H

#include <libssh/libssh.h>
#include <pthread.h>
#include <stdbool.h>

#define MAX_NICKNAME 32
#define MAX_INPUT 256
#define DEFAULT_TERM_ROWS 24
#define DEFAULT_TERM_COLS 80

typedef struct {
    char nickname[MAX_NICKNAME];
    ssh_session session;
    ssh_channel channel;
    pthread_t thread;
    bool active;

    // 입력 버퍼 (메시지 출력 시 복원용)
    char input_buf[MAX_INPUT];
    int input_pos;
    pthread_mutex_t input_lock;

    // 터미널 크기
    int term_rows;
    int term_cols;
} client_t;

// 화면 초기화 (스크롤 영역 설정)
void client_init_screen(client_t *client);

// 클라이언트에게 메시지 출력 (입력 줄 보존)
void client_print(client_t *client, const char *msg);

// 클라이언트 생성/해제
client_t *client_create(ssh_session session, ssh_channel channel);
void client_destroy(client_t *client);

// 클라이언트 스레드 핸들러
void *client_handler(void *arg);

#endif
