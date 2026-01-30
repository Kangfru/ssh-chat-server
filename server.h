#ifndef SSH_CHAT_SERVER_H
#define SSH_CHAT_SERVER_H

#include <libssh/libssh.h>
#include <libssh/server.h>

#define DEFAULT_PORT 2222

// 터미널 크기 정보
typedef struct {
    int rows;
    int cols;
} term_size_t;

// SSH 서버 초기화
ssh_bind server_init(int port);

// 서버 정리
void server_cleanup(ssh_bind bind);

// 새 클라이언트 세션 수락
ssh_session server_accept(ssh_bind bind);

// SSH 핸드셰이크 및 채널 열기 (터미널 크기 반환)
ssh_channel server_open_channel(ssh_session session, term_size_t *term_size);

#endif
