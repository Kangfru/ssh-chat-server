#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include "server.h"
#include "client.h"
#include "chat.h"

// 전역 채팅방
chat_room_t g_room;

// 서버 종료 플래그
volatile sig_atomic_t g_running = 1;

void signal_handler(int sig) {
    (void)sig;
    g_running = 0;
}

int main(int argc, char *argv[]) {
    int port = DEFAULT_PORT;

    if (argc > 1) {
        port = atoi(argv[1]);
    }

    // 시그널 핸들러 등록 (Ctrl+C)
    signal(SIGINT, signal_handler);

    // libssh 초기화
    ssh_init();

    // 채팅방 초기화
    chat_room_init(&g_room);

    // SSH 서버 시작
    ssh_bind bind = server_init(port);
    if (!bind) {
        return 1;
    }

    printf("SSH 채팅 서버 실행 중... (종료: Ctrl+C)\n");

    // 메인 루프: 클라이언트 접속 대기
    while (g_running) {
        ssh_session session = server_accept(bind);
        if (!session) {
            continue;
        }

        term_size_t term_size;
        ssh_channel channel = server_open_channel(session, &term_size);
        if (!channel) {
            ssh_disconnect(session);
            ssh_free(session);
            continue;
        }

        // 클라이언트 생성 및 스레드 시작
        client_t *client = client_create(session, channel);
        if (!client) {
            ssh_channel_close(channel);
            ssh_channel_free(channel);
            ssh_disconnect(session);
            ssh_free(session);
            continue;
        }

        // 터미널 크기 설정
        client->term_rows = term_size.rows;
        client->term_cols = term_size.cols;

        // 클라이언트 스레드 생성
        if (pthread_create(&client->thread, NULL, client_handler, client) != 0) {
            client_destroy(client);
            continue;
        }

        // 스레드 분리 (자동 정리)
        pthread_detach(client->thread);
    }

    // 정리
    printf("\n서버 종료 중...\n");
    server_cleanup(bind);
    chat_room_destroy(&g_room);
    ssh_finalize();

    return 0;
}
