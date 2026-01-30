#ifndef CHAT_H
#define CHAT_H

#include "client.h"
#include <pthread.h>

#define MAX_CLIENTS 32
#define MAX_MSG 512

typedef struct {
    client_t *clients[MAX_CLIENTS];
    int count;
    pthread_mutex_t lock;
} chat_room_t;

// 채팅방 초기화/정리
void chat_room_init(chat_room_t *room);
void chat_room_destroy(chat_room_t *room);

// 클라이언트 관리
int chat_room_add(chat_room_t *room, client_t *client);
void chat_room_remove(chat_room_t *room, client_t *client);

// 메시지 전송
void chat_room_broadcast(chat_room_t *room, const char *msg, client_t *exclude);

// 명령어 처리
bool chat_handle_command(chat_room_t *room, client_t *client, const char *input);

// 닉네임 중복 체크
bool chat_room_nickname_exists(chat_room_t *room, const char *nickname);

// 히스토리 로드 (입장 시)
void chat_load_history(client_t *client);

#endif
