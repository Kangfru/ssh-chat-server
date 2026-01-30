#include "chat.h"
#include "client.h"
#include <stdio.h>
#include <string.h>

#define HISTORY_FILE "chat_history.txt"

// 히스토리 파일에 메시지 저장
static void save_to_history(const char *msg) {
    FILE *f = fopen(HISTORY_FILE, "a");
    if (f) {
        fputs(msg, f);
        fclose(f);
    }
}

// 히스토리 로드 (입장 시 호출)
void chat_load_history(client_t *client) {
    FILE *f = fopen(HISTORY_FILE, "r");
    if (!f) return;

    char line[MAX_MSG];
    while (fgets(line, sizeof(line), f)) {
        client_print(client, line);
    }
    fclose(f);
}

void chat_room_init(chat_room_t *room) {
    memset(room->clients, 0, sizeof(room->clients));
    room->count = 0;
    pthread_mutex_init(&room->lock, NULL);
}

void chat_room_destroy(chat_room_t *room) {
    pthread_mutex_destroy(&room->lock);
}

int chat_room_add(chat_room_t *room, client_t *client) {
    pthread_mutex_lock(&room->lock);

    if (room->count >= MAX_CLIENTS) {
        pthread_mutex_unlock(&room->lock);
        return -1;  // 방이 가득 참
    }

    // 빈 슬롯 찾기
    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (room->clients[i] == NULL) {
            room->clients[i] = client;
            room->count++;
            pthread_mutex_unlock(&room->lock);
            return 0;
        }
    }

    pthread_mutex_unlock(&room->lock);
    return -1;
}

void chat_room_remove(chat_room_t *room, client_t *client) {
    pthread_mutex_lock(&room->lock);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (room->clients[i] == client) {
            room->clients[i] = NULL;
            room->count--;
            break;
        }
    }

    pthread_mutex_unlock(&room->lock);
}

void chat_room_broadcast(chat_room_t *room, const char *msg, client_t *exclude) {
    // 히스토리에 저장
    save_to_history(msg);

    pthread_mutex_lock(&room->lock);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        client_t *c = room->clients[i];
        if (c && c->active && c != exclude) {
            client_print(c, msg);  // 입력 줄 보존하면서 출력
        }
    }

    pthread_mutex_unlock(&room->lock);
}

bool chat_room_nickname_exists(chat_room_t *room, const char *nickname) {
    pthread_mutex_lock(&room->lock);

    for (int i = 0; i < MAX_CLIENTS; i++) {
        if (room->clients[i] &&
            strcmp(room->clients[i]->nickname, nickname) == 0) {
            pthread_mutex_unlock(&room->lock);
            return true;
        }
    }

    pthread_mutex_unlock(&room->lock);
    return false;
}

bool chat_handle_command(chat_room_t *room, client_t *client, const char *input) {
    if (strcmp(input, "/quit") == 0) {
        return false;  // 연결 종료 신호
    }

    if (strcmp(input, "/users") == 0) {
        char buf[MAX_MSG];
        client_print(client, "=== 접속자 목록 ===\n");

        pthread_mutex_lock(&room->lock);
        for (int i = 0; i < MAX_CLIENTS; i++) {
            if (room->clients[i] && room->clients[i]->active) {
                snprintf(buf, sizeof(buf), "- %s\n", room->clients[i]->nickname);
                client_print(client, buf);
            }
        }
        pthread_mutex_unlock(&room->lock);

        return true;
    }

    return true;  // 명령어 아님, 일반 메시지로 처리
}
