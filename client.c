#include "client.h"
#include "chat.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <time.h>

// 외부에서 정의된 전역 채팅방 참조
extern chat_room_t g_room;

client_t *client_create(ssh_session session, ssh_channel channel) {
    client_t *client = malloc(sizeof(client_t));
    if (!client) return NULL;

    memset(client->nickname, 0, MAX_NICKNAME);
    client->session = session;
    client->channel = channel;
    client->active = false;

    // 입력 버퍼 초기화
    memset(client->input_buf, 0, MAX_INPUT);
    client->input_pos = 0;
    pthread_mutex_init(&client->input_lock, NULL);

    // 터미널 크기 기본값
    client->term_rows = DEFAULT_TERM_ROWS;
    client->term_cols = DEFAULT_TERM_COLS;

    return client;
}

void client_destroy(client_t *client) {
    if (!client) return;

    pthread_mutex_destroy(&client->input_lock);

    if (client->channel) {
        ssh_channel_close(client->channel);
        ssh_channel_free(client->channel);
    }
    if (client->session) {
        ssh_disconnect(client->session);
        ssh_free(client->session);
    }
    free(client);
}

static void trim_newline(char *str) {
    char *p = strchr(str, '\r');
    if (p) *p = '\0';
    p = strchr(str, '\n');
    if (p) *p = '\0';
}

// 채널에 raw 데이터 출력
static void write_raw(ssh_channel channel, const char *data) {
    ssh_channel_write(channel, data, strlen(data));
}

// 화면 초기화 (스크롤 영역 설정)
void client_init_screen(client_t *client) {
    char buf[64];

    // 화면 지우기 + 커서 홈
    write_raw(client->channel, "\033[2J\033[H");

    // 스크롤 영역 설정 (1행 ~ (rows-2)행은 메시지 영역)
    // 마지막 2행: 구분선 + 입력
    snprintf(buf, sizeof(buf), "\033[1;%dr", client->term_rows - 2);
    write_raw(client->channel, buf);

    // 구분선 출력 (rows-1 행)
    snprintf(buf, sizeof(buf), "\033[%d;1H", client->term_rows - 1);
    write_raw(client->channel, buf);
    for (int i = 0; i < client->term_cols; i++) {
        write_raw(client->channel, "-");
    }

    // 입력 영역으로 커서 이동 (마지막 행)
    snprintf(buf, sizeof(buf), "\033[%d;1H> ", client->term_rows);
    write_raw(client->channel, buf);
}

// 커서를 입력 영역으로 이동
static void move_to_input(client_t *client) {
    char buf[32];
    snprintf(buf, sizeof(buf), "\033[%d;1H\033[K> ", client->term_rows);
    write_raw(client->channel, buf);
    if (client->input_pos > 0) {
        ssh_channel_write(client->channel, client->input_buf, client->input_pos);
    }
}

// 클라이언트에게 메시지 출력 (스크롤 영역에 출력 후 입력 영역 복원)
void client_print(client_t *client, const char *msg) {
    char buf[32];
    pthread_mutex_lock(&client->input_lock);

    // 1. 입력 줄 지우기
    snprintf(buf, sizeof(buf), "\033[%d;1H\033[K", client->term_rows);
    write_raw(client->channel, buf);

    // 2. 스크롤 영역 마지막 행으로 이동
    snprintf(buf, sizeof(buf), "\033[%d;1H", client->term_rows - 2);
    write_raw(client->channel, buf);

    // 3. 줄바꿈으로 스크롤 유도 후 메시지 출력
    write_raw(client->channel, "\r\n");

    // 메시지 출력 (\n 제외, 이미 스크롤함)
    const char *p = msg;
    while (*p) {
        if (*p == '\n') {
            // 마지막 \n은 무시 (이미 스크롤함)
        } else {
            ssh_channel_write(client->channel, p, 1);
        }
        p++;
    }

    // 4. 입력 영역 복원
    move_to_input(client);

    pthread_mutex_unlock(&client->input_lock);
}

// 한 줄 읽기 (에코 포함, Enter까지 버퍼링)
// client가 NULL이 아니면 입력 버퍼도 업데이트
static int read_line(client_t *client, char *buf, int maxlen) {
    ssh_channel channel = client->channel;
    int pos = 0;
    unsigned char c;

    // 입력 버퍼 초기화
    pthread_mutex_lock(&client->input_lock);
    client->input_pos = 0;
    client->input_buf[0] = '\0';
    pthread_mutex_unlock(&client->input_lock);

    while (pos < maxlen - 1) {
        int nbytes = ssh_channel_read(channel, &c, 1, 0);
        if (nbytes <= 0) {
            return -1;  // 연결 끊김
        }

        // Enter 처리
        if (c == '\r' || c == '\n') {
            // 입력 버퍼 클리어
            pthread_mutex_lock(&client->input_lock);
            client->input_pos = 0;
            client->input_buf[0] = '\0';
            pthread_mutex_unlock(&client->input_lock);
            break;
        }

        // Backspace 처리 (UTF-8 고려 - 간단 버전)
        if (c == 127 || c == '\b') {
            if (pos > 0) {
                // UTF-8: 연속 바이트(10xxxxxx)면 계속 지움
                do {
                    pos--;
                    ssh_channel_write(channel, "\b \b", 3);
                } while (pos > 0 && (buf[pos] & 0xC0) == 0x80);

                // 입력 버퍼 업데이트
                pthread_mutex_lock(&client->input_lock);
                client->input_pos = pos;
                client->input_buf[pos] = '\0';
                pthread_mutex_unlock(&client->input_lock);
            }
            continue;
        }

        // 제어 문자 제외, 나머지 모두 허용 (한글 포함)
        if (c >= 32) {
            buf[pos++] = c;
            ssh_channel_write(channel, &c, 1);  // 에코

            // 입력 버퍼 업데이트
            pthread_mutex_lock(&client->input_lock);
            if (client->input_pos < MAX_INPUT - 1) {
                client->input_buf[client->input_pos++] = c;
                client->input_buf[client->input_pos] = '\0';
            }
            pthread_mutex_unlock(&client->input_lock);
        }
    }

    buf[pos] = '\0';
    return pos;
}

void *client_handler(void *arg) {
    client_t *client = (client_t *)arg;

    // 닉네임 입력 (스크롤 영역 설정 전)
    write_raw(client->channel, "=== SSH 채팅 서버 ===\r\n");
    while (1) {
        write_raw(client->channel, "닉네임을 입력하세요: ");

        char buf[MAX_NICKNAME];
        int len = read_line(client, buf, sizeof(buf));
        if (len < 0) {
            client_destroy(client);
            return NULL;
        }
        if (len == 0) continue;

        if (chat_room_nickname_exists(&g_room, buf)) {
            write_raw(client->channel, "이미 사용중인 닉네임입니다.\r\n");
            continue;
        }
        strncpy(client->nickname, buf, MAX_NICKNAME - 1);
        client->nickname[MAX_NICKNAME - 1] = '\0';
        break;
    }

    // 채팅방 입장
    chat_room_add(&g_room, client);
    client->active = true;

    // 화면 초기화 (스크롤 영역 설정)
    client_init_screen(client);

    // 히스토리 로드
    chat_load_history(client);

    // 입장 알림
    time_t now = time(NULL);
    struct tm *t = localtime(&now);
    char join_msg[MAX_MSG];
    snprintf(join_msg, sizeof(join_msg), "[%02d:%02d] *** %s님이 입장했습니다 ***\n",
             t->tm_hour, t->tm_min, client->nickname);
    chat_room_broadcast(&g_room, join_msg, NULL);

    // 채팅 루프
    while (1) {
        char buf[MAX_MSG];
        int len = read_line(client, buf, sizeof(buf));
        if (len < 0) {
            break;
        }

        // 입력 후 프롬프트 복원
        move_to_input(client);

        if (len == 0) {
            continue;
        }

        if (buf[0] == '/') {
            if (!chat_handle_command(&g_room, client, buf)) {
                break;
            }
            continue;
        }

        // 현재 시간
        now = time(NULL);
        t = localtime(&now);

        char msg[MAX_MSG];
        snprintf(msg, sizeof(msg), "[%02d:%02d] %s: %s\n",
                 t->tm_hour, t->tm_min, client->nickname, buf);
        chat_room_broadcast(&g_room, msg, NULL);  // 본인 포함 모두에게
    }

    // 퇴장 처리
    client->active = false;
    now = time(NULL);
    t = localtime(&now);
    char leave_msg[MAX_MSG];
    snprintf(leave_msg, sizeof(leave_msg), "[%02d:%02d] *** %s님이 퇴장했습니다 ***\n",
             t->tm_hour, t->tm_min, client->nickname);
    chat_room_broadcast(&g_room, leave_msg, NULL);

    chat_room_remove(&g_room, client);
    client_destroy(client);

    return NULL;
}